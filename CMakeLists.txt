cmake_minimum_required(VERSION 3.14)
project(NexusEnrollSystem)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
  libbcrypt
  GIT_REPOSITORY https://github.com/trusch/libbcrypt.git
  GIT_TAG        master
)
FetchContent_MakeAvailable(libbcrypt)
include_directories(${libbcrypt_SOURCE_DIR}/include)

# Find Required Packages
find_package(httplib REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(unofficial-mysql-connector-cpp CONFIG REQUIRED)
find_package(bsoncxx CONFIG REQUIRED)
find_package(mongocxx CONFIG REQUIRED)
find_package(hiredis REQUIRED)
find_package(redis++ REQUIRED)
find_package(RdKafka REQUIRED)
find_package(jwt-cpp REQUIRED)

# Shared Core Library (Database and Result schemas)
add_library(SharedCore
    shared/Database.cpp
    shared/Result.cpp
)
target_link_libraries(SharedCore PUBLIC unofficial::mysql-connector-cpp::connector unofficial::mysql-connector-cpp::connector-jdbc $<IF:$<TARGET_EXISTS:mongo::mongocxx_static>,mongo::mongocxx_static,mongo::mongocxx_shared> $<IF:$<TARGET_EXISTS:mongo::bsoncxx_static>,mongo::bsoncxx_static,mongo::bsoncxx_shared> nlohmann_json::nlohmann_json)

# Microservice Target Macro
macro(add_service_target SERVICE_NAME FOLDER MAIN_SRC ADDITIONAL_SRCS)
    add_executable(${SERVICE_NAME} ${FOLDER}/${MAIN_SRC} ${ADDITIONAL_SRCS})
    target_link_libraries(${SERVICE_NAME} 
        SharedCore 
        httplib::httplib 
        nlohmann_json::nlohmann_json 
        unofficial::mysql-connector-cpp::connector 
        unofficial::mysql-connector-cpp::connector-jdbc 
        $<IF:$<TARGET_EXISTS:mongo::mongocxx_static>,mongo::mongocxx_static,mongo::mongocxx_shared>
        $<IF:$<TARGET_EXISTS:redis++::redis++_static>,redis++::redis++_static,redis++::redis++>
        hiredis::hiredis
        RdKafka::rdkafka++
        jwt-cpp::jwt-cpp
        bcrypt
    )
endmacro()

# 1. API Gateway
add_service_target(api_gateway "services/api_gateway" "main.cpp" "")

# 2. Authentication Service
add_service_target(auth_service "services/auth_service" "main.cpp" "services/auth_service/auth_service.cpp")

# 3. User Management Service
add_service_target(user_service "services/user_service" "main.cpp" "services/user_service/user_service.cpp")

# 4. Course Catalog Service
add_service_target(course_catalog_service "services/course_catalog_service" "main.cpp" "services/course_catalog_service/course_catalog.cpp")

# 5. Enrollment Service
add_service_target(enrollment_service "services/enrollment_service" "main.cpp" "services/enrollment_service/enrollment.cpp")

# 6. Academic Records Service
add_service_target(academic_records_service "services/academic_records_service" "main.cpp" "services/academic_records_service/academic_records.cpp")

# 7. Personal Schedule Service
add_service_target(schedule_service "services/schedule_service" "main.cpp" "services/schedule_service/schedule.cpp")

# 8. Notification Service
add_service_target(notification_service "services/notification_service" "main.cpp" "services/notification_service/notification.cpp")

# 9. Monitoring Service
add_service_target(monitoring_service "services/monitoring_service" "main.cpp" "services/monitoring_service/monitoring.cpp")

# 10. Reports & Analytics Service
add_service_target(analytics_service "services/analytics_service" "main.cpp" "services/analytics_service/analytics.cpp")
