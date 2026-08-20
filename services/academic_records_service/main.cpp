/**
 * @file main.cpp
 * @brief Entry point for the Academic Records Microservice.
 * 
 * [Module: Faculty] & [Module: Student]
 * Initializes database singletons, grade repositories, proxy clients, managers, and starts the HTTP Facade server.
 */

#include "academic_records.hpp"
#include <iostream>
#include "../../shared/Heartbeat.hpp"

int main() {
    std::map<std::string, std::string> dbConfig = {
        {"host", "tcp://mysql:3306"},
        {"user", "root"},
        {"password", "rootpassword"},
        {"schema", "academic_db"}
    };
    Database* db = Database::getInstance(dbConfig);
    
    StudentCourseRepository* scRepo = new StudentCourseRepository(db);
    TempGradeRepository* tgRepo = new TempGradeRepository(db);
    
    CourseCatalogServiceClient* realClient = new CourseCatalogServiceClient();
    ICourseInfoProvider* proxy = new CourseInfoProxy(realClient);
    
    GradeValidator* validator = new GradeValidator();
    AcademicRecordsManager* manager = new AcademicRecordsManager(scRepo, tgRepo, proxy, validator);
    
    AcademicRecordsFacade facade(manager);
    
    startHeartbeat("academic_records_service");
    std::cout << "AcademicRecordsService running on port 5005" << std::endl;
    facade.start(5005);
    
    return 0;
}
