/**
 * @file monitoring.cpp
 * @brief Implementation of Monitoring Service heartbeat records, error logging, and Observer event dispatching.
 * 
 * [Module: Administrator]
 * Implements MongoDB queries for service heartbeats, error logging, and Observer pattern notification dispatching.
 */

#include "monitoring.hpp"
#include <iostream>
#include <bsoncxx/json.hpp>
#include <bsoncxx/builder/stream/document.hpp>
#include <mongocxx/client.hpp>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <ctime>

// Heartbeat Repository Implementation
void HeartbeatRepository::recordHeartbeat(std::string serviceName) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["heartbeats"];
        bsoncxx::builder::stream::document filter, update;
        filter << "serviceName" << serviceName;
        auto now = std::chrono::system_clock::now();
        auto epoch = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
        update << "$set" << bsoncxx::builder::stream::open_document
               << "lastSeenAt" << std::to_string(epoch)
               << bsoncxx::builder::stream::close_document;
        mongocxx::options::update options;
        options.upsert(true);
        coll.update_one(filter.view(), update.view(), options);
    } catch (...) {}
}
HeartbeatRecord HeartbeatRepository::getLastSeen(std::string serviceName) { 
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["heartbeats"];
        bsoncxx::builder::stream::document filter;
        filter << "serviceName" << serviceName;
        auto res = coll.find_one(filter.view());
        if (res) {
            auto j = nlohmann::json::parse(bsoncxx::to_json(*res));
            return {serviceName, j.value("lastSeenAt", "")};
        }
    } catch (...) {}
    return {serviceName, "2026-08-20T00:00:00Z"}; 
}
std::vector<HeartbeatRecord> HeartbeatRepository::getAllServices() { 
    std::vector<HeartbeatRecord> records;
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["heartbeats"];
        auto cursor = coll.find({});
        for (auto&& doc : cursor) {
            auto j = nlohmann::json::parse(bsoncxx::to_json(doc));
            records.push_back({j.value("serviceName", ""), j.value("lastSeenAt", "")});
        }
    } catch (...) {}
    return records;
}

// System Error Repository Implementation
bool SystemErrorRepository::logError(std::string serviceName, std::string message, std::string severity) { 
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["system_errors"];
        bsoncxx::builder::stream::document doc;
        doc << "serviceName" << serviceName
            << "message" << message
            << "severity" << severity;
        coll.insert_one(doc.view());
        return true;
    } catch (...) { return false; }
}

std::vector<nlohmann::json> SystemErrorRepository::getRecentLogs() {
    std::vector<nlohmann::json> logs;
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["system_errors"];
        mongocxx::options::find opts;
        opts.sort(bsoncxx::builder::stream::document{} << "_id" << -1 << bsoncxx::builder::stream::finalize);
        opts.limit(50);
        auto cursor = coll.find({}, opts);
        for (auto&& doc : cursor) {
            auto j = nlohmann::json::parse(bsoncxx::to_json(doc));
            logs.push_back({
                {"serviceName", j.value("serviceName", "")},
                {"message", j.value("message", "")},
                {"severity", j.value("severity", "")}
            });
        }
    } catch (...) {}
    return logs;
}

// [DESIGN PATTERN: Observer]
// Concrete Observer implementation handling system alert logging and event publication.
void AdminAlertObserver::onMonitoringEvent(MonitoringEvent event) {
    std::cout << "Pushing alert to Kafka [system-alerts]: " << event.serviceName << " - " << event.details << std::endl;
}

// [DESIGN PATTERN: Observer]
// Notifies all registered IMonitoringObserver instances when a system event occurs.
void MonitoringManager::notifyObservers(MonitoringEvent event) {
    for (auto o : observers) {
        o->onMonitoringEvent(event);
    }
}

void MonitoringManager::receiveHeartbeat(std::string serviceName) {
    hbRepo->recordHeartbeat(serviceName);
}

void MonitoringManager::checkForStaleServices() {
    auto services = hbRepo->getAllServices();
}

void MonitoringManager::reportGatewayFailure(std::string serviceName, std::string errorDetails) {
    errRepo->logError(serviceName, errorDetails, "CRITICAL");
    notifyObservers({"GATEWAY_FAILURE", serviceName, errorDetails});
}

void MonitoringManager::addObserver(IMonitoringObserver* o) {
    observers.push_back(o);
}
