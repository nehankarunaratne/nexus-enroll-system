/**
 * @file main.cpp
 * @brief Entry point for the Schedule Microservice.
 * 
 * [Module: Student]
 * Initializes Mongo database singletons, Schedule repositories, Kafka topic event consumers,
 * ScheduleManager, and starts the ScheduleFacade HTTP server.
 */

#include "schedule.hpp"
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
    
    CourseScheduleRepository* csRepo = new CourseScheduleRepository(db);
    StudentCourseScheduleRepository* scsRepo = new StudentCourseScheduleRepository(db);
    
    StudentCourseScheduleEventConsumer* consumer = new StudentCourseScheduleEventConsumer(scsRepo);
    
    std::thread t1([&]() {
        consume_loop("course-capacity-events", "schedule_notification_group", [&](nlohmann::json event) {
            std::string type = event.value("type", "");
            if (type == "EnrollmentConfirmed") consumer->onEnrollmentConfirmed(event);
            else if (type == "SeatFreed") consumer->onSeatFreed(event);
        });
    });
    t1.detach();

    ScheduleManager* manager = new ScheduleManager(scsRepo, csRepo);
    ScheduleFacade facade(manager);
    
    startHeartbeat("schedule_service");
    std::cout << "ScheduleService running on port 5006" << std::endl;
    facade.start(5006);
    
    return 0;
}
