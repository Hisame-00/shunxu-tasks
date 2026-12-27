#include "winsqlite_compat.hpp"
#include "store.hpp"
#ifdef _WIN32
// Windows SDK places WinSQLite headers in the winsqlite subdirectory.
#if __has_include(<winsqlite/winsqlite3.h>)
#include <winsqlite/winsqlite3.h>
#elif __has_include(<winsqlite3.h>)
#include <winsqlite3.h>
#else
#error "Windows SDK WinSQLite header is missing; install the Windows SDK."
#endif
#else
#include <sqlite3.h>
#endif
#include <stdexcept>
#include <unordered_set>
#include <map>
#include <algorithm>
#include <limits>
namespace shunxu {
namespace {
void check(int rc,sqlite3* db){
    if(rc!=SQLITE_OK)throw std::runtime_error(db?sqlite3_errmsg(db):"SQLite error");
}
void exec(sqlite3* db,const char* sql){check(sqlite3_exec(db,sql,nullptr,nullptr,nullptr),db);}
struct ReadSnapshot {
    sqlite3* db;
    explicit ReadSnapshot(sqlite3* connection):db(sqlite3_get_autocommit(connection)?connection:nullptr){
        if(db)exec(db,"BEGIN");
    }
    ~ReadSnapshot(){if(db)sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);}
    ReadSnapshot(const ReadSnapshot&)=delete;
};
std::size_t rangeSize(Date first,Date last){
    if(last<first||(last-first).count()>3660)throw std::invalid_argument("Invalid range");
    return static_cast<std::size_t>((last-first).count()+1);
}
template<class Add>
void forEachOccurrence(const Store::Window& window,Date first,Add add){
    for(auto date=std::max(first,window.first);date<=window.last;date+=std::chrono::days{1})
        if(occurs(window.event,date))add(date);
}
struct Statement {
    sqlite3* db;sqlite3_stmt* s{};
    Statement(sqlite3* d,const char* sql):db(d){check(sqlite3_prepare_v2(d,sql,-1,&s,nullptr),d);}
    ~Statement(){sqlite3_finalize(s);}
    Statement(const Statement&)=delete;
    void text(int i,const std::string& v){
        if(v.size()>static_cast<std::size_t>(std::numeric_limits<int>::max()))throw std::length_error("Text exceeds SQLite binding capacity");
        check(sqlite3_bind_text(s,i,v.data(),static_cast<int>(v.size()),SQLITE_TRANSIENT),db);
    }
    void integer(int i,std::int64_t v){check(sqlite3_bind_int64(s,i,v),db);}
    bool next(){int rc=sqlite3_step(s);if(rc==SQLITE_ROW)return true;if(rc==SQLITE_DONE)return false;throw std::runtime_error(sqlite3_errmsg(db));}
    void reset(){check(sqlite3_reset(s),db);}
    std::string string(int i){auto p=sqlite3_column_text(s,i);return p?std::string(reinterpret_cast<const char*>(p),static_cast<std::size_t>(sqlite3_column_bytes(s,i))):std::string{};}
    std::int64_t number(int i){return sqlite3_column_int64(s,i);}
};
Event read(Statement& q){
    Event e{q.number(0),q.string(1),parse_date(q.string(2)),static_cast<Repeat>(q.number(3)),static_cast<unsigned>(q.number(4)),q.string(5),static_cast<EventIcon>(q.number(6))};
    validate(e);return e;
}
void migrateCarry(sqlite3* db){
    // SQLite cannot change a CHECK constraint in place. Keep all identities and
    // references while replacing only the parent table in a single transaction.
    exec(db,"PRAGMA foreign_keys=OFF");
    try{
        exec(db,"BEGIN IMMEDIATE");
        exec(db,"CREATE TABLE events_new(id INTEGER PRIMARY KEY,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL CHECK(repeat BETWEEN 0 AND 5),weekdays INTEGER NOT NULL CHECK(weekdays BETWEEN 0 AND 127));"
                "INSERT INTO events_new SELECT id,name,start,repeat,weekdays FROM events;"
                "DROP TABLE events;ALTER TABLE events_new RENAME TO events;PRAGMA user_version=4;");
        {Statement integrity(db,"PRAGMA foreign_key_check");if(integrity.next())throw std::runtime_error("Invalid references after schema update");}
        exec(db,"COMMIT");
    }catch(...){sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);sqlite3_exec(db,"PRAGMA foreign_keys=ON",nullptr,nullptr,nullptr);throw;}
    exec(db,"PRAGMA foreign_keys=ON");
}
void migrateDescription(sqlite3* db){
    // Schema 5: add optional text without rewriting existing names or version history.
    exec(db,"BEGIN IMMEDIATE");
    try{
        exec(db,"ALTER TABLE events ADD COLUMN description TEXT NOT NULL DEFAULT '';"
                "ALTER TABLE event_versions ADD COLUMN description TEXT NOT NULL DEFAULT '';"
                "PRAGMA user_version=5;");
        {Statement integrity(db,"PRAGMA foreign_key_check");if(integrity.next())throw std::runtime_error("Invalid references after description upgrade");}
        exec(db,"COMMIT");
    }catch(...){sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);throw;}
}
void migrateIcon(sqlite3* db){
    // Schema 6: keep the icon with each historical event version.
    exec(db,"BEGIN IMMEDIATE");
    try{
        exec(db,"ALTER TABLE events ADD COLUMN icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 6);"
                "ALTER TABLE event_versions ADD COLUMN icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 6);"
                "PRAGMA user_version=6;");
        exec(db,"COMMIT");
    }catch(...){sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);throw;}
}
void migrateNoWallpaper(sqlite3* db){
    exec(db,"BEGIN IMMEDIATE");
    try{
        exec(db,"DROP TABLE IF EXISTS wallpaper;"
                "DELETE FROM preferences WHERE key IN ('wallpaperFolder','wallpaperShadeDark','wallpaperShadeLight','wallpaperX','wallpaperY');"
                "PRAGMA user_version=7;");
        exec(db,"COMMIT");
    }catch(...){sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);throw;}
}
void migrateRedesign(sqlite3* db){
    exec(db,"PRAGMA foreign_keys=OFF");
    try{
        exec(db,"BEGIN IMMEDIATE");
        exec(db,"CREATE TABLE events_new(id INTEGER PRIMARY KEY,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL CHECK(repeat BETWEEN 0 AND 5),weekdays INTEGER NOT NULL CHECK(weekdays BETWEEN 0 AND 127),description TEXT NOT NULL DEFAULT '',icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 11));"
                "INSERT INTO events_new SELECT id,name,start,repeat,weekdays,description,icon FROM events;"
                "CREATE TABLE versions_new(event_id INTEGER NOT NULL REFERENCES events(id) ON DELETE CASCADE,effective TEXT NOT NULL,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL,weekdays INTEGER NOT NULL,description TEXT NOT NULL DEFAULT '',icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 11),PRIMARY KEY(event_id,effective));"
                "INSERT INTO versions_new SELECT event_id,effective,name,start,repeat,weekdays,description,icon FROM event_versions;"
                "DROP TABLE event_versions;DROP TABLE events;ALTER TABLE events_new RENAME TO events;ALTER TABLE versions_new RENAME TO event_versions;"
                "UPDATE preferences SET value='SLATE' WHERE key='theme' AND value='DARK';"
                "UPDATE preferences SET value='2' WHERE key='calendar.mode' AND value='0';"
                "PRAGMA user_version=8;");
        {Statement integrity(db,"PRAGMA foreign_key_check");if(integrity.next())throw std::runtime_error("Invalid references after redesign upgrade");}
        exec(db,"COMMIT");
    }catch(...){sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);sqlite3_exec(db,"PRAGMA foreign_keys=ON",nullptr,nullptr,nullptr);throw;}
    exec(db,"PRAGMA foreign_keys=ON");
}
void migrateCalendarRules(sqlite3* db){
    exec(db,"PRAGMA foreign_keys=OFF");
    try{
        exec(db,"BEGIN IMMEDIATE");
        exec(db,"CREATE TABLE events_new(id INTEGER PRIMARY KEY,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL CHECK(repeat BETWEEN 0 AND 6),weekdays INTEGER NOT NULL CHECK(weekdays BETWEEN 0 AND 455),description TEXT NOT NULL DEFAULT '',icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 17));"
                "INSERT INTO events_new SELECT id,name,start,repeat,weekdays,description,icon FROM events;"
                "CREATE TABLE versions_new(event_id INTEGER NOT NULL REFERENCES events(id) ON DELETE CASCADE,effective TEXT NOT NULL,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL,weekdays INTEGER NOT NULL,description TEXT NOT NULL DEFAULT '',icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 17),PRIMARY KEY(event_id,effective));"
                "INSERT INTO versions_new SELECT event_id,effective,name,start,repeat,weekdays,description,icon FROM event_versions;"
                "DROP TABLE event_versions;DROP TABLE events;ALTER TABLE events_new RENAME TO events;ALTER TABLE versions_new RENAME TO event_versions;"
                "PRAGMA user_version=10;");
        {Statement integrity(db,"PRAGMA foreign_key_check");if(integrity.next())throw std::runtime_error("Invalid references after calendar rule migration");}
        exec(db,"COMMIT");
    }catch(...){sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);sqlite3_exec(db,"PRAGMA foreign_keys=ON",nullptr,nullptr,nullptr);throw;}
    exec(db,"PRAGMA foreign_keys=ON");
}
}
Store::Store(const std::filesystem::path& path){
    if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path());
    const auto utf8=path.u8string();
    auto rc=sqlite3_open_v2(reinterpret_cast<const char*>(utf8.c_str()),&db_,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,nullptr);
    try{
        check(rc,db_);check(sqlite3_busy_timeout(db_,3000),db_);
        exec(db_,"PRAGMA foreign_keys=ON");
        int schema=0;{Statement version(db_,"PRAGMA user_version");if(!version.next()||version.number(0)>10)throw std::runtime_error("Unsupported native schema");schema=int(version.number(0));}
        if(schema>=3){
            {Statement tables(db_,schema<7?"SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name IN ('events','event_versions','completion','preferences','wallpaper')":"SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name IN ('events','event_versions','completion','preferences')");
            if(!tables.next()||tables.number(0)!=(schema<7?5:4))throw std::runtime_error("Not a native database");}
            if(schema==3)migrateCarry(db_);
            if(schema<5)migrateDescription(db_);
            if(schema<6)migrateIcon(db_);
            if(schema<7)migrateNoWallpaper(db_);
            if(schema<8)migrateRedesign(db_);
            if(schema<10)migrateCalendarRules(db_);
            return;
        }
        // Reject unrelated databases instead of modifying them.
        {Statement foreign(db_,"SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' AND name NOT IN ('events','event_versions','completion','preferences','wallpaper')");
        if(foreign.next()&&foreign.number(0)!=0)throw std::runtime_error("Not a native database");}
        exec(db_,"BEGIN IMMEDIATE");
        exec(db_,"CREATE TABLE IF NOT EXISTS events(id INTEGER PRIMARY KEY,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL CHECK(repeat BETWEEN 0 AND 4),weekdays INTEGER NOT NULL CHECK(weekdays BETWEEN 0 AND 127));"
                 "CREATE TABLE IF NOT EXISTS completion(event_id INTEGER NOT NULL REFERENCES events(id) ON DELETE CASCADE,day TEXT NOT NULL,PRIMARY KEY(event_id,day));"
                 "CREATE INDEX IF NOT EXISTS completion_day ON completion(day,event_id);"
                 "CREATE TABLE IF NOT EXISTS preferences(key TEXT PRIMARY KEY,value TEXT NOT NULL);");
        exec(db_,"CREATE TABLE IF NOT EXISTS event_versions(event_id INTEGER NOT NULL REFERENCES events(id) ON DELETE CASCADE,effective TEXT NOT NULL,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL,weekdays INTEGER NOT NULL,PRIMARY KEY(event_id,effective));"
                 "INSERT OR IGNORE INTO event_versions(event_id,effective,name,start,repeat,weekdays) SELECT id,start,name,start,repeat,weekdays FROM events WHERE NOT EXISTS(SELECT 1 FROM event_versions v WHERE v.event_id=events.id);");
        exec(db_,"CREATE TABLE IF NOT EXISTS wallpaper(id INTEGER PRIMARY KEY CHECK(id=1),content BLOB NOT NULL);PRAGMA user_version=3;");
        exec(db_,"COMMIT");migrateCarry(db_);migrateDescription(db_);migrateIcon(db_);migrateNoWallpaper(db_);migrateRedesign(db_);migrateCalendarRules(db_);
    }catch(...){if(db_){sqlite3_close(db_);db_=nullptr;}throw;}
}
Store::~Store(){if(db_)sqlite3_close(db_);}
std::int64_t Store::add(const Event& e){
    validate(e);exec(db_,"BEGIN IMMEDIATE");
    try{
        Statement q(db_,"INSERT INTO events(name,start,repeat,weekdays,description,icon) VALUES(?,?,?,?,?,?)");
        q.text(1,e.name);q.text(2,date_string(e.start));q.integer(3,int(e.repeat));q.integer(4,e.weekdays);q.text(5,e.description);q.integer(6,int(e.icon));q.next();
        auto id=sqlite3_last_insert_rowid(db_);
        Statement v(db_,"INSERT INTO event_versions(event_id,effective,name,start,repeat,weekdays,description,icon) VALUES(?,?,?,?,?,?,?,?)");
        v.integer(1,id);v.text(2,date_string(e.start));v.text(3,e.name);v.text(4,date_string(e.start));v.integer(5,int(e.repeat));v.integer(6,e.weekdays);v.text(7,e.description);v.integer(8,int(e.icon));v.next();
        exec(db_,"COMMIT");return id;
    }catch(...){sqlite3_exec(db_,"ROLLBACK",nullptr,nullptr,nullptr);throw;}
}
std::vector<Event> Store::events()const{
    Statement q(db_,"SELECT event_id,name,start,repeat,weekdays,description,icon FROM event_versions v WHERE effective=(SELECT MAX(effective) FROM event_versions x WHERE x.event_id=v.event_id) ORDER BY event_id");
    std::vector<Event> out;while(q.next())out.push_back(read(q));return out;
}
std::vector<Store::Version> Store::versions()const{
    Statement q(db_,"SELECT event_id,name,start,repeat,weekdays,description,icon,effective FROM event_versions ORDER BY event_id,effective");
    std::vector<Version> out;while(q.next())out.push_back({read(q),parse_date(q.string(7))});return out;
}
std::vector<Store::Window> Store::schedule(Date last,std::optional<Date> asOf)const{
    ReadSnapshot snapshot(db_);
    auto all=versions();std::vector<Window> out;
    Date carryStart{};
    std::optional<Statement> firstCompletion;
    auto completedBetween=[&](std::int64_t id,Date first,Date end)->std::optional<Date>{
        if(!firstCompletion)firstCompletion.emplace(db_,"SELECT day FROM completion WHERE event_id=? AND day>=? AND day<=? ORDER BY day LIMIT 1");
        auto& q=*firstCompletion;
        q.reset();q.integer(1,id);q.text(2,date_string(first));q.text(3,date_string(end));
        if(q.next())return parse_date(q.string(0));
        return {};
    };
    for(std::size_t i=0;i<all.size();++i){
        auto& v=all[i];auto end=last;
        if(i+1<all.size()&&all[i+1].event.id==v.event.id)end=std::min(end,all[i+1].effective-std::chrono::days{1});
        auto begin=std::max(v.effective,v.event.start);
        if(v.event.repeat==Repeat::once)end=std::min(end,v.event.start);
        if(v.event.repeat==Repeat::until_done){
            if(i==0||all[i-1].event.id!=v.event.id||all[i-1].event.repeat!=Repeat::until_done)carryStart=begin;
            if(begin>end)continue;
            if(!asOf)if(auto completed=completedBetween(v.event.id,carryStart,end))end=*completed;
        }
        if(asOf&&v.event.repeat==Repeat::until_done){
            // A carry-forward episode occupies one date, not a recurring series.
            // Look beyond the requested range so historical queries cannot resurrect it.
            auto episodeEnd=make_date(9999,12,31);
            for(std::size_t j=i+1;j<all.size()&&all[j].event.id==v.event.id;++j)
                if(all[j].event.repeat!=Repeat::until_done){episodeEnd=all[j].effective-std::chrono::days{1};break;}
            auto target=completedBetween(v.event.id,carryStart,episodeEnd).value_or(std::max(carryStart,*asOf));
            if(target<begin||target>end)continue;
            begin=end=target;
        }
        if(begin<=end)out.push_back({v.event,begin,end});
    }
    return out;
}
std::optional<Event> Store::current(std::int64_t id,Date date)const{
    Statement q(db_,"SELECT event_id,name,start,repeat,weekdays,description,icon FROM event_versions WHERE event_id=? AND effective<=? ORDER BY effective DESC LIMIT 1");
    q.integer(1,id);q.text(2,date_string(date));if(q.next())return read(q);return {};
}
void Store::edit(const Event& e,Date effective){
    validate(e);if(e.id<=0)throw std::invalid_argument("Invalid event identity");
    exec(db_,"BEGIN IMMEDIATE");
    try{
        // Never silently remove a later planned version or completed occurrence.
        {Statement latest(db_,"SELECT MAX(effective) FROM event_versions WHERE event_id=?");latest.integer(1,e.id);
        if(!latest.next()||latest.string(0).empty())throw std::invalid_argument("Unknown event");
        if(parse_date(latest.string(0))>effective)throw std::invalid_argument("A later planned version exists");}
        {Statement marks(db_,"SELECT day FROM completion WHERE event_id=? AND day>=?");marks.integer(1,e.id);marks.text(2,date_string(effective));
        while(marks.next())if(!occurs(e,parse_date(marks.string(0))))throw std::invalid_argument("Edit conflicts with completed occurrence");}
        Statement del(db_,"DELETE FROM event_versions WHERE event_id=? AND effective>=?");del.integer(1,e.id);del.text(2,date_string(effective));del.next();
        Statement v(db_,"INSERT INTO event_versions(event_id,effective,name,start,repeat,weekdays,description,icon) VALUES(?,?,?,?,?,?,?,?)");
        v.integer(1,e.id);v.text(2,date_string(effective));v.text(3,e.name);v.text(4,date_string(e.start));v.integer(5,int(e.repeat));v.integer(6,e.weekdays);v.text(7,e.description);v.integer(8,int(e.icon));v.next();
        if(e.repeat==Repeat::until_done){
            Statement marks(db_,"SELECT day FROM completion WHERE event_id=? AND day>=? ORDER BY day");
            marks.integer(1,e.id);marks.text(2,date_string(effective));
            while(marks.next()){auto d=parse_date(marks.string(0));auto windows=schedule(d);
                if(std::none_of(windows.begin(),windows.end(),[&](const Window& w){return w.event.id==e.id&&w.first<=d&&d<=w.last;}))
                    throw std::invalid_argument("Edit conflicts with completed carry-forward event");
            }
        }
        exec(db_,"COMMIT");
    }catch(...){sqlite3_exec(db_,"ROLLBACK",nullptr,nullptr,nullptr);throw;}
}
std::vector<std::vector<Occurrence>> Store::range(Date first,Date last,bool descriptions,std::optional<Date> asOf)const{
    std::vector<std::vector<Occurrence>> out(rangeSize(first,last));
    ReadSnapshot snapshot(db_);
    std::map<Date,std::unordered_set<std::int64_t>> marks;
    Statement m(db_,"SELECT event_id,day FROM completion WHERE day>=? AND day<=?");m.text(1,date_string(first));m.text(2,date_string(last));
    while(m.next())marks[parse_date(m.string(1))].insert(m.number(0));
    for(auto& w:schedule(last,asOf)){
        if(!descriptions)std::string().swap(w.event.description);
        forEachOccurrence(w,first,[&](Date d){
            auto mark=marks.find(d);bool done=mark!=marks.end()&&mark->second.contains(w.event.id);
            out[static_cast<std::size_t>((d-first).count())].push_back({w.event,d,done});
        });
    }
    auto order=taskOrder();std::map<std::int64_t,std::size_t> ranks;
    for(std::size_t i=0;i<order.size();++i)ranks.emplace(order[i],i);
    auto rank=[&](std::int64_t id){auto it=ranks.find(id);return it==ranks.end()?order.size():it->second;};
    if(!order.empty())for(auto& rows:out)std::stable_sort(rows.begin(),rows.end(),[&](const auto& a,const auto& b){return rank(a.event.id)<rank(b.event.id);});
    return out;
}
std::vector<std::size_t> Store::occurrenceCounts(Date first,Date last,Date asOf)const{
    std::vector<std::size_t> counts(rangeSize(first,last));
    for(const auto& window:schedule(last,asOf))
        forEachOccurrence(window,first,[&](Date date){++counts[static_cast<std::size_t>((date-first).count())];});
    return counts;
}
std::vector<std::int64_t> Store::taskOrder()const{
    std::vector<std::int64_t> ids;auto value=preference("taskOrder").value_or("");
    std::size_t pos=0;while(pos<value.size()){auto end=value.find(',',pos);if(end==std::string::npos)end=value.size();try{auto id=std::stoll(value.substr(pos,end-pos));if(id>0)ids.push_back(id);}catch(...){}pos=end+1;}
    return ids;
}
void Store::taskOrder(const std::vector<std::int64_t>& ids){
    std::string value;for(auto id:ids){if(!value.empty())value+=',';value+=std::to_string(id);}preference("taskOrder",value);
}
std::vector<Occurrence> Store::day(Date date,bool descriptions,std::optional<Date> asOf)const{
    auto rows=range(date,date,descriptions,asOf);
    return std::move(rows.front());
}
void Store::mark(std::int64_t id,Date date,bool done){
    auto event=current(id,date);if(!event||!occurs(*event,date))throw std::invalid_argument("No occurrence");
    if(event->repeat==Repeat::until_done){
        auto windows=schedule(date);
        if(std::none_of(windows.begin(),windows.end(),[&](const Window& w){return w.event.id==id&&w.first<=date&&date<=w.last;}))
            throw std::invalid_argument("Event already completed");
        if(done){
            // A future mark in this same carry-forward episode must not be hidden.
            auto all=versions();auto end=make_date(9999,12,31);
            for(auto& v:all)if(v.event.id==id&&v.effective>date&&v.event.repeat!=Repeat::until_done){end=v.effective-std::chrono::days{1};break;}
            Statement next(db_,"SELECT 1 FROM completion WHERE event_id=? AND day>? AND day<=? LIMIT 1");
            next.integer(1,id);next.text(2,date_string(date));next.text(3,date_string(end));
            if(next.next())throw std::invalid_argument("A later completion already exists");
        }
    }
    Statement q(db_,done?"INSERT OR IGNORE INTO completion(event_id,day) VALUES(?,?)":"DELETE FROM completion WHERE event_id=? AND day=?");
    q.integer(1,id);q.text(2,date_string(date));q.next();
}
void Store::erase(std::int64_t id){Statement q(db_,"DELETE FROM events WHERE id=?");q.integer(1,id);q.next();}
std::optional<std::string> Store::preference(const std::string& key)const{
    Statement q(db_,"SELECT value FROM preferences WHERE key=?");q.text(1,key);if(q.next())return q.string(0);return {};
}
void Store::preference(const std::string& key,const std::string& value){
    Statement q(db_,"INSERT INTO preferences(key,value) VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value");
    q.text(1,key);q.text(2,value);q.next();
}
namespace {
struct ExternalDb{
    sqlite3* db{};
    ExternalDb(const std::filesystem::path& path,int flags){
        auto name=path.u8string();auto rc=sqlite3_open_v2(reinterpret_cast<const char*>(name.c_str()),&db,flags,nullptr);
        if(rc!=SQLITE_OK){if(db)sqlite3_close(db);db=nullptr;throw std::runtime_error("Cannot open backup");}
    }
    ~ExternalDb(){if(db)sqlite3_close(db);}
};
void copyDatabase(sqlite3* to,sqlite3* from){
    auto b=sqlite3_backup_init(to,"main",from,"main");if(!b)throw std::runtime_error("Cannot initialize backup");
    int rc=sqlite3_backup_step(b,-1);int end=sqlite3_backup_finish(b);
    if(rc!=SQLITE_DONE||end!=SQLITE_OK)throw std::runtime_error("Backup transfer failed");
}
void validateBackup(sqlite3* db){
    Statement version(db,"PRAGMA user_version");if(!version.next()||version.number(0)<3||version.number(0)>10)throw std::runtime_error("Not a native backup");
    Statement checkDb(db,"PRAGMA quick_check");if(!checkDb.next()||checkDb.string(0)!="ok")throw std::runtime_error("Corrupt backup");
    Statement tables(db,version.number(0)<7?"SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name IN ('events','event_versions','completion','preferences','wallpaper')":"SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name IN ('events','event_versions','completion','preferences')");
    if(!tables.next()||tables.number(0)!=(version.number(0)<7?5:4))throw std::runtime_error("Invalid backup schema");
    Statement rows(db,version.number(0)>=6?
        "SELECT event_id,name,start,repeat,weekdays,description,icon,effective FROM event_versions":
        version.number(0)==5?
        "SELECT event_id,name,start,repeat,weekdays,description,0,effective FROM event_versions":
        "SELECT event_id,name,start,repeat,weekdays,'',0,effective FROM event_versions");
    while(rows.next()){read(rows);parse_date(rows.string(7));}
    Statement integrity(db,"PRAGMA foreign_key_check");if(integrity.next())throw std::runtime_error("Broken backup references");
    Statement marks(db,"SELECT day FROM completion");while(marks.next())parse_date(marks.string(0));
    if(version.number(0)<7){Statement images(db,"SELECT length(content) FROM wallpaper");while(images.next())if(images.number(0)<1||images.number(0)>32*1024*1024)throw std::runtime_error("Invalid backup wallpaper");}
}
}
void Store::backup(const std::filesystem::path& destination)const{
    if(std::filesystem::exists(destination))throw std::runtime_error("Backup already exists");
    try{ExternalDb out(destination,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE);copyDatabase(out.db,db_);validateBackup(out.db);}
    catch(...){std::error_code ec;std::filesystem::remove(destination,ec);throw;}
}
void Store::restore(const std::filesystem::path& source){
    ExternalDb in(source,SQLITE_OPEN_READONLY);
    // Keep the source on the same read snapshot between validation and copying.
    exec(in.db,"BEGIN");validateBackup(in.db);
    int schema;{Statement version(in.db,"PRAGMA user_version");version.next();schema=int(version.number(0));}
    if(schema<10){
        ExternalDb converted(":memory:",SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE);
        copyDatabase(converted.db,in.db);
        if(schema==3)migrateCarry(converted.db);
        if(schema<5)migrateDescription(converted.db);
        if(schema<6)migrateIcon(converted.db);
        if(schema<7)migrateNoWallpaper(converted.db);
        if(schema<8)migrateRedesign(converted.db);
        migrateCalendarRules(converted.db);validateBackup(converted.db);copyDatabase(db_,converted.db);
    }else copyDatabase(db_,in.db);
    exec(in.db,"COMMIT");
}

}
