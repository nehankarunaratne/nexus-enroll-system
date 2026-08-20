/**
 * @file Heartbeat.hpp
 * @brief Dynamic service registration and health monitoring heartbeat utility.
 * 
 * [Module: Administrator]
 * Shared background monitoring component that automatically dispatches periodic health status
 * heartbeats from individual microservices to the central monitoring service.
 */

#pragma once
#include <string>
#include <thread>
#include <chrono>
#include <iostream>
#include <httplib.h>
#include <nlohmann/json.hpp>

// Shared heartbeat sender invoked by microservices on startup to register and maintain health state.
inline void startHeartbeat(const std::string& serviceName, int intervalSeconds = 30) {
    std::thread([serviceName, intervalSeconds]() {
        while (true) {
            try {
                httplib::Client cli("localhost", 5008);
                cli.set_connection_timeout(2);
                nlohmann::json body;
                body["serviceName"] = serviceName;
                cli.Post("/api/monitoring/heartbeat", body.dump(), "application/json");
            } catch (...) {
                std::cerr << "[Heartbeat] Failed to send heartbeat for " << serviceName << std::endl;
            }
            std::this_thread::sleep_for(std::chrono::seconds(intervalSeconds));
        }
    }).detach();
}
