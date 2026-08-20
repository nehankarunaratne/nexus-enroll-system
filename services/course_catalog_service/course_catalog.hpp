/**
 * @file course_catalog.hpp
 * @brief Header definitions for Course Catalog Service, validation chains, inter-service HTTP clients, and event consumers.
 * 
 * [Module: Administrator] & [Module: Faculty]
 * Serves System Administrators managing course offerings, capacities, and change request approvals,
 * as well as Faculty members submitting course creation/modification proposals.
 */

#pragma once
#include <string>
#include <nlohmann/json.hpp>
#include "../../shared/Database.hpp"
#include "../../shared/Result.hpp"

// Data repository managing MongoDB course documents, degree offerings, and change proposals.
class CourseRepository {
private:
    MongoDatabase* db;
public:
    CourseRepository(MongoDatabase* db) : db(db) {}
    bool addCourse(nlohmann::json data);
    bool updateCourse(nlohmann::json data);
    bool markDeleted(std::string courseId);
    nlohmann::json getCourseById(std::string courseId);
    nlohmann::json getCourses(nlohmann::json filters);
    bool updateSyncedFields(std::string courseId, int capacity, bool isCritical);
    
    bool addCourseChangeRequest(nlohmann::json data);
    nlohmann::json getCourseChangeRequests();
    bool updateCourseChangeRequestStatus(std::string requestId, std::string status);
};

// Data repository handling degree-to-course curriculum maps.
class DegreeRepository {
private:
    MongoDatabase* db;
public:
    DegreeRepository(MongoDatabase* db) : db(db) {}
    bool addDegreeCourse(nlohmann::json data);
    nlohmann::json getCoursesByDegree(std::string degreeId);
};

// [DESIGN PATTERN: Chain of Responsibility]
// Integrated here to build a extensible validation chain for incoming course modifications,
// allowing multiple validation rules (e.g. schedule overlaps, prerequisite completeness) to be evaluated sequentially.
class ICourseValidator {
public:
    virtual ~ICourseValidator() = default;
    virtual void setNext(ICourseValidator* validator) = 0;
    virtual Result validate(nlohmann::json request) = 0;
};

// Base class implementation for the Chain of Responsibility validation handler.
class CourseValidator : public ICourseValidator {
protected:
    ICourseValidator* next = nullptr;
public:
    void setNext(ICourseValidator* validator) override;
    Result validate(nlohmann::json request) override;
};

// Concrete validation handler checking for internal day/time schedule overlaps within a course proposal.
class ScheduleOverlapValidator : public CourseValidator {
public:
    Result validate(nlohmann::json request) override;
};

// Client interface for inter-service communication with Enrollment Service.
class IEnrollmentServiceClient {
public:
    virtual ~IEnrollmentServiceClient() = default;
    virtual Result validateCapacityChange(std::string courseId, int newCapacity) = 0;
    virtual Result hasEnrolledStudents(std::string courseId) = 0;
};

// HTTP Client implementation querying Enrollment Service endpoints directly.
class EnrollmentServiceHttpClient : public IEnrollmentServiceClient {
public:
    Result validateCapacityChange(std::string courseId, int newCapacity) override;
    Result hasEnrolledStudents(std::string courseId) override;
};

// Consumer interface for listening to course capacity Kafka events.
class IEventConsumer {
public:
    virtual ~IEventConsumer() = default;
    virtual void onCapacityInitialized(nlohmann::json event) = 0;
    virtual void onCapacityUpdated(nlohmann::json event) = 0;
};

// Concrete event consumer syncing course capacity changes into MongoDB read replicas.
class CapacityEventConsumer : public IEventConsumer {
private:
    CourseRepository* courseRepo;
public:
    CapacityEventConsumer(CourseRepository* repo) : courseRepo(repo) {}
    void onCapacityInitialized(nlohmann::json event) override;
    void onCapacityUpdated(nlohmann::json event) override;
};

// Central manager coordinating course catalog administration, validation chains, and approvals.
class CourseCatalogManager {
private:
    ICourseValidator* validator;
    CourseRepository* courseRepo;
    DegreeRepository* degreeRepo;
    IEnrollmentServiceClient* enrollmentClient;
public:
    CourseCatalogManager(ICourseValidator* v, CourseRepository* cRepo, DegreeRepository* dRepo, IEnrollmentServiceClient* eClient)
        : validator(v), courseRepo(cRepo), degreeRepo(dRepo), enrollmentClient(eClient) {}
    
    Result addCourse(nlohmann::json data);
    Result addDegreeCourse(nlohmann::json data);
    Result updateCourse(nlohmann::json data);
    Result updateCourseSchedule(nlohmann::json data);
    Result deleteCourse(std::string courseId);
    Result getCatalog(nlohmann::json filters);
    Result getCourseById(std::string courseId);
    Result getCoursesByDegree(std::string degreeId);
    
    Result submitCourseChangeRequest(nlohmann::json data);
    Result getCourseChangeRequests();
    Result approveCourseChangeRequest(std::string requestId, bool approved);
};

// [DESIGN PATTERN: Facade]
// Integrated here to simplify client interactions with the Course Catalog system by offering
// unified REST endpoints for managing catalog entries, handling change approvals, and querying courses.
class CourseCatalogFacade {
private:
    CourseCatalogManager* manager;
public:
    CourseCatalogFacade(CourseCatalogManager* m) : manager(m) {}
    void start(int port);
};
