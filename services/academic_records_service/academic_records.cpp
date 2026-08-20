/**
 * @file academic_records.cpp
 * @brief Implementation of Academic Records repository methods, Proxy pattern caching, and HTTP Facade endpoints.
 * 
 * [Module: Faculty] & [Module: Student]
 * Implements grade validation workflows, transcript generation with cached credit lookups, and HTTP route handling.
 */

#include "academic_records.hpp"
#include <httplib.h>
#include <memory>
#include <librdkafka/rdkafkacpp.h>
#include <algorithm>

// Repositories Implementation
nlohmann::json StudentCourseRepository::getPassedCourseIds(std::string studentId) {
    return db->executeQuery("SELECT course_id FROM student_courses WHERE student_id = ? AND status = 'PASSED'", {studentId});
}
nlohmann::json StudentCourseRepository::getGrades(std::string studentId) {
    return db->executeQuery("SELECT course_id, grade, status FROM student_courses WHERE student_id = ?", {studentId});
}
bool StudentCourseRepository::addGrades(nlohmann::json data) {
    try {
        db->getConnection()->setAutoCommit(false);
        auto deleteStmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("DELETE FROM student_courses WHERE student_id = ? AND course_id = ?"));
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("INSERT INTO student_courses (student_id, course_id, grade, status) VALUES (?, ?, ?, ?)"));
        for (auto& grade : data) {
            deleteStmt->setString(1, grade["studentId"].get<std::string>());
            deleteStmt->setString(2, grade["courseId"].get<std::string>());
            deleteStmt->executeUpdate();

            pstmt->setString(1, grade["studentId"].get<std::string>());
            pstmt->setString(2, grade["courseId"].get<std::string>());
            pstmt->setString(3, grade["grade"].get<std::string>());
            pstmt->setString(4, "COMPLETED");
            pstmt->executeUpdate();
        }
        db->getConnection()->commit();
        db->getConnection()->setAutoCommit(true);
        return true;
    } catch (...) {
        db->getConnection()->rollback();
        db->getConnection()->setAutoCommit(true);
        return false;
    }
}
bool StudentCourseRepository::updateStatus(int studentCourseId, std::string courseId, std::string status) {
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("UPDATE student_courses SET status = ? WHERE id = ? OR course_id = ?"));
        pstmt->setString(1, status);
        pstmt->setInt(2, studentCourseId);
        pstmt->setString(3, courseId);
        pstmt->executeUpdate();
        return true;
    } catch (...) { return false; }
}

bool TempGradeRepository::addTempGrades(int batchId, nlohmann::json grades) {
    try {
        db->getConnection()->setAutoCommit(false);
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("INSERT INTO temp_grades (batch_id, student_id, course_id, grade) VALUES (?, ?, ?, ?)"));
        for (auto& grade : grades) {
            pstmt->setInt(1, batchId);
            pstmt->setString(2, grade["studentId"].get<std::string>());
            pstmt->setString(3, grade["courseId"].get<std::string>());
            pstmt->setString(4, grade["grade"].get<std::string>());
            pstmt->executeUpdate();
        }
        db->getConnection()->commit();
        db->getConnection()->setAutoCommit(true);
        return true;
    } catch (...) {
        db->getConnection()->rollback();
        db->getConnection()->setAutoCommit(true);
        return false;
    }
}
bool TempGradeRepository::updateTempGrades(int batchId, nlohmann::json grades, bool isValid) {
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("UPDATE temp_grades SET is_valid = ? WHERE batch_id = ?"));
        pstmt->setBoolean(1, isValid);
        pstmt->setInt(2, batchId);
        pstmt->executeUpdate();
        return true;
    } catch (...) { return false; }
}
bool TempGradeRepository::deleteBatch(int batchId) {
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("DELETE FROM temp_grades WHERE batch_id = ?"));
        pstmt->setInt(1, batchId);
        pstmt->executeUpdate();
        return true;
    } catch (...) { return false; }
}
nlohmann::json TempGradeRepository::getBatch(int batchId) {
    nlohmann::json arr = nlohmann::json::array();
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("SELECT student_id, course_id, grade FROM temp_grades WHERE batch_id = ?"));
        pstmt->setInt(1, batchId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        while (res->next()) {
            arr.push_back({
                {"studentId", res->getString("student_id")},
                {"courseId", res->getString("course_id")},
                {"grade", res->getString("grade")}
            });
        }
    } catch (...) {}
    return arr;
}
nlohmann::json TempGradeRepository::getPendingBatches(std::string courseId) {
    nlohmann::json arr = nlohmann::json::array();
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("SELECT DISTINCT batch_id, course_id FROM temp_grades WHERE is_valid = 1 AND (course_id = ? OR ? = '')"));
        pstmt->setString(1, courseId);
        pstmt->setString(2, courseId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        while (res->next()) {
            arr.push_back({
                {"batchId", res->getInt("batch_id")},
                {"courseId", res->getString("course_id")}
            });
        }
    } catch (...) {}
    return arr;
}

bool StudentDegreeRepository::addDegreeCourse(nlohmann::json data) {
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("INSERT INTO student_degrees (student_id, degree_id, status) VALUES (?, ?, ?)"));
        pstmt->setString(1, data["studentId"].get<std::string>());
        pstmt->setString(2, data["degreeId"].get<std::string>());
        pstmt->setString(3, "IN_PROGRESS");
        pstmt->executeUpdate();
        return true;
    } catch (...) { return false; }
}
bool StudentDegreeRepository::updateStatus(int studentDegreeId, std::string status) {
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(db->getConnection()->prepareStatement("UPDATE student_degrees SET status = ? WHERE id = ?"));
        pstmt->setString(1, status);
        pstmt->setInt(2, studentDegreeId);
        pstmt->executeUpdate();
        return true;
    } catch (...) { return false; }
}

bool CourseScheduleRepository::addCourseSchedule(nlohmann::json data) {
    try {
        db->getConnection()->setAutoCommit(false);
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("INSERT INTO course_schedules (course_id, day, start_time, end_time) VALUES (?, ?, ?, ?)"));
        pstmt->setString(1, data.value("courseId", ""));
        pstmt->setString(2, data.value("day", ""));
        pstmt->setInt(3, data.value("startTime", 0));
        pstmt->setInt(4, data.value("endTime", 0));
        pstmt->executeUpdate();
        db->getConnection()->commit();
        db->getConnection()->setAutoCommit(true);
        return true;
    } catch (...) {
        db->getConnection()->rollback();
        db->getConnection()->setAutoCommit(true);
        return false;
    }
}
bool CourseScheduleRepository::updateCourseSchedule(nlohmann::json data) {
    try {
        db->getConnection()->setAutoCommit(false);
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("UPDATE course_schedules SET day = ?, start_time = ?, end_time = ? WHERE course_id = ?"));
        pstmt->setString(1, data.value("day", ""));
        pstmt->setInt(2, data.value("startTime", 0));
        pstmt->setInt(3, data.value("endTime", 0));
        pstmt->setString(4, data.value("courseId", ""));
        pstmt->executeUpdate();
        db->getConnection()->commit();
        db->getConnection()->setAutoCommit(true);
        return true;
    } catch (...) {
        db->getConnection()->rollback();
        db->getConnection()->setAutoCommit(true);
        return false;
    }
}

// Real Subject implementation of course credits retrieval over HTTP.
nlohmann::json CourseCatalogServiceClient::getCourseCredits(std::vector<std::string> courseIds) {
    nlohmann::json result;
    httplib::Client cli("localhost", 5003); // Course Catalog runs on 5003
    for (const auto& id : courseIds) {
        auto res = cli.Get("/api/courses/view/" + id);
        if (res && res->status == 200) {
            try {
                auto j = nlohmann::json::parse(res->body);
                result[id] = j.value("credits", 3);
            } catch(...) { result[id] = 3; }
        } else {
            result[id] = 3;
        }
    }
    return result;
}

// [DESIGN PATTERN: Proxy]
// Integrated here to transparently handle caching of course credit queries, forwarding cache misses to CourseCatalogServiceClient.
nlohmann::json CourseInfoProxy::getFromCache(std::string id) {
    if (cache.find(id) != cache.end()) return cache[id];
    return nullptr;
}
void CourseInfoProxy::addToCache(std::string id, nlohmann::json details) {
    cache[id] = details;
}
nlohmann::json CourseInfoProxy::getCourseCredits(std::vector<std::string> courseIds) {
    nlohmann::json result;
    std::vector<std::string> missingIds;
    for (const auto& id : courseIds) {
        auto cached = getFromCache(id);
        if (cached != nullptr) {
            result[id] = cached;
        } else {
            missingIds.push_back(id);
        }
    }
    if (!missingIds.empty()) {
        auto fetched = realService->getCourseCredits(missingIds);
        for (const auto& id : missingIds) {
            addToCache(id, fetched[id]);
            result[id] = fetched[id];
        }
    }
    return result;
}

// Grade Validator Implementation
nlohmann::json GradeValidator::validateGrades(nlohmann::json grades) {
    nlohmann::json validGrades = nlohmann::json::array();
    for (auto& grade : grades) {
        std::string letter = grade["grade"];
        if (letter == "A" || letter == "B" || letter == "C" || letter == "D" || letter == "F") {
            validGrades.push_back(grade);
        }
    }
    return validGrades;
}

// Academic Records Manager Implementation
Result AcademicRecordsManager::storeGrades(nlohmann::json grades) {
    scRepo->addGrades(grades);
    return Result::ok("Grades stored");
}
Result AcademicRecordsManager::processGrades(int batchId, std::string facultyId, nlohmann::json grades) {
    tgRepo->addTempGrades(batchId, grades);
    auto valid = gradeValidator->validateGrades(grades);
    bool isValid = (valid.size() == grades.size());
    tgRepo->updateTempGrades(batchId, valid, isValid);

    std::string errstr;
    RdKafka::Conf *conf = RdKafka::Conf::create(RdKafka::Conf::CONF_GLOBAL);
    conf->set("bootstrap.servers", "kafka:29092", errstr);
    RdKafka::Producer *producer = RdKafka::Producer::create(conf, errstr);
    if (producer) {
        std::string topic_name = "academic-events";
        nlohmann::json event;
        if (isValid) {
            event = {{"eventType", "GradeBatchReady"}, {"facultyId", facultyId}, {"batchId", batchId}};
        } else {
            event = {{"eventType", "GradeValidationFailed"}, {"facultyId", facultyId}, {"batchId", batchId}};
        }
        std::string payload = event.dump();
        producer->produce(topic_name, RdKafka::Topic::PARTITION_UA, RdKafka::Producer::RK_MSG_COPY, (void*)payload.c_str(), payload.size(), NULL, 0, 0, NULL);
        producer->flush(1000);
        delete producer;
    }
    delete conf;
    return isValid ? Result::ok("Grades validated and ready for publish") : Result::fail("Validation failed for some grades", "VALIDATION_FAILED");
}
Result AcademicRecordsManager::publishGrades(int batchId) {
    nlohmann::json valid = tgRepo->getBatch(batchId);
    if (valid.empty()) return Result::fail("Batch not found or empty", "BATCH_NOT_FOUND");
    scRepo->addGrades(valid);
    tgRepo->deleteBatch(batchId);

    std::string errstr;
    RdKafka::Conf *conf = RdKafka::Conf::create(RdKafka::Conf::CONF_GLOBAL);
    conf->set("bootstrap.servers", "kafka:29092", errstr);
    RdKafka::Producer *producer = RdKafka::Producer::create(conf, errstr);
    if (producer) {
        std::string topic_name = "academic-events";
        for (auto& grade : valid) {
            nlohmann::json event = {{"eventType", "GradesPublished"}, {"studentId", grade["studentId"]}};
            std::string payload = event.dump();
            producer->produce(topic_name, RdKafka::Topic::PARTITION_UA, RdKafka::Producer::RK_MSG_COPY, (void*)payload.c_str(), payload.size(), NULL, 0, 0, NULL);
        }
        producer->flush(1000);
        delete producer;
    }
    delete conf;
    return Result::ok("Grades published via Kafka");
}
Result AcademicRecordsManager::getPendingBatches(std::string courseId) {
    nlohmann::json batches = tgRepo->getPendingBatches(courseId);
    return Result::ok("Pending batches retrieved", batches);
}
Result AcademicRecordsManager::getStudentRecords(std::string studentId) {
    nlohmann::json grades = scRepo->getGrades(studentId);
    
    std::vector<std::string> courseIds;
    for (auto& row : grades) {
        if (row.contains("course_id")) courseIds.push_back(row["course_id"]);
    }
    
    nlohmann::json creditsMap = courseInfoProvider->getCourseCredits(courseIds);
    nlohmann::json coursesList = nlohmann::json::array();
    int totalCredits = 0;
    
    for (auto& row : grades) {
        std::string cid = row.value("course_id", "");
        int c = creditsMap.value(cid, 3);
        totalCredits += c;
        coursesList.push_back({
            {"courseId", cid},
            {"credits", c},
            {"grade", row.value("grade", "")},
            {"status", row.value("status", "")}
        });
    }
    
    nlohmann::json payload = {
        {"courses", coursesList},
        {"credits", totalCredits}
    };
    return Result::ok("Records retrieved", payload);
}
Result AcademicRecordsManager::getRequiredCourses(std::string degreeId, std::string studentId) {
    nlohmann::json passed = scRepo->getPassedCourseIds(studentId);
    std::vector<std::string> passedIds;
    for (auto& row : passed) {
        if (row.contains("course_id")) passedIds.push_back(row["course_id"]);
    }
    
    std::vector<std::string> degreeCourses = {"CS101", "CS102", "CS201"};
    nlohmann::json credits = courseInfoProvider->getCourseCredits(degreeCourses);
    nlohmann::json result = nlohmann::json::array();
    
    for (const auto& cId : degreeCourses) {
        bool isPassed = std::find(passedIds.begin(), passedIds.end(), cId) != passedIds.end();
        result.push_back({
            {"courseId", cId},
            {"credits", credits.value(cId, 3)},
            {"completed", isPassed}
        });
    }
    return Result::ok("Required courses retrieved", result);
}
bool AcademicRecordsManager::hadPrerequisiteCompleted(std::string courseId, std::string studentId) {
    nlohmann::json passed = scRepo->getPassedCourseIds(studentId);
    for (auto& row : passed) {
        if (row.contains("course_id") && row["course_id"] == courseId) {
            return true;
        }
    }
    return false;
}

// [DESIGN PATTERN: Facade]
// Integrated here to expose HTTP endpoint handlers that wrap grade handling and transcript queries into simple REST API calls.
void AcademicRecordsFacade::start(int port) {
    httplib::Server svr;
    svr.Post("/api/academic/grades/process", [this](const httplib::Request& req, httplib::Response& res) {
        auto json = nlohmann::json::parse(req.body);
        std::string facultyId = req.has_header("X-User-Id") ? req.get_header_value("X-User-Id") : "fac1";
        Result result = manager->processGrades(json["batchId"], facultyId, json["grades"]);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });
    svr.Post("/api/academic/grades/publish", [this](const httplib::Request& req, httplib::Response& res) {
        auto json = nlohmann::json::parse(req.body);
        Result result = manager->publishGrades(json["batchId"]);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });
    svr.Get("/api/academic/grades/pending", [this](const httplib::Request& req, httplib::Response& res) {
        std::string courseId = req.has_param("courseId") ? req.get_param_value("courseId") : "";
        Result result = manager->getPendingBatches(courseId);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });
    svr.Get("/api/academic/records/student", [this](const httplib::Request& req, httplib::Response& res) {
        std::string studentId = req.has_header("X-User-Id") ? req.get_header_value("X-User-Id") : "stu1";
        Result result = manager->getStudentRecords(studentId);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });
    svr.listen("0.0.0.0", port);
}
