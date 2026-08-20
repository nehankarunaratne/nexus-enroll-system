/**
 * @file user_service.hpp
 * @brief Header definitions for User Service, student/faculty repositories, and HTTP Facade endpoints.
 * 
 * [Module: Administrator] & [Module: Student] & [Module: Faculty]
 * Serves System Administrators managing user accounts, as well as Students and Faculty members updating profile details.
 */

#pragma once
#include <string>
#include <nlohmann/json.hpp>
#include "../../shared/Database.hpp"
#include "../../shared/Result.hpp"

// Data repository handling core user records in MySQL.
class UserRepository {
private:
    Database* db;
public:
    UserRepository(Database* db) : db(db) {}
    bool addUser(std::string userId, std::string name, std::string status, std::string role);
    bool updateUserStatus(std::string userId, std::string status);
    nlohmann::json getUserById(std::string userId);
};

// Data repository handling student profile records.
class StudentRepository {
private:
    Database* db;
public:
    StudentRepository(Database* db) : db(db) {}
    bool addStudent(std::string studentId, std::string contactInfo, std::string email);
    bool updateStudent(std::string studentId, nlohmann::json data);
    nlohmann::json getStudentById(std::string studentId);
};

// Data repository handling faculty member profiles and department assignments.
class FacultyRepository {
private:
    Database* db;
public:
    FacultyRepository(Database* db) : db(db) {}
    bool addFaculty(std::string memberId, std::string deptId);
    bool updateFaculty(std::string memberId, std::string deptId);
};

// Core manager coordinating user creation, profile editing, and user account deactivation.
class UserManager {
private:
    UserRepository* userRepo;
    StudentRepository* studentRepo;
    FacultyRepository* facultyRepo;
public:
    UserManager(UserRepository* uRepo, StudentRepository* sRepo, FacultyRepository* fRepo)
        : userRepo(uRepo), studentRepo(sRepo), facultyRepo(fRepo) {}
    
    Result addStudentProfile(nlohmann::json data);
    Result editStudentProfile(std::string studentId, nlohmann::json data);
    Result getStudent(std::string studentId);
    Result addFacultyProfile(nlohmann::json data);
    Result editFacultyProfile(std::string memberId, nlohmann::json data);
    Result deactivateUser(std::string userId);
};

// [DESIGN PATTERN: Facade]
// Integrated here to expose a unified REST API facade for student, faculty, and administrative user profile management,
// hiding SQL database persistence and repository orchestration details behind simple HTTP endpoints.
class UserFacade {
private:
    UserManager* userManager;
public:
    UserFacade(UserManager* manager) : userManager(manager) {}
    void start(int port);
};
