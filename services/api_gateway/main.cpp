/**
 * @file main.cpp
 * @brief Entry point for API Gateway service handling reverse proxying, JWT verification, and caching.
 * 
 * [Module: Administrator]
 * Central API Gateway component serving system infrastructure by routing requests, verifying RBAC permissions,
 * caching read-heavy endpoints in Redis, and forwarding requests to internal microservices.
 */

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <chrono>
#include <httplib.h>
#include <jwt-cpp/jwt.h>
#include <jwt-cpp/traits/nlohmann-json/defaults.h>
#include <sw/redis++/redis++.h>
#include <nlohmann/json.hpp>
#include "../../shared/Result.hpp"
#include "../../shared/Heartbeat.hpp"

using namespace httplib;

// Helper function to resolve target service port from API route path.
int getTargetPort(const std::string& path) {
    if (path.find("/api/auth") == 0) return 5001;
    if (path.find("/api/users") == 0) return 5002;
    if (path.find("/api/courses") == 0) return 5003;
    if (path.find("/api/enrollment") == 0) return 5004;
    if (path.find("/api/academic") == 0) return 5005;
    if (path.find("/api/roster") == 0) return 5004;
    if (path.find("/api/schedule") == 0) return 5006;
    if (path.find("/api/analytics") == 0) return 5007;
    if (path.find("/api/monitoring") == 0) return 5008;
    return 0; // Route not mapped
}

// Role-Based Access Control authorization evaluator.
bool isAuthorized(const std::string& path, const std::string& role, const std::string& method) {
    // Admin only routes
    if (path.find("/api/courses/manage") == 0 || 
        path.find("/api/enrollment/override") == 0 || 
        path.find("/api/analytics") == 0 ||
        path.find("/api/monitoring") == 0 ||
        (path.find("/api/users") == 0 && (method == "POST" || method == "PUT" || method == "DELETE"))) {
        return role == "Admin";
    }
    // Faculty only routes
    if (path.find("/api/academic/grades/process") == 0 || 
        path.find("/api/academic/grades/publish") == 0 || 
        path.find("/api/academic/grades/pending") == 0 || 
        path.find("/api/courses/requests") == 0 ||
        path.find("/api/roster") == 0) {
        return role == "Faculty";
    }
    // Student routes
    if (path.find("/api/enrollment/enroll") == 0 || 
        path.find("/api/enrollment/unenroll") == 0 || 
        path.find("/api/schedule") == 0 || 
        path.find("/api/courses/view") == 0) {
        return role == "Student";
    }
    return true;
}

int main() {
    Server svr;
    
    // Configure thread pool to handle concurrent HTTP requests
    svr.new_task_queue = [] { return new ThreadPool(16); };

    // In-memory Redis caching
    sw::redis::Redis redis("tcp://redis:6379");

    // [DESIGN PATTERN: Proxy]
    // Integrated here as a Gateway Proxy handler that intercepts all HTTP requests, performs JWT verification,
    // enforces Role-Based Access Control (RBAC), handles Redis caching, and proxies downstream calls.
    auto proxy_handler = [&redis](const Request& req, Response& res) {
        // Implement CORS headers handling for frontend web application integration
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "*");

        if (req.method == "OPTIONS") {
            res.status = 200;
            return;
        }

        std::string path = req.path;
        
        // Implement Redis TTL caching (5-minute TTL) for read-heavy endpoints
        if (req.method == "GET" && (path.find("/api/courses/view") == 0 || path.find("/api/courses/catalog") == 0)) {
            try {
                auto cached = redis.get("cache:" + path);
                if (cached) {
                    res.set_content(*cached, "application/json");
                    res.status = 200;
                    return;
                }
            } catch (...) {}
        }

        std::string userId = "";
        std::string userRole = "";

        // Intercept all incoming requests except authentication endpoints
        if (path != "/api/auth/login" && path != "/api/auth/register") {
            if (!req.has_header("Authorization")) {
                res.status = 401;
                res.set_content(::Result::fail("Missing Authorization header", "AUTH_MISSING").toJson().dump(), "application/json");
                return;
            }

            std::string authHeader = req.get_header_value("Authorization");
            if (authHeader.substr(0, 7) != "Bearer ") {
                res.status = 401;
                res.set_content(::Result::fail("Invalid Authorization format", "AUTH_INVALID_FORMAT").toJson().dump(), "application/json");
                return;
            }

            std::string token = authHeader.substr(7);
            try {
                // Extract and verify the Bearer JWT from Authorization header using public secret key
                auto decoded = jwt::decode<jwt::traits::nlohmann_json>(token);
                auto verifier = jwt::verify<jwt::traits::nlohmann_json>()
                    .allow_algorithm(jwt::algorithm::hs256{"public_secret_key"});
                
                verifier.verify(decoded);

                // Extract user role (Student, Faculty, Admin) and inject claims (X-User-Id, X-User-Role)
                if (decoded.has_payload_claim("role")) {
                    userRole = decoded.get_payload_claim("role").as_string();
                }
                if (decoded.has_payload_claim("id")) {
                    userId = decoded.get_payload_claim("id").as_string();
                }

                if (!isAuthorized(path, userRole, req.method)) {
                    res.status = 403;
                    res.set_content(::Result::fail("Forbidden: Insufficient role permissions", "AUTH_FORBIDDEN").toJson().dump(), "application/json");
                    return;
                }
            } catch (const std::exception& e) {
                res.status = 401;
                res.set_content(::Result::fail("Invalid or expired token", "AUTH_INVALID_TOKEN").toJson().dump(), "application/json");
                return;
            }
        }

        // Proxy traffic to downstream microservice ports
        int targetPort = getTargetPort(path);
        if (targetPort == 0) {
            res.status = 404;
            res.set_content(::Result::fail("Service not found or mapping missing", "SERVICE_NOT_FOUND").toJson().dump(), "application/json");
            return;
        }

        Client cli("localhost", targetPort);
        Headers headers = req.headers;
        headers.erase("Host");
        headers.erase("Authorization"); // Security practice: downstream uses claims injected
        headers.erase("Content-Length");
        headers.erase("Content-Type");
        headers.erase("Accept-Encoding");
        
        // Inject claims into upstream headers
        if (!userId.empty()) headers.emplace("X-User-Id", userId);
        if (!userRole.empty()) headers.emplace("X-User-Role", userRole);

        httplib::Result downstream_res;
        std::string contentType = req.has_header("Content-Type") ? req.get_header_value("Content-Type") : "text/plain";
        
        if (req.method == "GET") {
            downstream_res = cli.Get(path, headers);
        } else if (req.method == "POST") {
            downstream_res = cli.Post(path, headers, req.body, contentType);
        } else if (req.method == "PUT") {
            downstream_res = cli.Put(path, headers, req.body, contentType);
        } else if (req.method == "DELETE") {
            downstream_res = cli.Delete(path, headers, req.body, contentType);
        } else if (req.method == "PATCH") {
            downstream_res = cli.Patch(path, headers, req.body, contentType);
        }

        if (downstream_res) {
            res.status = downstream_res->status;
            res.body = downstream_res->body;
            for (auto& h : downstream_res->headers) {
                if (h.first != "Content-Length" && h.first != "Transfer-Encoding" && h.first != "Content-Encoding") {
                    res.set_header(h.first, h.second);
                }
            }

            // Cache the result with 5-minute TTL (300 seconds)
            if (req.method == "GET" && res.status == 200 && (path.find("/api/courses/view") == 0 || path.find("/api/courses/catalog") == 0)) {
                try {
                    redis.setex("cache:" + path, std::chrono::seconds(300), res.body);
                } catch (...) {}
            }

            // Invalidate cache if courses are modified
            if ((req.method == "POST" || req.method == "PUT" || req.method == "DELETE") && (res.status == 200 || res.status == 201) && path.find("/api/courses/manage") == 0) {
                try {
                    redis.del("cache:/api/courses/catalog");
                } catch (...) {}
            }
        } else {
            res.status = 502;
            res.set_content(::Result::fail("Bad Gateway - Downstream unreachable", "BAD_GATEWAY").toJson().dump(), "application/json");
        }

        return;
    }; svr.Get(".*", proxy_handler); svr.Post(".*", proxy_handler); svr.Put(".*", proxy_handler); svr.Delete(".*", proxy_handler); svr.Patch(".*", proxy_handler); svr.Options(".*", proxy_handler);

    // Create services/api_gateway listening on port 8080
    startHeartbeat("api_gateway");
    std::cout << "API Gateway Service starting on 0.0.0.0:8080..." << std::endl;
    svr.listen("0.0.0.0", 8080);
    return 0;
}
