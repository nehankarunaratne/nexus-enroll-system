/**
 * @file main.cpp
 * @brief Entry point for the Notification Microservice.
 * 
 * [Module: Administrator] & [Module: Student]
 * Initializes Mongo database singletons, NotificationManager, Kafka topic event consumers,
 * and maintains background event consumption loops.
 */

#include "notification.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <librdkafka/rdkafkacpp.h>
#include <functional>
#include "../../shared/Heartbeat.hpp"

void consume_loop(const std::string& topic, const std::string& group_id, std::function<void(nlohmann::json)> callback) {
    std::string errstr;
    RdKafka::Conf *conf = RdKafka::Conf::create(RdKafka::Conf::CONF_GLOBAL);
    conf->set("bootstrap.servers", "kafka:29092", errstr);
    conf->set("group.id", group_id, errstr);
    
    RdKafka::KafkaConsumer *consumer = RdKafka::KafkaConsumer::create(conf, errstr);
    delete conf;
    if (!consumer) return;
    
    std::vector<std::string> topics = {topic};
    consumer->subscribe(topics);
    
    while (true) {
        RdKafka::Message *msg = consumer->consume(1000);
        if (msg->err() == RdKafka::ERR_NO_ERROR) {
            std::string payload(static_cast<const char*>(msg->payload()), msg->len());
            try {
                auto j = nlohmann::json::parse(payload);
                callback(j);
            } catch (...) {}
        }
        delete msg;
    }
}

int main() {
    MongoDatabase* db = MongoDatabase::getInstance("mongodb://mongodb:27017");
    NotificationLogRepository* logRepo = new NotificationLogRepository(db);
    NotificationManager* manager = new NotificationManager(logRepo);
    
    EnrollmentEventConsumer enrollConsumer(manager);
    GradeEventConsumer gradeConsumer(manager);
    SystemEventConsumer sysConsumer;
    
    std::thread t1([&]() {
        consume_loop("course-capacity-events", "enrollment_notification_group", [&](nlohmann::json event) {
            std::string type = event.value("type", "");
            if (type == "EnrollmentConfirmed") enrollConsumer.onEnrollmentConfirmed(event);
            else if (type == "SeatFreed") enrollConsumer.onSeatFreed(event);
        });
    });

    std::thread t2([&]() {
        consume_loop("grade-events", "grade_notification_group", [&](nlohmann::json event) {
            std::string type = event.value("type", "");
            if (type == "GradeValidationFailed") gradeConsumer.onGradeValidationFailed(event);
            else if (type == "BatchReady") gradeConsumer.onGradeBatchReady(event);
            else if (type == "GradesPublished") gradeConsumer.onGradesPublished(event);
        });
    });

    std::thread t3([&]() {
        consume_loop("system-alerts", "system_notification_group", [&](nlohmann::json event) {
            sysConsumer.onSystemError(event);
        });
    });

    startHeartbeat("notification_service");
    std::cout << "Notification Service running (listening to Kafka topics)..." << std::endl;
    while(true) {
        std::this_thread::sleep_for(std::chrono::seconds(10));
    }
    
    return 0;
}
