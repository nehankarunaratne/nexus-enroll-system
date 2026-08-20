/**
 * @file Database.hpp
 * @brief Thread-safe MySQL and MongoDB database connection abstractions.
 * 
 * [Module: Administrator]
 * Shared database access component serving administrative system infrastructure,
 * providing managed single-instance database connections for transactional MySQL queries
 * and document-based MongoDB operations across microservices.
 */

#ifndef NEXUS_SHARED_DATABASE_HPP
#define NEXUS_SHARED_DATABASE_HPP

#include <string>
#include <map>
#include <vector>
#include <mutex>
#include <nlohmann/json.hpp>
#include <jdbc/mysql_connection.h>
#include <jdbc/cppconn/driver.h>
#include <jdbc/cppconn/exception.h>
#include <jdbc/cppconn/prepared_statement.h>
#include <mongocxx/client.hpp>
#include <mongocxx/pool.hpp>
#include <mongocxx/instance.hpp>

// [DESIGN PATTERN: Singleton]
// Integrated here to ensure a single, thread-safe instance of the MySQL database connection
// is shared throughout the service process, preventing duplicate connections and resource leaks.
class Database {
private:
    static Database* instance;
    static std::mutex mutex_;
    sql::Connection* connection;

    Database(std::map<std::string, std::string> connectionDetails);

public:
    // Delete copy constructor and assignment operator
    Database(const Database&) = delete;
    void operator=(const Database&) = delete;

    static Database* getInstance(std::map<std::string, std::string> connectionDetails);
    sql::Connection* getConnection();
    nlohmann::json executeQuery(std::string sql, std::vector<std::string> params);
};

// [DESIGN PATTERN: Singleton]
// Integrated here to manage a single, thread-safe instance of the MongoDB connection pool
// across the service lifecycle, facilitating efficient document database operations.
class MongoDatabase {
private:
    static MongoDatabase* instance;
    static std::mutex mutex_;
    mongocxx::pool* pool;
    static void initInstance();

    MongoDatabase(std::string uri);

public:
    MongoDatabase(const MongoDatabase&) = delete;
    void operator=(const MongoDatabase&) = delete;

    static MongoDatabase* getInstance(std::string uri);
    mongocxx::pool::entry getConnection();
};

#endif // NEXUS_SHARED_DATABASE_HPP
