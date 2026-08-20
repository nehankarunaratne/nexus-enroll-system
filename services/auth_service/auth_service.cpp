/**
 * @file auth_service.cpp
 * @brief Implementation of Auth service repositories, password hashing strategies, JWT token operations, and HTTP Facade endpoints.
 * 
 * [Module: Administrator]
 * Implements authentication queries, BCrypt hashing strategy, JWT generation/verification strategy, and REST route dispatching.
 */

#include "auth_service.hpp"
#include <httplib.h>
#include <jwt-cpp/jwt.h>
#include <jwt-cpp/traits/nlohmann-json/defaults.h>
#include <memory>
#include <functional>

// UserRepository Implementation
nlohmann::json UserRepository::getUserById(std::string userId) {
    return db->executeQuery("SELECT c.user_id, c.password_hash, u.role FROM auth_db.credentials c JOIN user_db.users u ON c.user_id = u.id WHERE c.user_id = ?", {userId});
}

bool UserRepository::createUser(std::string userId, std::string passwordHash, std::string role, std::string status) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("INSERT INTO credentials (user_id, password_hash, role, status) VALUES (?, ?, ?, ?)"));
        pstmt->setString(1, userId);
        pstmt->setString(2, passwordHash);
        pstmt->setString(3, role);
        pstmt->setString(4, status);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException &) {
        return false;
    }
}

bool UserRepository::updatePassword(std::string userId, std::string newPasswordHash) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("UPDATE credentials SET password_hash = ? WHERE user_id = ?"));
        pstmt->setString(1, newPasswordHash);
        pstmt->setString(2, userId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException &) {
        return false;
    }
}

bool UserRepository::updateUserStatus(std::string userId, std::string status) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(db->getConnection()->prepareStatement("UPDATE credentials SET status = ? WHERE user_id = ?"));
        pstmt->setString(1, status);
        pstmt->setString(2, userId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException &) {
        return false;
    }
}

#include "bcrypt/BCrypt.hpp"

// [DESIGN PATTERN: Strategy]
// Concrete BCrypt algorithm execution for secure password hashing and verification.
std::string BycryptPasswordHasher::hashPassword(std::string plainText) {
    return BCrypt::generateHash(plainText);
}

bool BycryptPasswordHasher::verifyPassword(std::string plainText, std::string hash) {
    return BCrypt::validatePassword(plainText, hash);
}

// [DESIGN PATTERN: Strategy]
// Concrete JWT token management strategy implementing token creation, cryptographic validation, and payload decoding.
std::string JWTTokenService::generateToken(std::string userId, std::string role) {
    return jwt::create<jwt::traits::nlohmann_json>()
        .set_issuer("auth0")
        .set_type("JWS")
        .set_payload_claim("id", jwt::claim(userId))
        .set_payload_claim("role", jwt::claim(role))
        .sign(jwt::algorithm::hs256{"public_secret_key"});
}

bool JWTTokenService::validateToken(std::string token) {
    try {
        auto decoded = jwt::decode<jwt::traits::nlohmann_json>(token);
        auto verifier = jwt::verify<jwt::traits::nlohmann_json>().allow_algorithm(jwt::algorithm::hs256{"public_secret_key"}).with_issuer("auth0");
        verifier.verify(decoded);
        return true;
    } catch (...) {
        return false;
    }
}

nlohmann::json JWTTokenService::decodeToken(std::string token) {
    nlohmann::json result;
    try {
        auto decoded = jwt::decode<jwt::traits::nlohmann_json>(token);
        result["id"] = decoded.get_payload_claim("id").as_string();
        result["role"] = decoded.get_payload_claim("role").as_string();
    } catch (...) {}
    return result;
}

// AuthManager Implementation
Result AuthManager::login(std::string userId, std::string password) {
    auto users = userRepo->getUserById(userId);
    if (users.empty()) return Result::fail("User not found");
    
    auto user = users[0];
    if (passwordHasher->verifyPassword(password, user["password_hash"])) {
        std::string role = user.contains("role") ? user["role"].get<std::string>() : "Student";
        std::string token = tokenService->generateToken(userId, role);
        nlohmann::json data;
        data["token"] = token;
        return Result::ok("Login successful", data);
    }
    return Result::fail("Invalid password");
}

Result AuthManager::validateSession(std::string token) {
    if (tokenService->validateToken(token)) {
        return Result::ok("Session valid", tokenService->decodeToken(token));
    }
    return Result::fail("Invalid session");
}

Result AuthManager::registerUser(nlohmann::json data) {
    std::string userId = data["userId"];
    std::string password = data["password"];
    std::string role = data["role"];
    std::string status = data["status"];
    
    std::string hash = passwordHasher->hashPassword(password);
    if (userRepo->createUser(userId, hash, role, status)) {
        return Result::ok("User registered successfully");
    }
    return Result::fail("Failed to register user");
}

Result AuthManager::changePassword(std::string userId, std::string oldPass, std::string newPass) {
    auto users = userRepo->getUserById(userId);
    if (users.empty()) return Result::fail("User not found");
    
    auto user = users[0];
    if (passwordHasher->verifyPassword(oldPass, user["password_hash"])) {
        std::string hash = passwordHasher->hashPassword(newPass);
        if (userRepo->updatePassword(userId, hash)) {
            return Result::ok("Password changed successfully");
        }
        return Result::fail("Failed to update password");
    }
    return Result::fail("Invalid old password");
}

// [DESIGN PATTERN: Facade]
// Integrated here to expose REST API endpoints (/login, /register, /validate, /change_password) wrapping internal AuthManager calls.
void AuthFacade::start(int port) {
    httplib::Server svr;
    
    svr.Post("/api/auth/login", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json json; try { json = nlohmann::json::parse(req.body); } catch (const std::exception& e) { std::cout << "JSON parse error: " << e.what() << " body: " << req.body << std::endl; res.status = 500; res.set_content(e.what(), "text/plain"); return; }
        Result result = authManager->login(json["userId"], json["password"]);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 401;
    });

    svr.Post("/api/auth/register", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json json; try { json = nlohmann::json::parse(req.body); } catch (const std::exception& e) { std::cout << "JSON parse error: " << e.what() << " body: " << req.body << std::endl; res.status = 500; res.set_content(e.what(), "text/plain"); return; }
        Result result = authManager->registerUser(json);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.Post("/api/auth/validate", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json json; try { json = nlohmann::json::parse(req.body); } catch (const std::exception& e) { std::cout << "JSON parse error: " << e.what() << " body: " << req.body << std::endl; res.status = 500; res.set_content(e.what(), "text/plain"); return; }
        Result result = authManager->validateSession(json["token"]);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 401;
    });

    svr.Post("/api/auth/change_password", [this](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json json; try { json = nlohmann::json::parse(req.body); } catch (const std::exception& e) { std::cout << "JSON parse error: " << e.what() << " body: " << req.body << std::endl; res.status = 500; res.set_content(e.what(), "text/plain"); return; }
        Result result = authManager->changePassword(json["userId"], json["oldPass"], json["newPass"]);
        res.set_content(result.toJson().dump(), "application/json");
        res.status = result.success ? 200 : 400;
    });

    svr.listen("0.0.0.0", port);
}
