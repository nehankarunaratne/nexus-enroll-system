/**
 * @file auth_service.hpp
 * @brief Header definitions for Authentication Service, credential validation, token generation, and password hashing strategies.
 * 
 * [Module: Administrator]
 * Central security and identity management component serving system administration, handling user authentication,
 * JWT token generation, session validation, and credential management across all system roles.
 */

#pragma once
#include <string>
#include <map>
#include <vector>
#include <nlohmann/json.hpp>
#include "../../shared/Database.hpp"
#include "../../shared/Result.hpp"

// Data repository handling credential persistence and user access records in the auth database.
class UserRepository {
private:
    Database* db;
public:
    UserRepository(Database* db) : db(db) {}
    nlohmann::json getUserById(std::string userId);
    bool createUser(std::string userId, std::string passwordHash, std::string role, std::string status);
    bool updatePassword(std::string userId, std::string newPasswordHash);
    bool updateUserStatus(std::string userId, std::string status);
};

// [DESIGN PATTERN: Strategy]
// Integrated here to encapsulate password hashing algorithms behind a common strategy interface,
// allowing seamless swapping of encryption algorithms (e.g. BCrypt, Argon2) without altering AuthManager.
class IPasswordHasher {
public:
    virtual ~IPasswordHasher() = default;
    virtual std::string hashPassword(std::string plainText) = 0;
    virtual bool verifyPassword(std::string plainText, std::string hash) = 0;
};

// Concrete Strategy implementation using BCrypt for password hashing and verification.
class BycryptPasswordHasher : public IPasswordHasher {
public:
    std::string hashPassword(std::string plainText) override;
    bool verifyPassword(std::string plainText, std::string hash) override;
};

// [DESIGN PATTERN: Strategy]
// Integrated here to abstract security token generation and verification algorithms behind a unified interface,
// supporting different token mechanisms (e.g. JWT, OAuth2) dynamically.
class ITokenService {
public:
    virtual ~ITokenService() = default;
    virtual std::string generateToken(std::string userId, std::string role) = 0;
    virtual bool validateToken(std::string token) = 0;
    virtual nlohmann::json decodeToken(std::string token) = 0;
};

// Concrete Strategy implementation managing JSON Web Tokens (JWT).
class JWTTokenService : public ITokenService {
public:
    std::string generateToken(std::string userId, std::string role) override;
    bool validateToken(std::string token) override;
    nlohmann::json decodeToken(std::string token) override;
};

// Manager class handling authentication logic, session verification, user registration, and password changes.
class AuthManager {
private:
    UserRepository* userRepo;
    ITokenService* tokenService;
    IPasswordHasher* passwordHasher;
public:
    AuthManager(UserRepository* repo, ITokenService* tokenSvc, IPasswordHasher* hasher)
        : userRepo(repo), tokenService(tokenSvc), passwordHasher(hasher) {}
    
    Result login(std::string userId, std::string password);
    Result validateSession(std::string token);
    Result registerUser(nlohmann::json data);
    Result changePassword(std::string userId, std::string oldPass, std::string newPass);
};

// [DESIGN PATTERN: Facade]
// Integrated here to provide a unified HTTP REST API facade for authentication endpoints,
// simplifying client interaction with complex underlying authentication, hashing, and token services.
class AuthFacade {
private:
    AuthManager* authManager;
public:
    AuthFacade(AuthManager* manager) : authManager(manager) {}
    void start(int port);
};
