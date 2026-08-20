/**
 * @file Result.cpp
 * @brief Implementation of Result container static factory methods and JSON serialization.
 * 
 * [Module: Administrator]
 * Implements standardized API payload construction for cross-service HTTP endpoints.
 */

#include "Result.hpp"

Result::Result(bool success, std::string message, nlohmann::json data, std::string errorCode)
    : success(success), message(std::move(message)), data(std::move(data)), errorCode(std::move(errorCode)) {}

// [DESIGN PATTERN: Factory Method]
// Integrated here to standardize instantiation of positive outcome Result instances without direct constructor invocations.
Result Result::ok(std::string message, nlohmann::json data) {
    return Result(true, std::move(message), std::move(data), "");
}

// [DESIGN PATTERN: Factory Method]
// Integrated here to standardize instantiation of error state Result instances with structured error details.
Result Result::fail(std::string message, std::string errorCode) {
    return Result(false, std::move(message), nullptr, std::move(errorCode));
}

nlohmann::json Result::toJson() const {
    nlohmann::json j;
    j["success"] = success;
    j["message"] = message;
    if (data != nullptr) {
        j["data"] = data;
    }
    if (!errorCode.empty()) {
        j["errorCode"] = errorCode;
    }
    return j;
}
