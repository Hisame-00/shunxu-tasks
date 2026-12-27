#include "model.hpp"
#include <cstdio>
#include <stdexcept>
namespace shunxu {
using namespace std::chrono;
Date make_date(int y,unsigned m,unsigned d) {
    auto value=year{y}/month{m}/day{d};
    if(y<1||y>9999||!value.ok()) throw std::invalid_argument("Invalid date");
    return sys_days{value};
}
std::string date_string(Date date) {
    auto v=year_month_day{date};
    char b[16]{};
    std::snprintf(b,sizeof(b),"%04d-%02u-%02u",int(v.year()),unsigned(v.month()),unsigned(v.day()));
    return b;
}
Date parse_date(const std::string& s) {
    if(s.size()!=10||s[4]!='-'||s[7]!='-')throw std::invalid_argument("Expected YYYY-MM-DD");
    for(std::size_t i=0;i<s.size();++i) if(i!=4&&i!=7&&(s[i]<'0'||s[i]>'9'))throw std::invalid_argument("Invalid date");
    return make_date(std::stoi(s.substr(0,4)),unsigned(std::stoi(s.substr(5,2))),unsigned(std::stoi(s.substr(8,2))));
}
Date parse_display_date(const std::string& s){
    auto separator=[](char c){return c=='.'||c=='/'||c=='\\';};
    if(s.size()!=10||!separator(s[2])||!separator(s[5]))throw std::invalid_argument("Expected DD.MM.YYYY");
    return parse_date(s.substr(6,4)+"-"+s.substr(3,2)+"-"+s.substr(0,2));
}
unsigned weekday_bit(Date date){return 1u<<(weekday{date}.iso_encoding()-1);}
bool occurs(const Event& e,Date date){
    if(date<e.start)return false;
    auto a=year_month_day{e.start},b=year_month_day{date};
    switch(e.repeat){
        case Repeat::once:return date==e.start;
        case Repeat::daily:case Repeat::until_done:return true;
        case Repeat::weekly:return (e.weekdays&weekday_bit(date))!=0;
        case Repeat::rule:{
            auto rule=CalendarRule::unpack(e.weekdays);
            if(rule.month && unsigned(b.month())!=rule.month)return false;
            if(weekday{date}.iso_encoding()!=rule.mondayBasedDay+1)return false;
            return rule.order==4 ? year_month_day{date+days{7}}.month()!=b.month()
                                 : (unsigned(b.day())-1)/7==rule.order;
        }
        case Repeat::monthly:return a.day()==b.day();
        case Repeat::yearly:return a.month()==b.month()&&a.day()==b.day();
    }
    return false;
}
void validate(const Event& e){
    if(e.name.empty()||e.name.find_first_not_of(" \t\r\n")==std::string::npos||e.name.find('\0')!=std::string::npos)throw std::invalid_argument("Invalid name");
    if(static_cast<int>(e.icon)<0||static_cast<int>(e.icon)>=eventIconCount)throw std::invalid_argument("Invalid event icon");
    if(e.description.find('\0')!=std::string::npos)throw std::invalid_argument("Invalid description");
    if(!year_month_day{e.start}.ok()||int(year_month_day{e.start}.year())<1||int(year_month_day{e.start}.year())>9999)throw std::invalid_argument("Invalid date");
    if(static_cast<int>(e.repeat)<0||static_cast<int>(e.repeat)>6)throw std::invalid_argument("Invalid recurrence");
    if(e.repeat==Repeat::rule ? (e.weekdays<1||e.weekdays>455) : e.repeat==Repeat::weekly?(e.weekdays==0||e.weekdays>127):e.weekdays!=0)throw std::invalid_argument("Invalid weekdays");
}
}
