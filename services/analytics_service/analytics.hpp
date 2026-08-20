/**
 * @file analytics.hpp
 * @brief Header definitions for Analytics Service report algorithms and management.
 * 
 * [Module: Administrator]
 * Provides analytical reporting engines for system administrators to evaluate enrollment metrics,
 * faculty workload distribution, and course popularity statistics using flexible reporting strategies.
 */

#pragma once
#include <string>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include "../../shared/Database.hpp"
#include "../../shared/Result.hpp"

// [DESIGN PATTERN: Strategy]
// Integrated here to define a common interface for analytical report generation algorithms.
// Allows the ReportManager to interchange reporting logic dynamically without changing client code.
class IReportGenerator {
public:
    virtual ~IReportGenerator() = default;
    virtual Result generate(nlohmann::json filters) = 0;
};

// Concrete Strategy for calculating department enrollment statistics.
class EnrollmentStatsReportGenerator : public IReportGenerator {
public:
    Result generate(nlohmann::json filters) override;
};

// Concrete Strategy for evaluating faculty teaching workload and student loads.
class FacultyWorkloadReportGenerator : public IReportGenerator {
public:
    Result generate(nlohmann::json filters) override;
};

// Concrete Strategy for aggregating course popularity rankings based on total enrollments.
class CoursePopularityReportGenerator : public IReportGenerator {
public:
    Result generate(nlohmann::json filters) override;
};

enum class ReportType {
    ENROLLMENT_STATS,
    FACULTY_WORKLOAD,
    COURSE_POPULARITY
};

// [DESIGN PATTERN: Strategy]
// Context class that maintains references to concrete strategy implementations (IReportGenerator)
// and delegates report generation to the selected strategy based on the requested ReportType.
class ReportManager {
private:
    std::map<ReportType, std::shared_ptr<IReportGenerator>> generators;
public:
    ReportManager();
    Result generateReport(ReportType type, nlohmann::json filters);
};
