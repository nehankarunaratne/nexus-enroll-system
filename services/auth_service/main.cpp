/**
 * @file main.cpp
 * @brief Entry point for the Auth Microservice.
 * 
 * [Module: Administrator]
 * Instantiates Database Singleton, Auth repositories, Password Hashing strategy, JWT Token service strategy,
 * AuthManager, and launches the AuthFacade HTTP server.
 */

#include "auth_service.hpp"
#include <map>
#include <iostream>
#include "../../shared/Heartbeat.hpp"

int main() {
    std::map<std::string, std::string> dbConfig = {
        {"host", "tcp://mysql:3306"},
        {"user", "root"},
        {"password", "rootpassword"},
        {"schema", "auth_db"}
    };
    Database* db = Database::getInstance(dbConfig);
    
    UserRepository* repo = new UserRepository(db);
    ITokenService* tokenService = new JWTTokenService();
    IPasswordHasher* hasher = new BycryptPasswordHasher();
    
    AuthManager* manager = new AuthManager(repo, tokenService, hasher);
    AuthFacade facade(manager);
    
    startHeartbeat("auth_service");
    std::cout << "AuthService running on port 5001" << std::endl;
    facade.start(5001);
    
    return 0;
}
