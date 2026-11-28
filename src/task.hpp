#pragma once
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>
#include <stdexcept>

enum class Priority { Low = 1, Medium, High };

struct Task {
    int id;
    std::string title;
    std::string subject;
    std::string deadline;
    Priority priority;
    bool done = false;
};

inline bool validDate(const std::string& date) {
    using namespace std::chrono;
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') return false;
    for (int i : {0, 1, 2, 3, 5, 6, 8, 9})
        if (date[i] < '0' || date[i] > '9') return false;
    const int y = std::stoi(date.substr(0, 4));
    const auto m = static_cast<unsigned>(std::stoi(date.substr(5, 2)));
    const auto d = static_cast<unsigned>(std::stoi(date.substr(8, 2)));
    return y > 0 && year_month_day{year{y}, month{m}, day{d}}.ok();
}

inline std::string localToday() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _MSC_VER
    if (::localtime_s(&local, &now) != 0)
        throw std::runtime_error("Could not determine the local date.");
#else
    const auto* converted = std::localtime(&now);
    if (!converted) throw std::runtime_error("Could not determine the local date.");
    local = *converted;
#endif
    std::ostringstream out;
    out << std::put_time(&local, "%Y-%m-%d");
    return out.str();
}

inline const char* priorityName(Priority priority) {
    switch (priority) {
    case Priority::Low: return "LOW";
    case Priority::Medium: return "MEDIUM";
    case Priority::High: return "HIGH";
    }
    return "?";
}
