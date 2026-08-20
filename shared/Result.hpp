/**
 * @file Result.hpp
 * @brief Standardized API response encapsulation class across microservices.
 * 
 * [Module: Administrator]
 * Shared infrastructure component facilitating consistent data exchange, status tracking,
 * and error formatting between service facades and clients.
 */

#ifndef NEXUS_SHARED_RESULT_HPP
#define NEXUS_SHARED_RESULT_HPP

#include <string>
#include <nlohmann/json.hpp>

// Class representing unified API execution outcome across services.
class Result {
public:
    bool success;
    std::string message;
    nlohmann::json data;
    std::string errorCode;

    // [DESIGN PATTERN: Factory Method]
    // Static factory method for constructing successful API response objects with optional payload data.
    static Result ok(std::string message, nlohmann::json data = nullptr);

    // [DESIGN PATTERN: Factory Method]
    // Static factory method for constructing failed API response objects with failure reason and error code.
    static Result fail(std::string message, std::string errorCode = "");

    nlohmann::json toJson() const;

private:
    Result(bool success, std::string message, nlohmann::json data, std::string errorCode);
};

#endif // NEXUS_SHARED_RESULT_HPP
