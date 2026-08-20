db = db.getSiblingDB('catalog_db');
db.createCollection('courses');
db.courses.createIndex({ "course_id": 1 });

db = db.getSiblingDB('schedule_db');
db.createCollection('schedules');
db.schedules.createIndex({ "course_id": 1 });

db = db.getSiblingDB('notification_db');
db.createCollection('notifications');
db.notifications.createIndex({ "student_id": 1 });

db = db.getSiblingDB('monitoring_db');
db.createCollection('logs');
db.logs.createIndex({ "timestamp": -1 });
