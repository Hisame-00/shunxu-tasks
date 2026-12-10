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
INSERT INTO preferences VALUES('language','ru');
INSERT INTO wallpaper VALUES(1,X'010203');
PRAGMA user_version=3;
)sql",nullptr,nullptr,nullptr);
    if(rc==SQLITE_OK&&schema==4)rc=sqlite3_exec(db,R"sql(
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
    if(db)sqlite3_close(db);
    require(rc==SQLITE_OK,"create legacy fixture");
}
int main(){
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
            db.mark(id2,d2,true);db.wallpaper({1,2,3,4});db.backup(snapshot);
            db.erase(id2);db.wallpaper({});db.preference("language","en");
            db.restore(snapshot);require(db.day(d2).front().done,"backup restores mark");require(db.wallpaper()==std::vector<unsigned char>({1,2,3,4}),"backup restores wallpaper");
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
            require(db.preference("language")=="ru"&&db.wallpaper()==std::vector<unsigned char>({1,2,3}),"upgrade preserves settings and wallpaper");
            auto carryId=db.add({0,"New carry",d,Repeat::until_done,0});db.mark(carryId,d,true);
            require(db.day(d+days{1}).size()==1,"upgraded database accepts carry");
            db.restore(oldBackup);require(db.day(d).size()==1&&db.day(d).front().done,"restore older native backup");
            auto next=db.add({0,"After restore",d,Repeat::until_done,0});db.mark(next,d,true);
            require(db.day(d+days{1}).size()==1,"restored database accepts carry");
        }
        {Store db(old);require(db.day(d).size()==2,"reopen upgraded database");}
        // Stable 1.0.0 (schema 4) and new descriptions: preserve UTF-8, Markdown,
        // long titles, version history, completion and backup semantics.
        auto old4=path;old4+=".v4";auto old4Backup=path;old4Backup+=".v4backup";
        auto descBackup=path;descBackup+=".v5backup";
        legacyFixture(old4,4);legacyFixture(old4Backup,4);
        const std::string longTitle=std::string(5000,'a')+" Конец";
        const std::string markdown="**Жирный**\n| Name | Note |\n|---|---|\n| Alex | Test |\n"+std::string(9000,'b');
        {
            Store db(old4);
            require(db.day(d).front().event.description.empty(),"legacy description is empty");
            require(db.day(d).front().event.id==7&&db.day(d).front().done,"v4 identity and completion");
            require(db.preference("language")=="ru"&&db.wallpaper()==std::vector<unsigned char>({1,2,3}),"v4 preferences and wallpaper");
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
            require(db.current(7,d+days{1})->description==markdown&&db.current(extra,d+days{2})->description==markdown,"restore v5 descriptions");
            auto rows=db.day(d+days{2});
            require(std::any_of(rows.begin(),rows.end(),[&](const auto& r){return r.event.id==extra&&r.done;}),"restore v5 completion");
            auto invalid=changed;invalid.description=std::string("x\0y",3);
            bool rejected=false;try{db.edit(invalid,d+days{1});}catch(const std::invalid_argument&){rejected=true;}
            require(rejected&&db.current(7,d+days{1})->description==markdown,"invalid description preserves data");
        }
        {Store db(old4);require(db.current(7,d+days{1})->description==markdown,"description persists after reopen");}
        std::filesystem::remove(old4);std::filesystem::remove(old4Backup);std::filesystem::remove(descBackup);
        std::filesystem::remove(old);std::filesystem::remove(oldBackup);
        std::filesystem::remove(corrupt);
        std::filesystem::remove(snapshot);
        std::filesystem::remove(path);std::cout<<"Native core checks passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
