/**
 * @file schedule.hpp
 * @brief Header definitions for Schedule Service, timetable repositories, conflict detection logic, and Facade API endpoints.
 * 
 * [Module: Student]
 * Serves Students generating weekly class timetables, checking schedule overlap conflicts, and tracking active course schedules.
 */

#pragma once
#include <string>
#include <nlohmann/json.hpp>
#include "../../shared/Database.hpp"
#include "../../shared/Result.hpp"

// Data repository managing course time schedules in MongoDB.
class CourseScheduleRepository {
private:
    MongoDatabase* db;
public:
    CourseScheduleRepository(MongoDatabase* db) : db(db) {}
    bool addCourseSchedule(nlohmann::json data);
    nlohmann::json getCourseSchedule(std::string courseId);
};

// Data repository tracking enrolled student schedules in MongoDB.
class StudentCourseScheduleRepository {
private:
    MongoDatabase* db;
public:
    StudentCourseScheduleRepository(MongoDatabase* db) : db(db) {}
    bool addStudentCourseSchedule(nlohmann::json data);
    bool deleteStudentCourseSchedule(std::string studentId, std::string courseId);
    nlohmann::json getStudentCourseSchedule(std::string studentId);
    nlohmann::json updateStudentCourseScheduleIsOngoing(std::string studentId, std::string newValue);
};

// Interface for schedule-related Kafka event consumers.
class IEventConsumer {
public:
    virtual ~IEventConsumer() = default;
};

// Concrete Kafka event consumer updating student schedules upon enrollment or grade dispatches.
class StudentCourseScheduleEventConsumer : public IEventConsumer {
private:
    StudentCourseScheduleRepository* scsRepo;
public:
    StudentCourseScheduleEventConsumer(StudentCourseScheduleRepository* repo) : scsRepo(repo) {}
    void onEnrollmentConfirmed(nlohmann::json event);
    void onSeatFreed(nlohmann::json event);
    void onGradesPublished(nlohmann::json event);
};

// Core logic manager evaluating time slot overlaps and organizing weekly calendar structures.
class ScheduleManager {
private:
    StudentCourseScheduleRepository* scsRepo;
    CourseScheduleRepository* csRepo;
public:
    ScheduleManager(StudentCourseScheduleRepository* s, CourseScheduleRepository* c)
        : scsRepo(s), csRepo(c) {}
    
    nlohmann::json getPastSchedules(std::string studentId);
    nlohmann::json getCurrentSchedules(std::string studentId);
    bool hasOverlaps(nlohmann::json existingSchedules, nlohmann::json targetSchedule);
    Result getCalender(nlohmann::json schedules); 
};

// [DESIGN PATTERN: Facade]
// Integrated here to present a simplified REST API interface for calendar generation and time conflict checking,
// wrapping complex timetable computations and MongoDB schedule lookups behind clean HTTP routes.
class ScheduleFacade {
private:
    ScheduleManager* manager;
public:
    ScheduleFacade(ScheduleManager* m) : manager(m) {}
    void start(int port);
    Result buildCalender(std::string studentId);
    Result checkOverlaps(std::string userId, std::string courseId);
};
