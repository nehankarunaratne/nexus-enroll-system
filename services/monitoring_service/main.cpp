/**
 * @file main.cpp
 * @brief Entry point for the Monitoring Microservice.
 * 
 * [Module: Administrator]
 * Initializes Mongo database singletons, MonitoringManager, registers AdminAlertObserver,
 * and starts HTTP server for service heartbeat tracking and TCP status checks.
 */

#include "monitoring.hpp"
#include <httplib.h>
#include <iostream>
#include <sys/socket.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include "../../shared/Heartbeat.hpp"

// Raw TCP connect check — returns true if host:port accepts connection
bool checkTcpPort(const std::string& host, int port, int timeoutSec = 2) {
    struct addrinfo hints{}, *result;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &result) != 0) {
        return false;
    }
    
    int sock = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (sock < 0) { freeaddrinfo(result); return false; }
    
    fcntl(sock, F_SETFL, O_NONBLOCK);
    
    int connectResult = connect(sock, result->ai_addr, result->ai_addrlen);
    if (connectResult < 0 && errno == EINPROGRESS) {
        fd_set fdset;
        FD_ZERO(&fdset);
        FD_SET(sock, &fdset);
        struct timeval tv;
        tv.tv_sec = timeoutSec;
        tv.tv_usec = 0;
        if (select(sock + 1, nullptr, &fdset, nullptr, &tv) > 0) {
            int so_error;
            socklen_t len = sizeof(so_error);
            getsockopt(sock, SOL_SOCKET, SO_ERROR, &so_error, &len);
            connectResult = (so_error == 0) ? 0 : -1;
        } else {
            connectResult = -1;
        }
    }
    
    close(sock);
    freeaddrinfo(result);
    return connectResult == 0;
}

int main() {
    MongoDatabase* db = MongoDatabase::getInstance("mongodb://mongodb:27017");
    HeartbeatRepository* hbRepo = new HeartbeatRepository(db);
    SystemErrorRepository* errRepo = new SystemErrorRepository(db);
    
    MonitoringManager* manager = new MonitoringManager(hbRepo, errRepo);
    AdminAlertObserver* alertObserver = new AdminAlertObserver();
    manager->addObserver(alertObserver);
    
    httplib::Server svr;
    svr.Post("/api/monitoring/heartbeat", [manager](const httplib::Request& req, httplib::Response& res) {
        auto json = nlohmann::json::parse(req.body);
        manager->receiveHeartbeat(json["serviceName"]);
        res.set_content(R"({"status":"ok"})", "application/json");
    });

    svr.Get("/api/monitoring/status", [hbRepo, errRepo](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json payload;
        nlohmann::json services = nlohmann::json::object();
        
        auto now = std::chrono::system_clock::now();
        auto currentEpoch = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
        
        // Determine ONLINE/OFFLINE based on heartbeat recency (>60s stale = OFFLINE)
        auto heartbeats = hbRepo->getAllServices();
        for (const auto& hb : heartbeats) {
            std::string status = "OFFLINE";
            try {
                long long lastSeen = std::stoll(hb.lastSeenAt);
                if ((currentEpoch - lastSeen) < 60) {
                    status = "ONLINE";
                }
            } catch (...) {}
            services[hb.serviceName] = status;
        }
        
        // Infrastructure health checks via raw TCP socket connect
        services["kafka"] = checkTcpPort("kafka", 29092) ? "ONLINE" : "OFFLINE";
        services["redis"] = checkTcpPort("redis", 6379) ? "ONLINE" : "OFFLINE";
        services["mysql"] = checkTcpPort("mysql", 3306) ? "ONLINE" : "OFFLINE";
        services["mongodb"] = checkTcpPort("mongodb", 27017) ? "ONLINE" : "OFFLINE";
        
        payload["services"] = services;
        payload["logs"] = errRepo->getRecentLogs();
        
        res.set_content(payload.dump(), "application/json");
        res.status = 200;
    });

    startHeartbeat("monitoring_service");
    std::cout << "Monitoring Service running on port 5008" << std::endl;
    svr.listen("0.0.0.0", 5008);
    
    return 0;
}
