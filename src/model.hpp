#pragma once
#include <chrono>
#include <cstdint>
#include <string>
#include <optional>

namespace shunxu {
using Date = std::chrono::sys_days;
enum class Repeat : int { once, daily, weekly, monthly, yearly, until_done, rule };
// Month zero means every month. Order 0..3 means first..fourth, 4 means last.
struct CalendarRule {
    unsigned month, order, mondayBasedDay;
    constexpr unsigned pack() const { return (month*5+order)*7+mondayBasedDay+1; }
    static constexpr CalendarRule unpack(unsigned n) {
        return {(n-1)/35, (n-1)/7%5, (n-1)%7};
    }
};
enum class EventIcon : int { none, cake, dumbbell, books, briefcase, heart, star, television, important, study, cleaning, programming, plane, wrench, pulse, piggy_bank, calendar, flag };
inline constexpr int eventIconCount = static_cast<int>(EventIcon::flag) + 1;
struct Event {
    std::int64_t id{};
    std::string name;
    Date start{};
    Repeat repeat{Repeat::until_done};
    unsigned weekdays{}; // Weekly mask (Monday first) or packed CalendarRule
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
