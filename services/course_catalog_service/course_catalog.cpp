/**
 * @file course_catalog.cpp
 * @brief Implementation of Course Catalog repositories, Chain of Responsibility validation, HTTP clients, and Facade routes.
 * 
 * [Module: Administrator] & [Module: Faculty]
 * Implements MongoDB persistence logic, schedule overlap validation handler logic, capacity sync consumers, and REST API handlers.
 */

#include "course_catalog.hpp"
#include <httplib.h>
#include <bsoncxx/json.hpp>
#include <bsoncxx/builder/stream/document.hpp>

// Repositories Implementation
bool CourseRepository::addCourse(nlohmann::json data) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["courses"];
        auto doc = bsoncxx::from_json(data.dump());
        coll.insert_one(doc.view());
        return true;
    } catch (...) { return false; }
}

bool CourseRepository::updateCourse(nlohmann::json data) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["courses"];
        std::string courseId = data["courseId"];
        bsoncxx::builder::stream::document filter;
        filter << "courseId" << courseId;
        auto doc = bsoncxx::from_json(data.dump());
        bsoncxx::builder::stream::document update;
        update << "$set" << bsoncxx::builder::stream::open_document
               << bsoncxx::builder::concatenate(doc.view())
               << bsoncxx::builder::stream::close_document;
        coll.update_one(filter.view(), update.view());
        return true;
    } catch (...) { return false; }
}

bool CourseRepository::markDeleted(std::string courseId) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["courses"];
        bsoncxx::builder::stream::document filter, update;
        filter << "courseId" << courseId;
        update << "$set" << bsoncxx::builder::stream::open_document
               << "deleted" << true
               << bsoncxx::builder::stream::close_document;
        coll.update_one(filter.view(), update.view());
        return true;
    } catch (...) { return false; }
}

nlohmann::json CourseRepository::getCourseById(std::string courseId) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["courses"];
        bsoncxx::builder::stream::document filter;
        filter << "courseId" << courseId;
        auto result = coll.find_one(filter.view());
        if (result) return nlohmann::json::parse(bsoncxx::to_json(*result));
    } catch (...) {}
    return nlohmann::json::object();
}

nlohmann::json CourseRepository::getCourses(nlohmann::json filters) {
    nlohmann::json arr = nlohmann::json::array();
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["courses"];
        auto filter_doc = bsoncxx::from_json(filters.dump());
        auto cursor = coll.find(filter_doc.view());
        for (auto&& doc : cursor) {
            arr.push_back(nlohmann::json::parse(bsoncxx::to_json(doc)));
        }
    } catch (...) {}
    return arr;
}

bool CourseRepository::updateSyncedFields(std::string courseId, int capacity, bool isCritical) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["courses"];
        bsoncxx::builder::stream::document filter, update;
        filter << "courseId" << courseId;
        update << "$set" << bsoncxx::builder::stream::open_document
               << "capacity" << capacity
               << "isCritical" << isCritical
               << bsoncxx::builder::stream::close_document;
        coll.update_one(filter.view(), update.view());
        return true;
    } catch (...) { return false; }
}

bool CourseRepository::addCourseChangeRequest(nlohmann::json data) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["course_change_requests"];
        
        data["id"] = "req_" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
        data["status"] = "PENDING";
        
        auto doc = bsoncxx::from_json(data.dump());
        coll.insert_one(doc.view());
        return true;
    } catch (...) { return false; }
}

nlohmann::json CourseRepository::getCourseChangeRequests() {
    nlohmann::json arr = nlohmann::json::array();
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["course_change_requests"];
        auto cursor = coll.find({});
        for (auto&& doc : cursor) {
            arr.push_back(nlohmann::json::parse(bsoncxx::to_json(doc)));
        }
    } catch (...) {}
    return arr;
}

bool CourseRepository::updateCourseChangeRequestStatus(std::string requestId, std::string status) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["course_change_requests"];
        bsoncxx::builder::stream::document filter, update;
        filter << "id" << requestId;
        update << "$set" << bsoncxx::builder::stream::open_document
               << "status" << status
               << bsoncxx::builder::stream::close_document;
        coll.update_one(filter.view(), update.view());
        return true;
    } catch (...) { return false; }
}

bool DegreeRepository::addDegreeCourse(nlohmann::json data) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["degree_courses"];
        auto doc = bsoncxx::from_json(data.dump());
        coll.insert_one(doc.view());
        return true;
    } catch (...) { return false; }
}

nlohmann::json DegreeRepository::getCoursesByDegree(std::string degreeId) {
    nlohmann::json arr = nlohmann::json::array();
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["degree_courses"];
        bsoncxx::builder::stream::document filter;
        filter << "degreeId" << degreeId;
        auto cursor = coll.find(filter.view());
        for (auto&& doc : cursor) {
            arr.push_back(nlohmann::json::parse(bsoncxx::to_json(doc)));
        }
    } catch (...) {}
    return arr;
}

// [DESIGN PATTERN: Chain of Responsibility]
// Base handler forwarding requests to the next validator in the chain.
void CourseValidator::setNext(ICourseValidator* validator) { next = validator; }
Result CourseValidator::validate(nlohmann::json request) {
    if (next) return next->validate(request);
    return Result::ok("Validation passed");
}

// [DESIGN PATTERN: Chain of Responsibility]
// Concrete handler validating schedule overlap constraints before delegating to the next chain element.
Result ScheduleOverlapValidator::validate(nlohmann::json request) {
    if (request.contains("schedule") && request["schedule"].is_array()) {
        auto sched = request["schedule"];
        for (size_t i = 0; i < sched.size(); ++i) {
            for (size_t j = i + 1; j < sched.size(); ++j) {
                if (sched[i].contains("day") && sched[j].contains("day") && sched[i]["day"] == sched[j]["day"]) {
                    int s1 = sched[i].value("startTime", 0);
                    int e1 = sched[i].value("endTime", 0);
                    int s2 = sched[j].value("startTime", 0);
                    int e2 = sched[j].value("endTime", 0);
                    if (s1 < e2 && s2 < e1) {
                        return Result::fail("Schedule overlap detected within course");
                    }
                }
            }
        }
    }
    return CourseValidator::validate(request);
}

// Inter-Service Communication Implementation
Result EnrollmentServiceHttpClient::validateCapacityChange(std::string courseId, int newCapacity) {
    httplib::Client cli("localhost", 5004);
    nlohmann::json payload = {{"courseId", courseId}, {"newCapacity", newCapacity}};
    auto res = cli.Post("/api/enrollment/capacity/validate", payload.dump(), "application/json");
    if (res && res->status == 200) {
        try {
            auto j = nlohmann::json::parse(res->body);
            if (j.value("success", false)) {
                return Result::ok(j.value("message", "Capacity valid"), j);
            }
            return Result::fail(j.value("message", "Capacity invalid"));
        } catch(...) {}
    }
    return Result::fail("Failed to validate capacity with Enrollment Service");
}
Result EnrollmentServiceHttpClient::hasEnrolledStudents(std::string courseId) {
    httplib::Client cli("localhost", 5004);
    auto res = cli.Get("/api/enrollment/course/" + courseId + "/has-students");
    if (res && res->status == 200) {
        try {
            auto j = nlohmann::json::parse(res->body);
            if (j.value("success", false)) {
                return Result::ok(j.value("message", "Students check completed"), j);
            }
            return Result::fail(j.value("message", "Failed to check students"));
        } catch(...) {}
    }
    return Result::fail("Failed to connect to Enrollment Service");
}

// Event Consumer Implementation
void CapacityEventConsumer::onCapacityInitialized(nlohmann::json event) {
    try {
        std::string courseId = event.at("courseId").get<std::string>();
        int capacity = event.at("capacity").get<int>();
        bool isCritical = event.at("isCritical").get<bool>();
        courseRepo->updateSyncedFields(courseId, capacity, isCritical);
    } catch (const std::exception& e) {
    }
}
void CapacityEventConsumer::onCapacityUpdated(nlohmann::json event) {
    try {
        std::string courseId = event.at("courseId").get<std::string>();
        int capacity = event.at("capacity").get<int>();
        bool isCritical = event.at("isCritical").get<bool>();
        courseRepo->updateSyncedFields(courseId, capacity, isCritical);
    } catch (const std::exception& e) {
    }
}

// Course Catalog Manager Implementation
Result CourseCatalogManager::addCourse(nlohmann::json data) {
    auto valid = validator->validate(data);
    if (!valid.success) return valid;
    courseRepo->addCourse(data);
    return Result::ok("Course added");
}
Result CourseCatalogManager::addDegreeCourse(nlohmann::json data) {
    degreeRepo->addDegreeCourse(data);
    return Result::ok("Degree course added");
}
Result CourseCatalogManager::updateCourse(nlohmann::json data) {
    if (data.contains("capacity") && data.contains("courseId")) {
        int newCap = 0;
        if (data["capacity"].is_number()) newCap = data["capacity"].get<int>();
        else if (data["capacity"].is_string()) newCap = std::stoi(data["capacity"].get<std::string>());
        
        std::string cId = data["courseId"];
        auto capRes = enrollmentClient->validateCapacityChange(cId, newCap);
        if (!capRes.success) {
            return capRes;
        }
    }
    courseRepo->updateCourse(data);
    return Result::ok("Course updated");
}
Result CourseCatalogManager::updateCourseSchedule(nlohmann::json data) {
    courseRepo->updateCourse(data);
    return Result::ok("Course schedule updated");
}

Result CourseCatalogManager::submitCourseChangeRequest(nlohmann::json data) {
    if (courseRepo->addCourseChangeRequest(data)) {
        return Result::ok("Course change request submitted successfully");
    }
    return Result::fail("Failed to submit course change request");
}

Result CourseCatalogManager::getCourseChangeRequests() {
    return Result::ok("Requests retrieved", courseRepo->getCourseChangeRequests());
}

Result CourseCatalogManager::approveCourseChangeRequest(std::string requestId, bool approved) {
    nlohmann::json requests = courseRepo->getCourseChangeRequests();
    nlohmann::json targetReq;
    for (auto& req : requests) {
        if (req.contains("id") && req["id"] == requestId) {
            targetReq = req;
            break;
        }
    }
    
    if (targetReq.empty()) {
        return Result::fail("Request not found");
    }

    std::string newStatus = approved ? "APPROVED" : "REJECTED";
    courseRepo->updateCourseChangeRequestStatus(requestId, newStatus);
    
    if (approved) {
        nlohmann::json courseUpdate = targetReq;
        courseUpdate.erase("id");
        courseUpdate.erase("status");
        courseRepo->updateCourse(courseUpdate);
        return Result::ok("Request approved and course updated");
    }
    
    return Result::ok("Request rejected");
}

Result CourseCatalogManager::deleteCourse(std::string courseId) {
    auto enrollRes = enrollmentClient->hasEnrolledStudents(courseId);
    if (enrollRes.success) return Result::fail("Cannot delete, students enrolled");
    courseRepo->markDeleted(courseId);
    return Result::ok("Course deleted");
}
Result CourseCatalogManager::getCatalog(nlohmann::json filters) {
    return Result::ok("Catalog retrieved", courseRepo->getCourses(filters));
}
Result CourseCatalogManager::getCourseById(std::string courseId) {
    return Result::ok("Course retrieved", courseRepo->getCourseById(courseId));
}
Result CourseCatalogManager::getCoursesByDegree(std::string degreeId) {
    return Result::ok("Degree courses retrieved", degreeRepo->getCoursesByDegree(degreeId));
}

// [DESIGN PATTERN: Facade]
// Integrated here to expose HTTP route handlers for managing courses, catalog browsing, and change approval requests.
void CourseCatalogFacade::start(int port) {
    httplib::Server svr;

    svr.Post("/api/courses/requests", [this](const httplib::Request& req, httplib::Response& res) {
        auto json = nlohmann::json::parse(req.body);
        Result result = manager->submitCourseChangeRequest(json);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.Get("/api/courses/manage/requests", [this](const httplib::Request& req, httplib::Response& res) {
        Result result = manager->getCourseChangeRequests();
        res.set_content(result.toJson().dump(), "application/json");
        res.status = 200;
    });

    svr.Post("/api/courses/manage/requests/approve", [this](const httplib::Request& req, httplib::Response& res) {
        auto json = nlohmann::json::parse(req.body);
        Result result = manager->approveCourseChangeRequest(json.value("requestId", ""), json.value("approved", false));
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });
    
    svr.Post("/api/courses/manage", [this](const httplib::Request& req, httplib::Response& res) {
        try {
            auto json = nlohmann::json::parse(req.body);
            Result result = manager->addCourse(json);
            res.set_content(result.toJson().dump(), "application/json");
            res.status = result.success ? 200 : 400;
        } catch(...) { res.status = 400; }
    });

    svr.Put("/api/courses/manage", [this](const httplib::Request& req, httplib::Response& res) {
        try {
            auto json = nlohmann::json::parse(req.body);
            Result result = manager->updateCourse(json);
            res.set_content(result.toJson().dump(), "application/json");
            res.status = result.success ? 200 : 400;
        } catch(...) { res.status = 400; }
    });

    svr.Delete(R"(/api/courses/manage/(.*))", [this](const httplib::Request& req, httplib::Response& res) {
        std::string courseId = req.matches[1];
        Result result = manager->deleteCourse(courseId);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.Get("/api/courses/catalog", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json filters = nlohmann::json::object();
        Result result = manager->getCatalog(filters);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = 200;
    });

    svr.Get(R"(/api/courses/view/(.*))", [this](const httplib::Request& req, httplib::Response& res) {
        std::string courseId = req.matches[1];
        Result result = manager->getCourseById(courseId);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 404;
    });

    svr.listen("0.0.0.0", port);
}
