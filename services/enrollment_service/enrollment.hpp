/**
 * @file enrollment.hpp
 * @brief Header definitions for Enrollment Service, validation chains, student info proxy caching, and HTTP Facade endpoints.
 * 
 * [Module: Student] & [Module: Faculty]
 * Serves Students enrolling/dropping courses or joining waitlists, and Faculty members retrieving class rosters.
 */

#pragma once
#include <string>
#include <vector>
#include <map>
#include <nlohmann/json.hpp>
#include <sw/redis++/redis++.h>
#include "../../shared/Database.hpp"
#include "../../shared/Result.hpp"

// Data repository managing student course enrollment records and popularity rankings.
class EnrollmentRepository {
private:
    Database* db;
public:
    EnrollmentRepository(Database* db) : db(db) {}
    bool addEnrollment(std::string studentId, std::string courseId);
    bool removeEnrollment(std::string studentId, std::string courseId);
    int getEnrolledCount(std::string courseId);
    nlohmann::json getCoursesToughtByInstructor(std::string instructorId); 
    nlohmann::json getEnrolledStudents(std::vector<std::string> courseIds);
    nlohmann::json getCourcesByPopurality(); 
};

// Data repository handling course capacity definitions.
class CourseRepository {
private:
    Database* db;
public:
    CourseRepository(Database* db) : db(db) {}
    bool addCourse(nlohmann::json data);
    bool updateCourse(nlohmann::json data);
    int getCourseCapacity(std::string courseId);
};

// Data repository handling critical degree course flags.
class DegreeRepository {
private:
    Database* db;
public:
    DegreeRepository(Database* db) : db(db) {}
    bool addDegreeCourse(nlohmann::json data);
    bool isCourseCritical(std::string degreeId, std::string courseId);
};

// Data repository managing course time schedules.
class CourseScheduleRepository {
private:
    Database* db;
public:
    CourseScheduleRepository(Database* db) : db(db) {}
    bool addCourseSchedule(nlohmann::json data);
    bool updateCourseSchedule(nlohmann::json data);
};

// Data repository tracking student waitlist positioning for filled courses.
class WaitingListRepository {
private:
    Database* db;
public:
    WaitingListRepository(Database* db) : db(db) {}
    bool updateWaitlistStatus(std::string waitId, bool isWaiting);
    nlohmann::json getWaitlistForCourse(std::string courseId);
    bool addWaitlistEntry(std::string studentId, std::string courseId);
};

// [DESIGN PATTERN: Chain of Responsibility]
// Integrated here to form an extensible chain of validation handlers (Prerequisites, Time Conflicts, Capacity)
// that sequentially evaluate student eligibility before permitting course registration.
class IEnrollmentValidator {
public:
    virtual ~IEnrollmentValidator() = default;
    virtual void setNext(IEnrollmentValidator* validator) = 0;
    virtual Result validate(nlohmann::json request) = 0;
};

// Base class implementation for the enrollment Chain of Responsibility.
class EnrollmentValidator : public IEnrollmentValidator {
protected:
    IEnrollmentValidator* next = nullptr;
public:
    void setNext(IEnrollmentValidator* validator) override;
    Result validate(nlohmann::json request) override;
};

// Concrete validation handler checking current course enrollment counts against Redis cached limits.
class CapacityValidator : public EnrollmentValidator {
private:
    sw::redis::Redis* redis;
    CourseRepository* courseRepo;
    EnrollmentRepository* enrollRepo;
public:
    CapacityValidator(sw::redis::Redis* r, CourseRepository* cRepo, EnrollmentRepository* eRepo) : redis(r), courseRepo(cRepo), enrollRepo(eRepo) {}
    Result validate(nlohmann::json request) override;
};

// Concrete validation handler verifying academic prerequisite requirements.
class PrerequisiteValidator : public EnrollmentValidator {
public:
    Result validate(nlohmann::json request) override;
};

// Concrete validation handler verifying student time schedule conflicts.
class TimeConflictValidator : public EnrollmentValidator {
public:
    Result validate(nlohmann::json request) override;
};

// Interface for retrieving student demographic profiles across services.
class IStudentInfoProvider {
public:
    virtual ~IStudentInfoProvider() = default;
    virtual nlohmann::json getStudentDetails(std::vector<std::string> studentIds) = 0;
};

// Real Subject implementation fetching student details from User Service over HTTP.
class StudentServiceClient : public IStudentInfoProvider {
public:
    nlohmann::json getStudentDetails(std::vector<std::string> studentIds) override;
};

// [DESIGN PATTERN: Proxy]
// Integrated here to intercept student detail queries and cache profile data locally,
// avoiding redundant inter-service HTTP requests to User Service during class roster generation.
class StudentInfoProxy : public IStudentInfoProvider {
private:
    StudentServiceClient* realService;
    std::map<std::string, nlohmann::json> cache;
public:
    StudentInfoProxy(StudentServiceClient* s) : realService(s) {}
    nlohmann::json getStudentDetails(std::vector<std::string> studentIds) override;
};

// Manager class handling class roster compilation for faculty view.
class ClassRosterManager {
private:
    EnrollmentRepository* enrollRepo;
    IStudentInfoProvider* studentInfoProvider;
public:
    ClassRosterManager(EnrollmentRepository* eRepo, IStudentInfoProvider* sInfo)
        : enrollRepo(eRepo), studentInfoProvider(sInfo) {}
    Result getRosterForCourse(std::string courseId);
};

// Core manager coordinating student registration, waitlist management, drops, and administrative overrides.
class EnrollmentManager {
private:
    IEnrollmentValidator* validator;
    EnrollmentRepository* enrollRepo;
    WaitingListRepository* waitlistRepo;
public:
    EnrollmentManager(IEnrollmentValidator* v, EnrollmentRepository* e, WaitingListRepository* w)
        : validator(v), enrollRepo(e), waitlistRepo(w) {}
    
    Result enrollStudent(std::string studentId, std::string courseId);
    Result unenrollStudent(std::string studentId, std::string courseId, std::string degreeId);
    Result overrideEnrollment(std::string studentId, std::string courseId);
    Result addWaitlistEntry(std::string studentId, std::string courseId);
    Result updateWaitlistStatus(std::string waitId, bool isWaiting);
    Result validateCapacityChange(std::string courseId, int newCapacity);
};

// [DESIGN PATTERN: Facade]
// Integrated here to present a unified REST API facade wrapping course enrollment, waitlists,
// course drops, and class roster queries behind accessible HTTP routes.
class EnrollmentFacade {
private:
    EnrollmentManager* enrollManager;
    ClassRosterManager* rosterManager;
public:
    EnrollmentFacade(EnrollmentManager* e, ClassRosterManager* r)
        : enrollManager(e), rosterManager(r) {}
    void start(int port);
};
