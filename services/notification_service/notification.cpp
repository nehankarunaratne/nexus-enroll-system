/**
 * @file notification.cpp
 * @brief Implementation of Notification Service log repository, Factory Method creation, and Kafka event consumers.
 * 
 * [Module: Administrator] & [Module: Student]
 * Implements MongoDB notification logging queries, Factory Method instantiation of email/alert dispatchers, and event consumers.
 */

#include "notification.hpp"
#include <iostream>
#include <bsoncxx/json.hpp>
#include <bsoncxx/builder/stream/document.hpp>
#include <mongocxx/client.hpp>

// Repositories Implementation
bool NotificationLogRepository::logNotification(std::string recipientId, std::string recipientType, std::string type, std::string message, std::string courseId) {
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["notification_logs"];
        bsoncxx::builder::stream::document doc;
        doc << "recipientId" << recipientId
            << "recipientType" << recipientType
            << "type" << type
            << "message" << message
            << "courseId" << courseId;
        coll.insert_one(doc.view());
        return true;
    } catch (...) { return false; }
}
nlohmann::json NotificationLogRepository::getLogsByUser(std::string recipientId) { 
    nlohmann::json arr = nlohmann::json::array();
    try {
        auto client = db->getConnection();
        auto coll = (*client)["nexus"]["notification_logs"];
        bsoncxx::builder::stream::document filter;
        filter << "recipientId" << recipientId;
        auto cursor = coll.find(filter.view());
        for (auto&& doc : cursor) {
            arr.push_back(nlohmann::json::parse(bsoncxx::to_json(doc)));
        }
    } catch (...) {}
    return arr;
}

// Concrete Email Notifier Implementation
bool EmailNotifier::send(std::string recipientId, std::string subject, std::string message) {
    std::string payload = "{\"to\":\"" + recipientId + "\", \"subject\":\"" + subject + "\", \"body\":\"" + message + "\"}";
    std::cout << "DISPATCHED EMAIL PAYLOAD: " << payload << std::endl;
    return true;
}

// Concrete System Alert Notifier Implementation
bool SystemAlertNotifier::send(std::string recipientId, std::string subject, std::string message) {
    std::string payload = "{\"alert_to\":\"" + recipientId + "\", \"alert_subject\":\"" + subject + "\", \"alert_message\":\"" + message + "\"}";
    std::cout << "DISPATCHED ALERT PAYLOAD: " << payload << std::endl;
    return true;
}

// [DESIGN PATTERN: Factory Method]
// Integrated here to instantiate concrete INotifier products dynamically depending on the channel type string.
std::shared_ptr<INotifier> NotifierFactory::createNotifier(std::string type) {
    if (type == "EMAIL") return std::make_shared<EmailNotifier>();
    return std::make_shared<SystemAlertNotifier>();
}

// Notification Manager Implementation
void NotificationManager::processEnrollmentSuccess(nlohmann::json event) {
    auto notifier = NotifierFactory::createNotifier("EMAIL");
    notifier->send(event["studentId"], "Enrollment Success", "You have been enrolled.");
    logRepo->logNotification(event["studentId"], "Student", "Enrollment", "Enrollment Success", event.value("courseId", ""));
}
void NotificationManager::processCourseDrop(nlohmann::json event) {
    auto notifier = NotifierFactory::createNotifier("EMAIL");
    notifier->send(event["studentId"], "Course Dropped", "You have dropped the course.");
}
void NotificationManager::processGradeValidationFailed(nlohmann::json event) {
    auto notifier = NotifierFactory::createNotifier("ALERT");
    notifier->send(event["facultyId"], "Grade Validation Failed", "Check your grade submissions.");
}
void NotificationManager::processGradeBatchReady(nlohmann::json event) {
    auto notifier = NotifierFactory::createNotifier("ALERT");
    notifier->send(event["facultyId"], "Batch Ready", "Grades batch is ready.");
}
void NotificationManager::processGradesPublished(nlohmann::json event) {
    auto notifier = NotifierFactory::createNotifier("EMAIL");
    notifier->send(event["studentId"], "Grades Published", "Your grades are available.");
}
void NotificationManager::processSeatFreed(nlohmann::json event) {
    auto notifier = NotifierFactory::createNotifier("EMAIL");
    notifier->send(event["studentId"], "Seat Freed", "A waitlist seat opened up.");
}

// Event Consumers Implementation
void EnrollmentEventConsumer::onEnrollmentConfirmed(nlohmann::json event) { manager->processEnrollmentSuccess(event); }
void EnrollmentEventConsumer::onSeatFreed(nlohmann::json event) { manager->processSeatFreed(event); }

void GradeEventConsumer::onGradeValidationFailed(nlohmann::json event) { manager->processGradeValidationFailed(event); }
void GradeEventConsumer::onGradeBatchReady(nlohmann::json event) { manager->processGradeBatchReady(event); }
void GradeEventConsumer::onGradesPublished(nlohmann::json event) { manager->processGradesPublished(event); }

void SystemEventConsumer::onSystemError(nlohmann::json event) {
    auto notifier = NotifierFactory::createNotifier("ALERT");
    notifier->send("ADMIN", "System Error", event["message"]);
}
