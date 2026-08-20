/**
 * @file main.cpp
 * @brief Entry point for the User Microservice.
 * 
 * [Module: Administrator] & [Module: Student] & [Module: Faculty]
 * Initializes Database Singletons, User repositories, UserManager, and launches the UserFacade HTTP server.
 */

#include "user_service.hpp"
#include <map>
#include <iostream>
#include "../../shared/Heartbeat.hpp"

int main() {
    std::map<std::string, std::string> dbConfig = {
        {"host", "tcp://mysql:3306"},
        {"user", "root"},
        {"password", "rootpassword"},
        {"schema", "user_db"}
    };
    Database* db = Database::getInstance(dbConfig);
    
    UserRepository* uRepo = new UserRepository(db);
    StudentRepository* sRepo = new StudentRepository(db);
    FacultyRepository* fRepo = new FacultyRepository(db);
    
    UserManager* manager = new UserManager(uRepo, sRepo, fRepo);
    UserFacade facade(manager);
    
    startHeartbeat("user_service");
    std::cout << "UserService running on port 5002" << std::endl;
    facade.start(5002);
    
    return 0;
}
