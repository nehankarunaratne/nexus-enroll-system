/**
 * @file main.cpp
 * @brief Entry point for the Analytics Microservice.
 * 
 * [Module: Administrator]
 * Initializes database singletons, ReportManager strategy context, and starts HTTP server for reporting dashboards.
 */

#include "analytics.hpp"
#include <httplib.h>
#include <iostream>
#include "../../shared/Heartbeat.hpp"

int main() {
    std::map<std::string, std::string> dbConfig = {
        {"host", "tcp://mysql:3306"},
        {"user", "root"},
        {"password", "rootpassword"},
        {"schema", "analytics_db"}
    };
    Database* db = Database::getInstance(dbConfig);
    
    ReportManager manager;
    
    httplib::Server svr;
    
    svr.Post("/api/analytics/report", [&manager](const httplib::Request& req, httplib::Response& res) {
        auto json = nlohmann::json::parse(req.body);
        std::string typeStr = json["type"];
        ReportType type = ReportType::ENROLLMENT_STATS;
        if (typeStr == "FACULTY_WORKLOAD") type = ReportType::FACULTY_WORKLOAD;
        else if (typeStr == "COURSE_POPULARITY") type = ReportType::COURSE_POPULARITY;
        
        Result result = manager.generateReport(type, json.value("filters", nlohmann::json::object()));
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.Get("/api/analytics/dashboard", [&manager](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json dashboard;
        nlohmann::json filters = nlohmann::json::object();
        
        // 1. Enrollment Stats
        Result enrollmentRes = manager.generateReport(ReportType::ENROLLMENT_STATS, filters);
        nlohmann::json depts = nlohmann::json::array();
        if (enrollmentRes.success && enrollmentRes.data.is_array()) {
            for (auto& item : enrollmentRes.data) {
                depts.push_back({
                    {"dept", item.value("department", "")},
                    {"enrolled", item.value("total_enrollments", 0)}
                });
            }
        }
        dashboard["departments"] = depts;

        // 2. Course Popularity
        Result popRes = manager.generateReport(ReportType::COURSE_POPULARITY, filters);
        nlohmann::json popular = nlohmann::json::array();
        if (popRes.success && popRes.data.is_array()) {
            for (auto& item : popRes.data) {
                popular.push_back({
                    {"name", item.value("course_name", "")},
                    {"enrolled", item.value("enrollments", 0)}
                });
            }
        }
        dashboard["popularCourses"] = popular;

        // 3. Faculty Workload
        Result facRes = manager.generateReport(ReportType::FACULTY_WORKLOAD, filters);
        nlohmann::json faculty = nlohmann::json::array();
        if (facRes.success && facRes.data.is_array()) {
            for (auto& item : facRes.data) {
                faculty.push_back({
                    {"lecturer", item.value("faculty_name", "")},
                    {"courses", item.value("courses_taught", 0)},
                    {"load", item.value("total_student_load", 0)}
                });
            }
        }
        dashboard["facultyLoad"] = faculty;

        res.set_content(dashboard.dump(), "application/json");
        res.status = 200;
    });

    startHeartbeat("analytics_service");
    std::cout << "Analytics Service running on port 5007" << std::endl;
    svr.listen("0.0.0.0", 5007);
    
    return 0;
}
