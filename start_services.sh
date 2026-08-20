#!/bin/bash
echo "Starting microservices..."

# Start downstream services in the background
./build/auth_service &
./build/user_service &
./build/course_catalog_service &
./build/enrollment_service &
./build/academic_records_service &
./build/schedule_service &
./build/notification_service &
./build/monitoring_service &
./build/analytics_service &

# Wait a moment for them to bind to ports
sleep 5

# Start the API gateway in the foreground
echo "Starting API Gateway..."
./build/api_gateway
