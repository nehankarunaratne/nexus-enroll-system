/**
 * @file schedule.cpp
 * @brief Implementation of Schedule Service repositories, event consumers, conflict calculations, and Facade HTTP routes.
 * 
 * [Module: Student]
 * Implements MongoDB timetable queries, Kafka event updates, day/time overlap detection algorithms, and REST API handlers.
 */

#include "schedule.hpp"
#include <httplib.h>
#include <bsoncxx/json.hpp>
#include <bsoncxx/builder/stream/document.hpp>

// Repositories Implementation
bool CourseScheduleRepository::addCourseSchedule(nlohmann::json data) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["course_schedules"];
        auto doc = bsoncxx::from_json(data.dump());
        coll.insert_one(doc.view());
        return true;
    } catch (...) { return false; }
}

nlohmann::json CourseScheduleRepository::getCourseSchedule(std::string courseId) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["course_schedules"];
        bsoncxx::builder::stream::document filter;
        filter << "courseId" << courseId;
        auto result = coll.find_one(filter.view());
        if (result) return nlohmann::json::parse(bsoncxx::to_json(*result));
    } catch (...) {}
    return nlohmann::json::object();
}

bool StudentCourseScheduleRepository::addStudentCourseSchedule(nlohmann::json data) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["student_schedules"];
        auto doc = bsoncxx::from_json(data.dump());
        coll.insert_one(doc.view());
        return true;
    } catch (...) { return false; }
}

bool StudentCourseScheduleRepository::deleteStudentCourseSchedule(std::string studentId, std::string courseId) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["student_schedules"];
        bsoncxx::builder::stream::document filter;
        filter << "studentId" << studentId << "courseId" << courseId;
        coll.delete_many(filter.view());
        return true;
    } catch (...) { return false; }
}

nlohmann::json StudentCourseScheduleRepository::getStudentCourseSchedule(std::string studentId) {
    nlohmann::json arr = nlohmann::json::array();
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["student_schedules"];
        bsoncxx::builder::stream::document filter;
        filter << "studentId" << studentId;
        auto cursor = coll.find(filter.view());
        for (auto&& doc : cursor) {
            arr.push_back(nlohmann::json::parse(bsoncxx::to_json(doc)));
        }
    } catch (...) {}
    return arr;
}

nlohmann::json StudentCourseScheduleRepository::updateStudentCourseScheduleIsOngoing(std::string studentId, std::string newValue) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["student_schedules"];
        bsoncxx::builder::stream::document filter, update;
        filter << "studentId" << studentId;
        update << "$set" << bsoncxx::builder::stream::open_document
               << "isOngoing" << newValue
               << bsoncxx::builder::stream::close_document;
        coll.update_many(filter.view(), update.view());
    } catch (...) {}
    return getStudentCourseSchedule(studentId);
}

// Consumers Implementation
void StudentCourseScheduleEventConsumer::onEnrollmentConfirmed(nlohmann::json event) {
    nlohmann::json doc = {
        {"studentId", event["studentId"]},
        {"courseId", event["courseId"]},
        {"isOngoing", "true"}
    };
    scsRepo->addStudentCourseSchedule(doc);
}
void StudentCourseScheduleEventConsumer::onSeatFreed(nlohmann::json event) {
    scsRepo->deleteStudentCourseSchedule(event["studentId"], event["courseId"]);
}
void StudentCourseScheduleEventConsumer::onGradesPublished(nlohmann::json event) {
    std::string studentId = event["studentId"];
    scsRepo->updateStudentCourseScheduleIsOngoing(studentId, "false");
}

// Logic Implementation
nlohmann::json ScheduleManager::getPastSchedules(std::string studentId) {
    nlohmann::json schedules = scsRepo->getStudentCourseSchedule(studentId);
    nlohmann::json past = nlohmann::json::array();
    for (auto& s : schedules) {
        if (s.contains("isOngoing") && s["isOngoing"] == "false") past.push_back(s);
    }
    return past;
}

nlohmann::json ScheduleManager::getCurrentSchedules(std::string studentId) {
    nlohmann::json schedules = scsRepo->getStudentCourseSchedule(studentId);
    nlohmann::json current = nlohmann::json::array();
    for (auto& s : schedules) {
        if (!s.contains("isOngoing") || s["isOngoing"] == "true") {
            if (s.contains("courseId")) {
                std::string courseId = s["courseId"];
                nlohmann::json cs = csRepo->getCourseSchedule(courseId);
                if (cs.contains("schedule")) {
                    s["schedule"] = cs["schedule"];
                }
                if (cs.contains("timeslots")) {
                    s["timeslots"] = cs["timeslots"];
                }
            }
            current.push_back(s);
        }
    }
    return current;
}

bool ScheduleManager::hasOverlaps(nlohmann::json existingSchedules, nlohmann::json targetSchedule) {
    nlohmann::json targetTimes = nlohmann::json::array();
    if (targetSchedule.contains("schedule") && targetSchedule["schedule"].is_array()) {
        targetTimes = targetSchedule["schedule"];
    } else if (targetSchedule.contains("courseId")) {
        std::string cId = targetSchedule["courseId"];
        auto cs = csRepo->getCourseSchedule(cId);
        if (cs.contains("schedule") && cs["schedule"].is_array()) {
            targetTimes = cs["schedule"];
        }
    }

    for (const auto& ext : existingSchedules) {
        nlohmann::json extTimes = nlohmann::json::array();
        if (ext.contains("schedule") && ext["schedule"].is_array()) {
            extTimes = ext["schedule"];
        } else if (ext.contains("courseId")) {
            std::string cId = ext["courseId"];
            auto cs = csRepo->getCourseSchedule(cId);
            if (cs.contains("schedule") && cs["schedule"].is_array()) {
                extTimes = cs["schedule"];
            }
        }
        
        for (const auto& t1 : targetTimes) {
            for (const auto& t2 : extTimes) {
                if (t1.contains("day") && t2.contains("day") && t1["day"] == t2["day"]) {
                    int s1 = t1.value("startTime", 0);
                    int e1 = t1.value("endTime", 0);
                    int s2 = t2.value("startTime", 0);
                    int e2 = t2.value("endTime", 0);
                    if (s1 < e2 && s2 < e1) return true;
                }
            }
        }
    }
    return false;
}
Result ScheduleManager::getCalender(nlohmann::json schedules) {
    nlohmann::json calendarData = {
        {"Monday", nlohmann::json::array()},
        {"Tuesday", nlohmann::json::array()},
        {"Wednesday", nlohmann::json::array()},
        {"Thursday", nlohmann::json::array()},
        {"Friday", nlohmann::json::array()},
        {"Saturday", nlohmann::json::array()},
        {"Sunday", nlohmann::json::array()}
    };
    
    for (auto& schedule : schedules) {
        if (schedule.contains("schedule") && schedule["schedule"].is_array()) {
            for (auto& timeBlock : schedule["schedule"]) {
                if (timeBlock.contains("day")) {
                    std::string day = timeBlock["day"];
                    if (calendarData.contains(day)) {
                        nlohmann::json block = timeBlock;
                        block["courseId"] = schedule.value("courseId", "");
                        calendarData[day].push_back(block);
                    }
                }
            }
        }
    }
    
    for (auto it = calendarData.begin(); it != calendarData.end(); ++it) {
        std::sort(it.value().begin(), it.value().end(), [](const nlohmann::json& a, const nlohmann::json& b) {
            return a.value("startTime", 0) < b.value("startTime", 0);
        });
    }
    
    return Result::ok("Calendar generated successfully", calendarData);
}

// [DESIGN PATTERN: Facade]
// Integrated here to expose HTTP endpoint routes for building student calendars and verifying schedule overlaps.
Result ScheduleFacade::buildCalender(std::string studentId) {
    auto schedules = manager->getCurrentSchedules(studentId);
    return manager->getCalender(schedules);
}
Result ScheduleFacade::checkOverlaps(std::string userId, std::string courseId) {
    auto current = manager->getCurrentSchedules(userId);
    nlohmann::json target = {{"courseId", courseId}};
    if (manager->hasOverlaps(current, target)) {
        return Result::fail("Schedule overlap detected");
    }
    return Result::ok("No overlaps");
}

void ScheduleFacade::start(int port) {
    httplib::Server svr;
    
    svr.Get(R"(/api/schedule/calendar/([^/]+))", [this](const httplib::Request& req, httplib::Response& res) {
        std::string studentId = req.matches[1];
        Result result = buildCalender(studentId);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.Post("/api/schedule/check", [this](const httplib::Request& req, httplib::Response& res) {
        auto json = nlohmann::json::parse(req.body);
        Result result = checkOverlaps(json["userId"], json["courseId"]);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 409;
    });

    svr.Get("/api/schedule/student", [this](const httplib::Request& req, httplib::Response& res) {
        std::string studentId = req.has_header("X-User-Id") ? req.get_header_value("X-User-Id") : "stu1";
        auto schedules = manager->getCurrentSchedules(studentId);
        Result result = Result::ok("Schedules retrieved", schedules);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = 200;
    });

    svr.listen("0.0.0.0", port);
}
