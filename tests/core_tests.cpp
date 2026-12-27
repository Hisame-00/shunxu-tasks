#include "winsqlite_compat.hpp"
#include "store.hpp"
#include "markdown.hpp"
#ifdef _WIN32
#if __has_include(<winsqlite/winsqlite3.h>)
#include <winsqlite/winsqlite3.h>
#else
#include <winsqlite3.h>
#endif
#else
#include <sqlite3.h>
#endif
#include <iostream>
#include <stdexcept>
#include <filesystem>
#include <chrono>
#include <fstream>
#include <algorithm>
using namespace shunxu;
using namespace std::chrono;
static void require(bool value,const char* reason){if(!value)throw std::runtime_error(reason);}
static void legacyFixture(const std::filesystem::path& path,int schema=3){
    sqlite3* db=nullptr;auto utf8=path.u8string();
    auto rc=sqlite3_open_v2(reinterpret_cast<const char*>(utf8.c_str()),&db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,nullptr);
    if(rc==SQLITE_OK)rc=sqlite3_exec(db,R"sql(
PRAGMA foreign_keys=ON;
CREATE TABLE events(id INTEGER PRIMARY KEY,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL CHECK(repeat BETWEEN 0 AND 4),weekdays INTEGER NOT NULL CHECK(weekdays BETWEEN 0 AND 127));
CREATE TABLE completion(event_id INTEGER NOT NULL REFERENCES events(id) ON DELETE CASCADE,day TEXT NOT NULL,PRIMARY KEY(event_id,day));
CREATE INDEX completion_day ON completion(day,event_id);
CREATE TABLE preferences(key TEXT PRIMARY KEY,value TEXT NOT NULL);
CREATE TABLE event_versions(event_id INTEGER NOT NULL REFERENCES events(id) ON DELETE CASCADE,effective TEXT NOT NULL,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL,weekdays INTEGER NOT NULL,PRIMARY KEY(event_id,effective));
CREATE TABLE wallpaper(id INTEGER PRIMARY KEY CHECK(id=1),content BLOB NOT NULL);
INSERT INTO events VALUES(7,'Original','2026-12-06',1,0);
INSERT INTO event_versions VALUES(7,'2026-12-06','Original','2026-12-06',1,0);
INSERT INTO completion VALUES(7,'2026-12-06');
INSERT INTO preferences VALUES('language','ru'),('wallpaperX','40'),('wallpaperFolder','old');
INSERT INTO wallpaper VALUES(1,X'010203');
PRAGMA user_version=3;
)sql",nullptr,nullptr,nullptr);
    if(rc==SQLITE_OK&&schema>=4)rc=sqlite3_exec(db,R"sql(
PRAGMA foreign_keys=OFF;
BEGIN;
CREATE TABLE events_new(id INTEGER PRIMARY KEY,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL CHECK(repeat BETWEEN 0 AND 5),weekdays INTEGER NOT NULL CHECK(weekdays BETWEEN 0 AND 127));
INSERT INTO events_new SELECT * FROM events;
DROP TABLE events;
ALTER TABLE events_new RENAME TO events;
PRAGMA user_version=4;
COMMIT;
PRAGMA foreign_keys=ON;
)sql",nullptr,nullptr,nullptr);
    if(rc==SQLITE_OK&&schema>=5)rc=sqlite3_exec(db,R"sql(
ALTER TABLE events ADD COLUMN description TEXT NOT NULL DEFAULT '';
ALTER TABLE event_versions ADD COLUMN description TEXT NOT NULL DEFAULT '';
UPDATE events SET repeat=0,description='Old description';
UPDATE event_versions SET repeat=0,description='Old description';
PRAGMA user_version=5;
)sql",nullptr,nullptr,nullptr);
    if(rc==SQLITE_OK&&schema>=6)rc=sqlite3_exec(db,R"sql(
ALTER TABLE events ADD COLUMN icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 6);
ALTER TABLE event_versions ADD COLUMN icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 6);
UPDATE events SET icon=1;
UPDATE event_versions SET icon=1;
PRAGMA user_version=6;
)sql",nullptr,nullptr,nullptr);
    if(rc==SQLITE_OK&&schema>=8)rc=sqlite3_exec(db,R"sql(
PRAGMA foreign_keys=OFF;
BEGIN;
DROP TABLE wallpaper;
DELETE FROM preferences WHERE key LIKE 'wallpaper%';
CREATE TABLE events_new(id INTEGER PRIMARY KEY,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL CHECK(repeat BETWEEN 0 AND 5),weekdays INTEGER NOT NULL CHECK(weekdays BETWEEN 0 AND 127),description TEXT NOT NULL DEFAULT '',icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 11));
INSERT INTO events_new SELECT * FROM events;
CREATE TABLE versions_new(event_id INTEGER NOT NULL REFERENCES events(id) ON DELETE CASCADE,effective TEXT NOT NULL,name TEXT NOT NULL,start TEXT NOT NULL,repeat INTEGER NOT NULL,weekdays INTEGER NOT NULL,description TEXT NOT NULL DEFAULT '',icon INTEGER NOT NULL DEFAULT 0 CHECK(icon BETWEEN 0 AND 11),PRIMARY KEY(event_id,effective));
INSERT INTO versions_new SELECT * FROM event_versions;
DROP TABLE event_versions;
DROP TABLE events;
ALTER TABLE events_new RENAME TO events;
ALTER TABLE versions_new RENAME TO event_versions;
UPDATE events SET repeat=1,icon=11;
UPDATE event_versions SET repeat=1;
INSERT INTO event_versions VALUES(7,'2026-12-07','Original','2026-12-06',1,0,'Old description',11);
INSERT INTO preferences VALUES('calendar.mode','0'),('theme','SLATE');
PRAGMA user_version=8;
COMMIT;
PRAGMA foreign_keys=ON;
)sql",nullptr,nullptr,nullptr);
    if(db)sqlite3_close(db);
    require(rc==SQLITE_OK,"create legacy fixture");
}
int main(){
    if(parse_display_date("29.02.2028")!=make_date(2028,2,29))return 1;
    if(parse_display_date("29/02/2028")!=make_date(2028,2,29)||parse_display_date("29\\02.2028")!=make_date(2028,2,29))return 1;
    bool invalidDate=false;try{parse_display_date("31.02.2027");}catch(const std::invalid_argument&){invalidDate=true;}
    if(!invalidDate)return 1;

    try{
        auto parsed=markdown::parse(L"# Heading\n**Bold** and *italic* and ~~strike~~ and \u0060code\u0060\n| **Name** | Note |\n|---|---|\n| Alex | a\\|b |\n- Item");
        require(parsed.size()==4&&parsed[0].kind==markdown::Kind::heading&&parsed[2].kind==markdown::Kind::table,"Markdown block parsing");
        auto inlineResult=markdown::inlineText(parsed[1].text);
        require(inlineResult.text==L"Bold and italic and strike and code"&&inlineResult.spans.size()==4,"Markdown inline styles");
        require(markdown::inlineText(parsed[2].cells[1][1]).text==L"a|b","Escaped table pipe");
        require(markdown::inlineText(L"unfinished **text").text==L"unfinished **text","Unclosed marker stays text");
        auto d=make_date(2026,12,6);
        require(parse_date(date_string(d))==d,"date round trip");
        bool bad=false;try{parse_date("2026-02-29");}catch(const std::invalid_argument&){bad=true;}require(bad,"invalid date");
        require(Event{}.repeat==Repeat::until_done&&Event{}.icon==EventIcon::none,"default event recurrence and icon");
        Event holiday{0,"Holiday",make_date(2026,1,1),Repeat::rule,CalendarRule{8,4,6}.pack()};
        require(occurs(holiday,make_date(2027,8,29))&&!occurs(holiday,make_date(2027,8,22))&&occurs(holiday,make_date(2026,8,30)),"last Sunday August");
        holiday.weekdays=CalendarRule{10,2,6}.pack();
        require(occurs(holiday,make_date(2027,10,17))&&!occurs(holiday,make_date(2027,11,21)),"third Sunday October");
        holiday.weekdays=CalendarRule{11,4,6}.pack();
        require(occurs(holiday,make_date(2027,11,28)),"last Sunday November");
        holiday.weekdays=CalendarRule{0,4,3}.pack();
        require(occurs(holiday,make_date(2028,2,24))&&occurs(holiday,make_date(2028,3,30)),"monthly final Thursday");
        Event e{0,"Reading",d,Repeat::daily,0};
        require(!occurs(e,d-days{1})&&occurs(e,d+days{1}),"daily boundary");
        e.repeat=Repeat::weekly;e.weekdays=weekday_bit(d);
        require(occurs(e,d+days{7})&&!occurs(e,d+days{1}),"weekly mask");
        e={0,"Monthly",make_date(2026,1,31),Repeat::monthly,0};
        require(!occurs(e,make_date(2026,2,28))&&occurs(e,make_date(2026,3,31)),"skip absent monthly day");
        e={0,"Leap",make_date(2024,2,29),Repeat::yearly,0};
        require(!occurs(e,make_date(2025,2,28))&&occurs(e,make_date(2028,2,29)),"annual leap date");
        auto path=std::filesystem::temp_directory_path()/("shunxu-cpp-test-"+std::to_string(steady_clock::now().time_since_epoch().count())+".db");
        std::int64_t id{};
        {
            Store db(path);id=db.add({0,"Чтение",d,Repeat::daily,0});
            require(db.day(d).size()==1,"create");db.mark(id,d,true);
            require(db.day(d).front().done&&!db.day(d+days{1}).front().done,"independent completion");
            db.preference("language","ru");
            auto changed=*db.current(id,d);changed.name="Reading revised";
            db.edit(changed,d+days{2});
            require(db.day(d).front().event.name=="Чтение","history preserved");
            require(db.day(d+days{2}).front().event.name=="Reading revised","future version");
            db.mark(id,d+days{2},true);
            bool rejected=false;auto invalid=changed;invalid.repeat=Repeat::once;
            try{db.edit(invalid,d+days{2});}catch(const std::invalid_argument&){rejected=true;}
            require(rejected&&db.day(d+days{2}).front().done,"edit preserves future completion");
            rejected=false;try{db.edit(changed,d+days{1});}catch(const std::invalid_argument&){rejected=true;}
            require(rejected&&db.day(d+days{1}).front().event.name=="Чтение","later version protected");
            db.mark(id,d+days{2},false);
            auto range=db.range(d,d+days{3});require(range.size()==4&&range[0].front().done&&!range[2].front().done,"range marks");
        }
        {
            Store db(path);require(db.day(d).front().done,"persist");
            require(db.preference("language")=="ru","preference");
            db.mark(id,d,false);require(!db.day(d).front().done,"undo");
            db.mark(id,d,true);db.erase(id);require(db.day(d).empty(),"delete");
            auto other=db.add({0,"Other",d,Repeat::once,0});require(!db.day(d).front().done,"cascade prevents stale mark");
            bad=false;try{db.mark(other,d+days{1},true);}catch(const std::invalid_argument&){bad=true;}require(bad,"reject nonexistent occurrence");
        }
        auto snapshot=path; snapshot+= ".backup";
        {
            Store db(path);auto d2=d+days{3};auto id2=db.add({0,"Backup test",d2,Repeat::once,0});
            db.mark(id2,d2,true);db.backup(snapshot);
            db.erase(id2);db.preference("language","en");
            db.restore(snapshot);require(db.day(d2).front().done,"backup restores mark");
            require(db.preference("language")=="ru","backup restores preferences");
            bool duplicate=false;try{db.backup(snapshot);}catch(const std::exception&){duplicate=true;}require(duplicate,"backup refuses overwriting an existing file");
            bool rejected=false;try{db.restore(path.parent_path()/"missing-shunxu.sqlite3");}catch(const std::exception&){rejected=true;}require(rejected&&db.day(d2).size()==1,"invalid restore preserves data");
        }
        auto corrupt=path;corrupt+=".corrupt";
        {std::ofstream out(corrupt,std::ios::binary);out<<"Not a SQLite database";}
        {Store db(path);bool rejected=false;try{db.restore(corrupt);}catch(const std::exception&){rejected=true;}
        require(rejected&&db.day(d+days{3}).size()==1&&db.day(d+days{3}).front().done,"corrupt restore preserves state");}
        // Carry-forward: one series, no daily copies, inclusive completion day.
        {
            Store db(path);auto carry=db.add({0,"Laboratory",d,Repeat::until_done,0});
            auto projected=db.range(d,d+days{4},true,d+days{2});
            auto extra=db.add({0,"Ordering test",d+days{2},Repeat::once,0});db.taskOrder({extra,carry});
            auto ordered=db.day(d+days{2},true,d+days{2});require(ordered.size()>=2&&ordered[0].event.id==extra&&ordered[1].event.id==carry,"manual ordering");db.erase(extra);db.taskOrder({});
            for(int i=0;i<5;++i)require(std::count_if(projected[i].begin(),projected[i].end(),[&](const auto& r){return r.event.id==carry;})==(i==2?1:0),"carry occupies only current date");
            auto has=[&](Date day){auto rows=db.day(day);return std::find_if(rows.begin(),rows.end(),[&](auto& r){return r.event.id==carry;})!=rows.end();};
            require(!has(d-days{1})&&has(d)&&has(d+days{9}),"carry-forward across missed days");
            auto changed=*db.current(carry,d);changed.name="Lab revised";db.edit(changed,d+days{2});
            db.mark(carry,d+days{3},true);
            const auto calendar=db.range(d,d+days{8},false,d+days{6});
            const auto counts=db.occurrenceCounts(d,d+days{8},d+days{6});
            require(counts.size()==calendar.size(),"calendar count range");
            for(std::size_t i=0;i<counts.size();++i)
                require(counts[i]==calendar[i].size(),"calendar count matches occurrence rows");
            require(has(d+days{2})&&has(d+days{3})&&!has(d+days{4})&&!has(d+days{30}),"stop after completion day");
            bool rejected=false;try{db.mark(carry,d+days{4},true);}catch(const std::invalid_argument&){rejected=true;}require(rejected,"no completion after cutoff");
            rejected=false;try{db.mark(carry,d+days{2},true);}catch(const std::invalid_argument&){rejected=true;}require(rejected,"no hidden future mark");
            auto windows=db.schedule(d+days{30});require(std::none_of(windows.begin(),windows.end(),[&](auto& v){return v.event.id==carry&&v.last>d+days{3};}),"search cutoff");
            db.mark(carry,d+days{3},false);require(has(d+days{30}),"undo resumes carry");
            db.mark(carry,d+days{3},true);db.edit(changed,d+days{5});require(!has(d+days{5}),"rename does not reopen completed carry");
            auto copy=path;copy+=".carry";db.backup(copy);db.erase(carry);db.restore(copy);require(has(d+days{3})&&!has(d+days{4}),"backup preserves carry cutoff");std::filesystem::remove(copy);
        }
        // Open a pre-upgrade database and restore an untouched pre-upgrade backup.
        auto old=path;old+=".v3";auto oldBackup=path;oldBackup+=".v3backup";
        legacyFixture(old);legacyFixture(oldBackup);
        {
            Store db(old);
            require(db.day(d).size()==1&&db.day(d).front().event.id==7&&db.day(d).front().done,"upgrade preserves identity and mark");
            require(db.preference("language")=="ru"&&!db.preference("wallpaperX"),"upgrade preserves settings and removes wallpaper preference");
            auto carryId=db.add({0,"New carry",d,Repeat::until_done,0});db.mark(carryId,d,true);
            require(db.day(d+days{1}).size()==1,"upgraded database accepts carry");
            db.restore(oldBackup);require(db.day(d).size()==1&&db.day(d).front().done,"restore older native backup");
            auto next=db.add({0,"After restore",d,Repeat::until_done,0});db.mark(next,d,true);
            require(db.day(d+days{1}).size()==1,"restored database accepts carry");
        }
        {Store db(old);require(db.day(d).size()==2,"reopen upgraded database");}
        // Schema 4 migration and descriptions: preserve UTF-8, Markdown,
        // long titles, version history, completion and backup semantics.
        auto old4=path;old4+=".v4";auto old4Backup=path;old4Backup+=".v4backup";
        auto descBackup=path;descBackup+=".descbackup";
        legacyFixture(old4,4);legacyFixture(old4Backup,4);
        const std::string longTitle=std::string(5000,'a')+" Конец";
        const std::string markdown="**Жирный**\n| Name | Note |\n|---|---|\n| Alex | Test |\n"+std::string(9000,'b');
        {
            Store db(old4);
            require(db.day(d).front().event.description.empty(),"legacy description is empty");
            require(db.day(d).front().event.id==7&&db.day(d).front().done,"v4 identity and completion");
            require(db.preference("language")=="ru"&&!db.preference("wallpaperX"),"v4 preferences and wallpaper removal");
            auto changed=*db.current(7,d);changed.name=longTitle;changed.description=markdown;
            db.edit(changed,d+days{1});
            require(db.current(7,d)->name=="Original"&&db.current(7,d)->description.empty(),"old version remains unchanged");
            require(db.current(7,d+days{1})->name==longTitle&&db.current(7,d+days{1})->description==markdown,"long text and Markdown round trip");
            require(db.versions().back().event.description==markdown&&db.events().front().description==markdown,"version and latest descriptions");
            require(db.day(d+days{1}).front().event.description==markdown,"occurrence description");
            require(db.day(d+days{1},false).front().event.description.empty(),"compact overview does not copy description");
            auto extra=db.add({0,"New",d+days{2},Repeat::once,0,markdown});
            require(db.current(extra,d+days{2})->description==markdown,"new event description");
            db.mark(extra,d+days{2},true);
            db.backup(descBackup);
            db.restore(old4Backup);
            require(db.day(d).size()==1&&db.day(d).front().done&&db.current(7,d)->description.empty(),"restore v4 backup");
            db.restore(descBackup);
            require(db.current(7,d+days{1})->description==markdown&&db.current(extra,d+days{2})->description==markdown,"restore description backup");
            auto rows=db.day(d+days{2});
            require(std::any_of(rows.begin(),rows.end(),[&](const auto& r){return r.event.id==extra&&r.done;}),"restore description backup completion");
            auto invalid=changed;invalid.description=std::string("x\0y",3);
            bool rejected=false;try{db.edit(invalid,d+days{1});}catch(const std::invalid_argument&){rejected=true;}
            require(rejected&&db.current(7,d+days{1})->description==markdown,"invalid description preserves data");
        }
        {Store db(old4);require(db.current(7,d+days{1})->description==markdown,"description persists after reopen");}
        // A schema 5 backup migrates without changing one-time events.
        auto old5=path;old5+=".v5";auto old5Backup=path;old5Backup+=".oldv5backup";
        auto iconBackup=path;iconBackup+=".v6backup";
        legacyFixture(old5,5);legacyFixture(old5Backup,5);
        std::int64_t iconId{};
        {
            Store db(old5);
            auto original=*db.current(7,d);
            require(original.repeat==Repeat::once&&original.icon==EventIcon::none&&original.description=="Old description","v5 migration preserves once and description");
            require(db.day(d).front().done&&db.day(d+days{1}).empty(),"legacy once behavior preserved");
            db.restore(old5Backup);
            require(db.current(7,d)->icon==EventIcon::none&&db.day(d).front().done,"v5 backup migration");
            iconId=db.add({0,"Birthday",d,Repeat::yearly,0,"Cake",EventIcon::cake});
            auto changed=*db.current(iconId,d);changed.icon=EventIcon::books;
            db.edit(changed,d+days{1});
            require(db.current(iconId,d)->icon==EventIcon::cake&&db.current(iconId,d+days{1})->icon==EventIcon::books,"versioned icon");
            require(db.day(d,false).back().event.icon==EventIcon::cake,"compact row retains icon");
            require(db.events().back().icon==EventIcon::books&&db.versions().back().event.icon==EventIcon::books,"event and version queries retain icon");
            db.backup(iconBackup);
            changed.icon=EventIcon::none;db.edit(changed,d+days{2});
            require(db.current(iconId,d+days{2})->icon==EventIcon::none,"clear icon");
            changed.icon=static_cast<EventIcon>(99);bool rejected=false;
            try{db.edit(changed,d+days{2});}catch(const std::invalid_argument&){rejected=true;}
            require(rejected&&db.current(iconId,d+days{2})->icon==EventIcon::none,"invalid icon rejected");
            for(int icon=7;icon<eventIconCount;++icon){auto id=db.add({0,"New icon",d,Repeat::once,0,"",static_cast<EventIcon>(icon)});require(int(db.current(id,d)->icon)==icon,"new icon round trip");db.erase(id);}
            db.restore(iconBackup);require(db.current(iconId,d+days{2})->icon==EventIcon::books,"icon backup round trip");
        }
        {Store db(old5);require(db.current(iconId,d+days{2})->icon==EventIcon::books,"icon persists after reopening");}
        auto old6=path;old6+=".v6";auto old6Backup=path;old6Backup+=".oldv6backup";
        legacyFixture(old6,6);legacyFixture(old6Backup,6);
        {Store db(old6);
            require(db.current(7,d)->icon==EventIcon::cake&&db.day(d).front().done,"v6 migration preserves icon and completion");
            require(!db.preference("wallpaperX")&&!db.preference("wallpaperFolder"),"v6 removes wallpaper preferences");
            db.restore(old6Backup);
            require(db.current(7,d)->icon==EventIcon::cake&&!db.preference("wallpaperX"),"v6 restore migrates");
        }
        {sqlite3* raw=nullptr;auto name=old6.u8string();require(sqlite3_open_v2(reinterpret_cast<const char*>(name.c_str()),&raw,SQLITE_OPEN_READONLY,nullptr)==SQLITE_OK,"open migrated schema");
            sqlite3_stmt* q=nullptr;int rc=sqlite3_prepare_v2(raw,"SELECT (SELECT user_version FROM pragma_user_version), (SELECT COUNT(*) FROM sqlite_master WHERE name='wallpaper')",-1,&q,nullptr);
            bool valid=rc==SQLITE_OK&&sqlite3_step(q)==SQLITE_ROW&&sqlite3_column_int(q,0)==10&&sqlite3_column_int(q,1)==0;
            sqlite3_finalize(q);sqlite3_close(raw);require(valid,"schema 10 has no wallpaper table");}
        auto old8=path;old8+=".v8";auto old8Backup=path;old8Backup+=".oldv8backup";auto newBackup=path;newBackup+=".v9backup";
        legacyFixture(old8,8);legacyFixture(old8Backup,8);
        std::vector<std::int64_t> added;
        auto checkLegacy8=[&](Store& db){
            require(db.current(7,d)->icon==EventIcon::cake&&db.current(7,d+days{1})->icon==EventIcon::programming,"v8 historical icons preserved");
            require(db.day(d).front().done&&db.current(7,d)->description=="Old description","v8 completion and description preserved");
            require(db.preference("calendar.mode")=="0"&&db.preference("theme")=="SLATE"&&db.preference("language")=="ru","v8 preferences unchanged");
        };
        {
            Store db(old8);checkLegacy8(db);
            db.restore(old8Backup);checkLegacy8(db);
            for(int i=12;i<eventIconCount;++i)
                added.push_back(db.add({0,"New icon",d,Repeat::daily,0,"",static_cast<EventIcon>(i)}));
            auto changed=*db.current(added.front(),d);changed.icon=EventIcon::flag;
            db.edit(changed,d+days{1});
            auto holidayId=db.add(holiday);
            db.backup(newBackup);
            db.restore(old8Backup);checkLegacy8(db);
            db.restore(newBackup);checkLegacy8(db);
            require(db.current(holidayId,holiday.start)->weekdays==holiday.weekdays,"calendar rule restored");
            bool rejected=false;changed.icon=static_cast<EventIcon>(eventIconCount);
            try{db.edit(changed,d+days{2});}catch(const std::invalid_argument&){rejected=true;}
            require(rejected,"first invalid icon rejected");
        }
        {
            Store db(old8);checkLegacy8(db);
            for(std::size_t i=0;i<added.size();++i)
                require(static_cast<int>(db.current(added[i],d)->icon)==12+static_cast<int>(i),"new icons persist after backup and reopen");
            require(db.current(added.front(),d+days{1})->icon==EventIcon::flag,"new versioned icon persists");
        }
        std::filesystem::remove(old8);std::filesystem::remove(old8Backup);std::filesystem::remove(newBackup);
        std::filesystem::remove(old6);std::filesystem::remove(old6Backup);
        std::filesystem::remove(old5);std::filesystem::remove(old5Backup);std::filesystem::remove(iconBackup);
        std::filesystem::remove(old4);std::filesystem::remove(old4Backup);std::filesystem::remove(descBackup);
        std::filesystem::remove(old);std::filesystem::remove(oldBackup);
        std::filesystem::remove(corrupt);
        std::filesystem::remove(snapshot);
        std::filesystem::remove(path);std::cout<<"Native core checks passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
