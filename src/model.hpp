#pragma once
#include <chrono>
#include <cstdint>
#include <string>
#include <optional>

namespace shunxu {
using Date = std::chrono::sys_days;
enum class Repeat : int { once, daily, weekly, monthly, yearly, until_done };
struct Event {
    std::int64_t id{};
    std::string name;
    Date start{};
    Repeat repeat{Repeat::once};
    unsigned weekdays{}; // bit 0 = Monday, bit 6 = Sunday
    std::string description{}; // Optional source text (Markdown); versioned with the event.
};
struct Occurrence { Event event; Date date; bool done{}; };
Date make_date(int year,unsigned month,unsigned day);
Date parse_date(const std::string& value);
std::string date_string(Date value);
unsigned weekday_bit(Date day);
bool occurs(const Event& event,Date day);
void validate(const Event& event);
}
