/**
 * @file analytics.cpp
 * @brief Implementation of report generation strategies and ReportManager strategy context.
 * 
 * [Module: Administrator]
 * Implements SQL analytical queries for enrollment metrics, faculty workload calculations,
 * and course popularity metrics.
 */

#include "analytics.hpp"
#include <memory>

Database* getDb() {
    return Database::getInstance({});
}

// [DESIGN PATTERN: Strategy]
// Concrete strategy algorithm executing departmental enrollment aggregations.
Result EnrollmentStatsReportGenerator::generate(nlohmann::json filters) {
    nlohmann::json data = nlohmann::json::array();
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(getDb()->getConnection()->prepareStatement(
            "SELECT c.department, COUNT(e.student_id) as total_enrollments "
            "FROM enrollment_db.enrollments e "
            "JOIN academic_db.courses c ON e.course_id = c.id "
            "GROUP BY c.department"
        ));
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        while (res->next()) {
            data.push_back({
                {"department", res->getString("department")},
                {"total_enrollments", res->getInt("total_enrollments")}
            });
        }
    } catch (...) {}
    return Result::ok("Enrollment stats generated", data);
}

// [DESIGN PATTERN: Strategy]
// Concrete strategy algorithm calculating faculty course loads and total student counts.
Result FacultyWorkloadReportGenerator::generate(nlohmann::json filters) {
    nlohmann::json data = nlohmann::json::array();
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(getDb()->getConnection()->prepareStatement(
            "SELECT f.name as faculty_name, COUNT(DISTINCT c.id) as courses_taught, COUNT(e.student_id) as total_student_load "
            "FROM user_db.FacultyProfiles f "
            "JOIN academic_db.courses c ON f.id = c.instructor_id "
            "LEFT JOIN enrollment_db.enrollments e ON c.id = e.course_id "
            "GROUP BY f.id, f.name"
        ));
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        while (res->next()) {
            data.push_back({
                {"faculty_name", res->getString("faculty_name")},
                {"courses_taught", res->getInt("courses_taught")},
                {"total_student_load", res->getInt("total_student_load")}
            });
        }
    } catch (...) {}
    return Result::ok("Faculty workload generated", data);
}

// [DESIGN PATTERN: Strategy]
// Concrete strategy algorithm determining course popularity based on descending enrollment counts.
Result CoursePopularityReportGenerator::generate(nlohmann::json filters) {
    nlohmann::json data = nlohmann::json::array();
    try {
        auto pstmt = std::unique_ptr<sql::PreparedStatement>(getDb()->getConnection()->prepareStatement(
            "SELECT c.title as course_name, COUNT(e.student_id) as enrollments "
            "FROM academic_db.courses c "
            "LEFT JOIN enrollment_db.enrollments e ON c.id = e.course_id "
            "GROUP BY c.id, c.title "
            "ORDER BY enrollments DESC"
        ));
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        while (res->next()) {
            data.push_back({
                {"course_name", res->getString("course_name")},
                {"enrollments", res->getInt("enrollments")}
            });
        }
    } catch (...) {}
    return Result::ok("Course popularity generated", data);
}

// [DESIGN PATTERN: Strategy]
// Integrated here to allow the ReportManager to dynamically switch between FacultyWorkload, EnrollmentStats,
// and CoursePopularity reporting algorithms at runtime without modifying the context class.
ReportManager::ReportManager() {
    generators[ReportType::ENROLLMENT_STATS] = std::make_shared<EnrollmentStatsReportGenerator>();
    generators[ReportType::FACULTY_WORKLOAD] = std::make_shared<FacultyWorkloadReportGenerator>();
    generators[ReportType::COURSE_POPULARITY] = std::make_shared<CoursePopularityReportGenerator>();
}

Result ReportManager::generateReport(ReportType type, nlohmann::json filters) {
    if (generators.find(type) != generators.end()) {
        return generators[type]->generate(filters);
    }
    return Result::fail("Report generator not found");
}
