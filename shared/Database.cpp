/**
 * @file Database.cpp
 * @brief Implementation of MySQL and MongoDB Singleton database connection managers.
 * 
 * [Module: Administrator]
 * Implements thread-safe initialization, query execution, and connection pool management
 * supporting shared database access for administrative infrastructure.
 */

#include "Database.hpp"

// [DESIGN PATTERN: Singleton]
// Global static member initialization for MySQL Database Singleton instance.
Database* Database::instance = nullptr;
std::mutex Database::mutex_;

Database::Database(std::map<std::string, std::string> connectionDetails) {
    try {
        sql::Driver* driver = get_driver_instance();
        std::string host = connectionDetails["host"];
        std::string user = connectionDetails["user"];
        std::string pass = connectionDetails["password"];
        std::string schema = connectionDetails["schema"];
        
        connection = driver->connect(host, user, pass);
        connection->setSchema(schema);
    } catch (sql::SQLException &e) {
        connection = nullptr;
    }
}

// [DESIGN PATTERN: Singleton]
// Thread-safe lazy initialization mechanism for retrieving the MySQL Database instance.
Database* Database::getInstance(std::map<std::string, std::string> connectionDetails) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (instance == nullptr) {
        instance = new Database(connectionDetails);
    }
    return instance;
}

sql::Connection* Database::getConnection() {
    return connection;
}

nlohmann::json Database::executeQuery(std::string sql, std::vector<std::string> params) {
    nlohmann::json result = nlohmann::json::array();
    if (!connection) return result;

    try {
        sql::PreparedStatement* pstmt = connection->prepareStatement(sql);
        for (size_t i = 0; i < params.size(); ++i) {
            pstmt->setString(i + 1, params[i]);
        }
        
        sql::ResultSet* res = pstmt->executeQuery();
        sql::ResultSetMetaData* meta = res->getMetaData();
        int numCols = meta->getColumnCount();

        while (res->next()) {
            nlohmann::json row;
            for (int i = 1; i <= numCols; ++i) {
                row[meta->getColumnName(i)] = res->getString(i);
            }
            result.push_back(row);
        }

        delete res;
        delete pstmt;
    } catch (sql::SQLException &e) {
    }
    
    return result;
}

// [DESIGN PATTERN: Singleton]
// Global static member initialization for MongoDB Database Singleton instance.
MongoDatabase* MongoDatabase::instance = nullptr;
std::mutex MongoDatabase::mutex_;

void MongoDatabase::initInstance() {
    static mongocxx::instance inst{};
}

MongoDatabase::MongoDatabase(std::string uri) {
    initInstance();
    mongocxx::uri mongoUri{uri};
    pool = new mongocxx::pool{mongoUri};
}

// [DESIGN PATTERN: Singleton]
// Thread-safe lazy initialization mechanism for acquiring the shared MongoDatabase instance.
MongoDatabase* MongoDatabase::getInstance(std::string uri) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (instance == nullptr) {
        instance = new MongoDatabase(uri);
    }
    return instance;
}

mongocxx::pool::entry MongoDatabase::getConnection() {
    return pool->acquire();
}
