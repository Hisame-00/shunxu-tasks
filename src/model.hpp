#pragma once
#include <chrono>
#include <cstdint>
#include <string>
#include <optional>

namespace shunxu {
using Date = std::chrono::sys_days;
enum class Repeat : int { once, daily, weekly, monthly, yearly, until_done };
enum class EventIcon : int { none, cake, dumbbell, books, briefcase, heart, star, television, important, study, cleaning, programming, plane, wrench, pulse, piggy_bank, calendar, flag };
inline constexpr int eventIconCount = static_cast<int>(EventIcon::flag) + 1;
struct Event {
    std::int64_t id{};
    std::string name;
    Date start{};
    Repeat repeat{Repeat::until_done};
    unsigned weekdays{}; // bit 0 = Monday, bit 6 = Sunday
    std::string description{}; // Optional source text (Markdown); versioned with the event.
    EventIcon icon{EventIcon::none};
};
struct Occurrence { Event event; Date date; bool done{}; };
Date make_date(int year,unsigned month,unsigned day);
Date parse_date(const std::string& value);
Date parse_display_date(const std::string& value);
std::string date_string(Date value);
unsigned weekday_bit(Date day);
bool occurs(const Event& event,Date day);
void validate(const Event& event);
}
