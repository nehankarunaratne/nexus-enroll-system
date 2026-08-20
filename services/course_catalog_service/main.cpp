/**
 * @file main.cpp
 * @brief Entry point for the Course Catalog Microservice.
 * 
 * [Module: Administrator] & [Module: Faculty]
 * Initializes Mongo database singletons, validation chain handlers, Kafka consumers, and launches the CourseCatalogFacade HTTP server.
 */

#include "course_catalog.hpp"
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
    
    CourseRepository* cRepo = new CourseRepository(db);
    DegreeRepository* dRepo = new DegreeRepository(db);
    
    ICourseValidator* validator = new ScheduleOverlapValidator();
    IEnrollmentServiceClient* eClient = new EnrollmentServiceHttpClient();
    
    CapacityEventConsumer* capacityConsumer = new CapacityEventConsumer(cRepo);
    
    std::thread t1([&]() {
        consume_loop("course-capacity-events", "course_catalog_group", [&](nlohmann::json event) {
            std::string type = event.value("type", "");
            if (type == "CapacityInitialized") capacityConsumer->onCapacityInitialized(event);
            else if (type == "CapacityUpdated") capacityConsumer->onCapacityUpdated(event);
        });
    });
    t1.detach();
    
    CourseCatalogManager* manager = new CourseCatalogManager(validator, cRepo, dRepo, eClient);
    CourseCatalogFacade facade(manager);
    
    startHeartbeat("course_catalog_service");
    std::cout << "CourseCatalogService running on port 5003" << std::endl;
    facade.start(5003);
    
    return 0;
}
