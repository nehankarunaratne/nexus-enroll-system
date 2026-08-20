/**
 * @file notification.hpp
 * @brief Header definitions for Notification Service, notification log repository, Factory Method pattern notifiers, and Kafka event consumers.
 * 
 * [Module: Administrator] & [Module: Student]
 * Serves System Administrators managing notification delivery across channels, and Students receiving email/alert notifications
 * upon grade publication, course enrollment confirmation, or waitlist updates.
 */

#pragma once
#include <string>
#include <memory>
#include <nlohmann/json.hpp>
#include "../../shared/Database.hpp"
#include "../../shared/Result.hpp"

// Data repository handling notification logs in MongoDB.
class NotificationLogRepository {
private:
    MongoDatabase* db;
public:
    NotificationLogRepository(MongoDatabase* db) : db(db) {}
    bool logNotification(std::string recipientId, std::string recipientType, std::string type, std::string message, std::string courseId);
    nlohmann::json getLogsByUser(std::string recipientId);
};

// Interface for notification dispatchers.
class INotifier {
public:
    virtual ~INotifier() = default;
    virtual bool send(std::string recipientId, std::string subject, std::string message) = 0;
};

// Concrete Notifier delivering email notifications.
class EmailNotifier : public INotifier {
public:
    bool send(std::string recipientId, std::string subject, std::string message) override;
};

// Concrete Notifier delivering system alert notifications.
class SystemAlertNotifier : public INotifier {
public:
    bool send(std::string recipientId, std::string subject, std::string message) override;
};

// [DESIGN PATTERN: Factory Method]
// Integrated here to abstract the creation of suitable INotifier instances (EmailNotifier vs SystemAlertNotifier)
// dynamically based on the target notification type, promoting loose coupling between notification handlers and dispatch mechanisms.
class NotifierFactory {
public:
    static std::shared_ptr<INotifier> createNotifier(std::string type);
};

// Core manager dispatching notifications based on academic, enrollment, and system events.
class NotificationManager {
private:
    NotificationLogRepository* logRepo;
public:
    NotificationManager(NotificationLogRepository* lRepo) : logRepo(lRepo) {}
    
    void processEnrollmentSuccess(nlohmann::json event);
    void processCourseDrop(nlohmann::json event);
    void processGradeValidationFailed(nlohmann::json event);
    void processGradeBatchReady(nlohmann::json event);
    void processGradesPublished(nlohmann::json event);
    void processSeatFreed(nlohmann::json event);
};

// Consumer component processing enrollment Kafka events.
class EnrollmentEventConsumer {
private:
    NotificationManager* manager;
public:
    EnrollmentEventConsumer(NotificationManager* m) : manager(m) {}
    void onEnrollmentConfirmed(nlohmann::json event);
    void onSeatFreed(nlohmann::json event);
};

// Consumer component processing grade Kafka events.
class GradeEventConsumer {
private:
    NotificationManager* manager;
public:
    GradeEventConsumer(NotificationManager* m) : manager(m) {}
    void onGradeValidationFailed(nlohmann::json event);
    void onGradeBatchReady(nlohmann::json event);
    void onGradesPublished(nlohmann::json event);
};

// Consumer component processing system error Kafka events.
class SystemEventConsumer {
public:
    void onSystemError(nlohmann::json event);
};
