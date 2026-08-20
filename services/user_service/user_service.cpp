/**
 * @file user_service.cpp
 * @brief Implementation of User Service repositories, UserManager profile operations, and Facade REST routes.
 * 
 * [Module: Administrator] & [Module: Student] & [Module: Faculty]
 * Implements SQL persistence queries for user profiles, profile creation/deactivation workflows, and HTTP endpoint handlers.
 */

#include "user_service.hpp"
#include <httplib.h>
#include <memory>

// Repositories Implementation
bool UserRepository::addUser(std::string userId, std::string name, std::string status, std::string role) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("INSERT INTO users (id, name, status, role) VALUES (?, ?, ?, ?)"));
        pstmt->setString(1, userId);
        pstmt->setString(2, name);
        pstmt->setString(3, status);
        pstmt->setString(4, role);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException &) {
        return false;
    }
}

bool UserRepository::updateUserStatus(std::string userId, std::string status) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("UPDATE users SET status = ? WHERE id = ?"));
        pstmt->setString(1, status);
        pstmt->setString(2, userId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException &) {
        return false;
    }
}

nlohmann::json UserRepository::getUserById(std::string userId) {
    return db->executeQuery("SELECT * FROM users WHERE id = ?", {userId});
}

bool StudentRepository::addStudent(std::string studentId, std::string contactInfo, std::string email) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("INSERT INTO students (student_id, contact_info, email) VALUES (?, ?, ?)"));
        pstmt->setString(1, studentId);
        pstmt->setString(2, contactInfo);
        pstmt->setString(3, email);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException &) {
        return false;
    }
}

bool StudentRepository::updateStudent(std::string studentId, nlohmann::json data) {
    std::string contactInfo = data.contains("contactInfo") ? data["contactInfo"].get<std::string>() : "";
    std::string email = data.contains("email") ? data["email"].get<std::string>() : "";
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("UPDATE students SET contact_info = ?, email = ? WHERE student_id = ?"));
        pstmt->setString(1, contactInfo);
        pstmt->setString(2, email);
        pstmt->setString(3, studentId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException &) {
        return false;
    }
}

nlohmann::json StudentRepository::getStudentById(std::string studentId) {
    return db->executeQuery("SELECT * FROM StudentProfiles WHERE id = ?", {studentId});
}

bool FacultyRepository::addFaculty(std::string memberId, std::string deptId) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("INSERT INTO faculty (member_id, dept_id) VALUES (?, ?)"));
        pstmt->setString(1, memberId);
        pstmt->setString(2, deptId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException &) {
        return false;
    }
}

bool FacultyRepository::updateFaculty(std::string memberId, std::string deptId) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("UPDATE faculty SET dept_id = ? WHERE member_id = ?"));
        pstmt->setString(1, deptId);
        pstmt->setString(2, memberId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException &) {
        return false;
    }
}

// UserManager Implementation
Result UserManager::addStudentProfile(nlohmann::json data) {
    std::string userId = data["userId"];
    std::string name = data["name"];
    std::string contactInfo = data["contactInfo"];
    std::string email = data["email"];
    
    userRepo->addUser(userId, name, "ACTIVE", "Student");
    studentRepo->addStudent(userId, contactInfo, email);
    
    return Result::ok("Student profile added");
}

Result UserManager::editStudentProfile(std::string studentId, nlohmann::json data) {
    studentRepo->updateStudent(studentId, data);
    return Result::ok("Student profile updated");
}
Result UserManager::getStudent(std::string studentId) {
    nlohmann::json student = studentRepo->getStudentById(studentId);
    if (student.empty() || !student.is_array() || student.size() == 0) {
        return Result::fail("Student not found", "NOT_FOUND");
    }
    return Result::ok("Student retrieved", student[0]);
}

Result UserManager::addFacultyProfile(nlohmann::json data) {
    std::string userId = data["userId"];
    std::string name = data["name"];
    std::string deptId = data["deptId"];
    
    userRepo->addUser(userId, name, "ACTIVE", "Faculty");
    facultyRepo->addFaculty(userId, deptId);
    
    return Result::ok("Faculty profile added");
}

Result UserManager::editFacultyProfile(std::string memberId, nlohmann::json data) {
    facultyRepo->updateFaculty(memberId, data["deptId"]);
    return Result::ok("Faculty profile updated");
}

Result UserManager::deactivateUser(std::string userId) {
    userRepo->updateUserStatus(userId, "INACTIVE");
    return Result::ok("User deactivated");
}

// [DESIGN PATTERN: Facade]
// Integrated here to expose HTTP REST API endpoints (/api/users/student, /api/users/faculty) wrapping user management operations.
void UserFacade::start(int port) {
    httplib::Server svr;
    
    svr.Post("/api/users/student", [this](const httplib::Request& req, httplib::Response& res) {
        auto json = nlohmann::json::parse(req.body);
        Result result = userManager->addStudentProfile(json);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.Get(R"(/api/users/student/([^/]+))", [this](const httplib::Request& req, httplib::Response& res) {
        std::string studentId = req.matches[1];
        Result result = userManager->getStudent(studentId);
        res.set_content(result.success ? result.data.dump() : result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : (result.message == "Student not found" ? 404 : 400);
    });

    svr.Put(R"(/api/users/student/([^/]+))", [this](const httplib::Request& req, httplib::Response& res) {
        std::string studentId = req.matches[1];
        auto json = nlohmann::json::parse(req.body);
        Result result = userManager->editStudentProfile(studentId, json);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.Post("/api/users/faculty", [this](const httplib::Request& req, httplib::Response& res) {
        auto json = nlohmann::json::parse(req.body);
        Result result = userManager->addFacultyProfile(json);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.Put(R"(/api/users/faculty/([^/]+))", [this](const httplib::Request& req, httplib::Response& res) {
        std::string memberId = req.matches[1];
        auto json = nlohmann::json::parse(req.body);
        Result result = userManager->editFacultyProfile(memberId, json);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.Delete(R"(/api/users/([^/]+))", [this](const httplib::Request& req, httplib::Response& res) {
        std::string userId = req.matches[1];
        Result result = userManager->deactivateUser(userId);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.listen("0.0.0.0", port);
}
