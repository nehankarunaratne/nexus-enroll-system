/**
 * @file academic_records.hpp
 * @brief Header definitions for Academic Records Service, grade validation, and transcript management.
 * 
 * [Module: Faculty] & [Module: Student]
 * Serves Faculty members submitting/publishing student grades and Students reviewing academic transcripts,
 * degree completion progress, and prerequisite history.
 */

#pragma once
#include <string>
#include <vector>
#include <map>
#include <nlohmann/json.hpp>
#include "../../shared/Database.hpp"
#include "../../shared/Result.hpp"

// Data repository handling completed student courses and transcript records.
class StudentCourseRepository {
private:
    Database* db;
public:
    StudentCourseRepository(Database* db) : db(db) {}
    nlohmann::json getPassedCourseIds(std::string studentId);
    nlohmann::json getGrades(std::string studentId);
    bool addGrades(nlohmann::json data);
    bool updateStatus(int studentCourseId, std::string courseId, std::string status);
};

// Data repository for managing temporary batch grade submissions prior to publication.
class TempGradeRepository {
private:
    Database* db;
public:
    TempGradeRepository(Database* db) : db(db) {}
    bool addTempGrades(int batchId, nlohmann::json grades);
    bool updateTempGrades(int batchId, nlohmann::json grades, bool isValid);
    bool deleteBatch(int batchId);
    nlohmann::json getBatch(int batchId);
    nlohmann::json getPendingBatches(std::string courseId);
};

// Data repository for student degree associations and progress tracking.
class StudentDegreeRepository {
private:
    Database* db;
public:
    StudentDegreeRepository(Database* db) : db(db) {}
    bool addDegreeCourse(nlohmann::json data);
    bool updateStatus(int studentDegreeId, std::string status);
};

// Data repository for academic course schedule definitions.
class CourseScheduleRepository {
private:
    Database* db;
public:
    CourseScheduleRepository(Database* db) : db(db) {}
    bool addCourseSchedule(nlohmann::json data);
    bool updateCourseSchedule(nlohmann::json data);
};

// Abstract subject interface for retrieving course credit details.
class ICourseInfoProvider {
public:
    virtual ~ICourseInfoProvider() = default;
    virtual nlohmann::json getCourseCredits(std::vector<std::string> courseIds) = 0;
};

// Real Subject implementation fetching credit information directly from the Course Catalog Service over HTTP.
class CourseCatalogServiceClient : public ICourseInfoProvider {
public:
    nlohmann::json getCourseCredits(std::vector<std::string> courseIds) override;
};

// [DESIGN PATTERN: Proxy]
// Integrated here to intercept course credit requests and cache remote lookup results locally,
// avoiding repetitive inter-service HTTP network calls to the Course Catalog service.
class CourseInfoProxy : public ICourseInfoProvider {
private:
    CourseCatalogServiceClient* realService;
    std::map<std::string, nlohmann::json> cache;
    nlohmann::json getFromCache(std::string id);
    void addToCache(std::string id, nlohmann::json details);
public:
    CourseInfoProxy(CourseCatalogServiceClient* service) : realService(service) {}
    nlohmann::json getCourseCredits(std::vector<std::string> courseIds) override;
};

// Grade format and letter value validation engine.
class GradeValidator {
public:
    nlohmann::json validateGrades(nlohmann::json grades);
};

// Core manager handling grade submission, validation workflows, event publication, and transcript evaluation.
class AcademicRecordsManager {
private:
    StudentCourseRepository* scRepo;
    TempGradeRepository* tgRepo;
    ICourseInfoProvider* courseInfoProvider;
    GradeValidator* gradeValidator;
public:
    AcademicRecordsManager(StudentCourseRepository* s, TempGradeRepository* t, ICourseInfoProvider* c, GradeValidator* g)
        : scRepo(s), tgRepo(t), courseInfoProvider(c), gradeValidator(g) {}
    
    Result storeGrades(nlohmann::json grades);
    Result processGrades(int batchId, std::string facultyId, nlohmann::json grades);
    Result publishGrades(int batchId);
    Result getPendingBatches(std::string courseId);
    Result getStudentRecords(std::string studentId);
    Result getRequiredCourses(std::string degreeId, std::string studentId);
    bool hadPrerequisiteCompleted(std::string courseId, std::string studentId);
};

// [DESIGN PATTERN: Facade]
// Integrated here to expose a unified, high-level REST API interface for academic records operations,
// encapsulating complex repository interactions, proxy lookups, and Kafka event dispatches behind HTTP routes.
class AcademicRecordsFacade {
private:
    AcademicRecordsManager* manager;
public:
    AcademicRecordsFacade(AcademicRecordsManager* m) : manager(m) {}
    void start(int port);
};
