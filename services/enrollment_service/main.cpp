/**
 * @file main.cpp
 * @brief Entry point for the Enrollment Microservice.
 * 
 * [Module: Student] & [Module: Faculty]
 * Initializes database singletons, Redis cache connections, enrollment Chain of Responsibility validators,
 * StudentInfoProxy cache client, managers, and starts the EnrollmentFacade HTTP server.
 */

#include "enrollment.hpp"
#include <map>
#include <iostream>
#include "../../shared/Heartbeat.hpp"

int main() {
    std::map<std::string, std::string> dbConfig = {
        {"host", "tcp://mysql:3306"},
        {"user", "root"},
        {"password", "rootpassword"},
        {"schema", "enrollment_db"}
    };
    Database* db = Database::getInstance(dbConfig);
    sw::redis::Redis* redis = new sw::redis::Redis("tcp://redis:6379");
    
    EnrollmentRepository* eRepo = new EnrollmentRepository(db);
    WaitingListRepository* wRepo = new WaitingListRepository(db);
    
    CourseRepository* cRepo = new CourseRepository(db);
    IEnrollmentValidator* capVal = new CapacityValidator(redis, cRepo, eRepo);
    IEnrollmentValidator* preVal = new PrerequisiteValidator();
    IEnrollmentValidator* timeVal = new TimeConflictValidator();
    preVal->setNext(timeVal);
    timeVal->setNext(capVal);
    
    StudentServiceClient* realService = new StudentServiceClient();
    IStudentInfoProvider* proxy = new StudentInfoProxy(realService);
    
    ClassRosterManager* rManager = new ClassRosterManager(eRepo, proxy);
    EnrollmentManager* eManager = new EnrollmentManager(preVal, eRepo, wRepo);
    
    EnrollmentFacade facade(eManager, rManager);
    
    startHeartbeat("enrollment_service");
    std::cout << "EnrollmentService running on port 5004" << std::endl;
    facade.start(5004);
    
    return 0;
}
