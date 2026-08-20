/**
 * @file monitoring.hpp
 * @brief Header definitions for Monitoring Service, heartbeat repository, system error logs, and Observer pattern alert mechanisms.
 * 
 * [Module: Administrator]
 * Serves System Administrators monitoring infrastructure health, dynamic service heartbeats, TCP connection checks,
 * and automated alert notifications upon service degradation or gateway failure.
 */

#pragma once
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "../../shared/Database.hpp"

struct HeartbeatRecord {
    std::string serviceName;
    std::string lastSeenAt; 
};

struct MonitoringEvent {
    std::string type;
    std::string serviceName;
    std::string details;
};

// Data repository tracking microservice heartbeat timestamps in MongoDB.
class HeartbeatRepository {
private:
    MongoDatabase* db;
public:
    HeartbeatRepository(MongoDatabase* db) : db(db) {}
    void recordHeartbeat(std::string serviceName);
    HeartbeatRecord getLastSeen(std::string serviceName);
    std::vector<HeartbeatRecord> getAllServices();
};

// Data repository logging system errors and failures in MongoDB.
class SystemErrorRepository {
private:
    MongoDatabase* db;
public:
    SystemErrorRepository(MongoDatabase* db) : db(db) {}
    bool logError(std::string serviceName, std::string message, std::string severity);
    std::vector<nlohmann::json> getRecentLogs();
};

// [DESIGN PATTERN: Observer]
// Integrated here to define the Observer interface for health status updates,
// enabling detached observer components to react asynchronously to system degradation events.
class IMonitoringObserver {
public:
    virtual ~IMonitoringObserver() = default;
    virtual void onMonitoringEvent(MonitoringEvent event) = 0;
};

// Concrete Observer component broadcasting critical system failure alerts to administrators via Kafka topics.
class AdminAlertObserver : public IMonitoringObserver {
public:
    void onMonitoringEvent(MonitoringEvent event) override;
};

// [DESIGN PATTERN: Observer]
// Subject class in the Observer pattern maintaining a register of observers (IMonitoringObserver)
// and notifying them automatically upon receiving gateway or service error events.
class MonitoringManager {
private:
    HeartbeatRepository* hbRepo;
    SystemErrorRepository* errRepo;
    std::vector<IMonitoringObserver*> observers;
    void notifyObservers(MonitoringEvent event);
public:
    MonitoringManager(HeartbeatRepository* h, SystemErrorRepository* e) : hbRepo(h), errRepo(e) {}
    void receiveHeartbeat(std::string serviceName);
    void checkForStaleServices();
    void reportGatewayFailure(std::string serviceName, std::string errorDetails);
    void addObserver(IMonitoringObserver* o);
};
