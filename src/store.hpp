#pragma once
#include "model.hpp"
#include <filesystem>
#include <vector>
struct sqlite3;
namespace shunxu {
class Store {
    sqlite3* db_{};
public:
    explicit Store(const std::filesystem::path& path);
    ~Store();
    Store(const Store&)=delete;
    Store& operator=(const Store&)=delete;
    std::int64_t add(const Event& event);
    std::vector<Event> events() const;
    void edit(const Event& event,Date effective);
    std::optional<Event> current(std::int64_t id,Date date) const;
    struct Version { Event event; Date effective; };
    std::vector<Version> versions() const;
    struct Window { Event event; Date first,last; };
    // Effective windows, including the completion-day cutoff of carry-forward events.
    std::vector<Window> schedule(Date last,std::optional<Date> asOf={}) const;
    std::vector<std::vector<Occurrence>> range(Date first,Date last,bool descriptions=true,std::optional<Date> asOf={}) const;
    std::vector<Occurrence> day(Date date,bool descriptions=true,std::optional<Date> asOf={}) const;
    void mark(std::int64_t id,Date date,bool done);
    std::vector<std::int64_t> taskOrder() const;
    void taskOrder(const std::vector<std::int64_t>& ids);
    void erase(std::int64_t id);
    bool hasWallpaper() const;
    std::vector<unsigned char> wallpaper() const;
    void wallpaper(const std::vector<unsigned char>& bytes);
    void backup(const std::filesystem::path& destination) const;
    void restore(const std::filesystem::path& source);
    std::optional<std::string> preference(const std::string& key) const;
    void preference(const std::string& key,const std::string& value);
};
}
