// Apache-2.0. Small, offline Markdown subset used by the native renderer.
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <algorithm>
#include <cwctype>
namespace shunxu::markdown {
enum Style : unsigned { bold=1, italic=2, strike=4, code=8 };
struct Span { std::size_t start{},length{}; unsigned flags{}; };
struct Inline { std::wstring text;std::vector<Span> spans; };
inline void append(Inline& out,std::wstring_view value,unsigned flags){
    if(value.empty())return;
    if(flags){
        if(!out.spans.empty()&&out.spans.back().flags==flags&&out.spans.back().start+out.spans.back().length==out.text.size())out.spans.back().length+=value.size();
        else out.spans.push_back({out.text.size(),value.size(),flags});
    }
    out.text.append(value);
}
inline void parseInline(Inline& out,std::wstring_view s,unsigned flags=0,unsigned depth=0){
    if(depth>16){append(out,s,flags);return;}
    for(std::size_t i=0;i<s.size();){
        if(s[i]==L'\\'&&i+1<s.size()&&std::wstring_view(L"\\*~\x60|_").find(s[i+1])!=std::wstring_view::npos){append(out,s.substr(i+1,1),flags);i+=2;continue;}
        std::wstring_view marker;unsigned style=0;
        if(s.substr(i,3)==L"***"){marker=L"***";style=bold|italic;}
        else if(s.substr(i,2)==L"**"){marker=L"**";style=bold;}
        else if(s.substr(i,2)==L"~~"){marker=L"~~";style=strike;}
        else if(s[i]==L'*'||s[i]==L'_'){marker=s.substr(i,1);style=italic;}
        else if(s[i]==L'\x60'){marker=s.substr(i,1);style=code;}
        if(!marker.empty()){
            auto end=s.find(marker,i+marker.size());
            while(end!=std::wstring_view::npos&&end>0&&s[end-1]==L'\\')end=s.find(marker,end+marker.size());
            if(end!=std::wstring_view::npos&&end>i+marker.size()){
                auto value=s.substr(i+marker.size(),end-i-marker.size());
                if(style==code)append(out,value,flags|style);else parseInline(out,value,flags|style,depth+1);
                i=end+marker.size();continue;
            }
        }
        append(out,s.substr(i,1),flags);++i;
    }
}
inline Inline inlineText(std::wstring_view text){Inline out;parseInline(out,text);return out;}
enum class Kind { paragraph,heading,bullet,number,table,blank };
struct Block { Kind kind{Kind::paragraph};std::wstring text;std::vector<std::vector<std::wstring>> cells; };
inline std::wstring trim(std::wstring_view s){
    auto first=s.find_first_not_of(L" \t\r"),last=s.find_last_not_of(L" \t\r");
    return first==std::wstring_view::npos?std::wstring{}:std::wstring(s.substr(first,last-first+1));
}
inline std::vector<std::wstring> cells(std::wstring_view s){
    auto v=trim(s);std::vector<std::wstring> out;std::wstring item;bool inCode=false;
    for(std::size_t i=0;i<v.size();++i){
        auto c=v[i];if(c==L'\\'&&i+1<v.size()){item+=c;item+=v[++i];continue;}
        if(c==L'\x60')inCode=!inCode;
        if(c==L'|'&&!inCode){out.push_back(trim(item));item.clear();}else item+=c;
    }
    out.push_back(trim(item));if(!v.empty()&&v.front()==L'|')out.erase(out.begin());
    if(!v.empty()&&v.back()==L'|'&&!out.empty()&&out.back().empty())out.pop_back();
    return out;
}
inline bool separator(std::wstring s){
    if(!s.empty()&&s.front()==L':')s.erase(s.begin());
    if(!s.empty()&&s.back()==L':')s.pop_back();
    return s.size()>=3&&std::all_of(s.begin(),s.end(),[](wchar_t c){return c==L'-';});
}
inline std::vector<Block> parse(std::wstring_view source){
    std::vector<std::wstring_view> lines;
    for(std::size_t p=0;;){auto end=source.find(L'\n',p);auto line=source.substr(p,end==std::wstring_view::npos?end:end-p);if(!line.empty()&&line.back()==L'\r')line.remove_suffix(1);lines.push_back(line);if(end==std::wstring_view::npos)break;p=end+1;}
    std::vector<Block> out;
    for(std::size_t i=0;i<lines.size();++i){
        auto s=lines[i];
        if(s.find(L'|')!=std::wstring_view::npos&&i+1<lines.size()){
            auto header=cells(s),sep=cells(lines[i+1]);
            if(!header.empty()&&header.size()==sep.size()&&std::all_of(sep.begin(),sep.end(),separator)){
                Block b{Kind::table,{}, {std::move(header)}};++i;
                while(i+1<lines.size()&&lines[i+1].find(L'|')!=std::wstring_view::npos&&!trim(lines[i+1]).empty()){
                    auto row=cells(lines[++i]);row.resize(b.cells.front().size());b.cells.push_back(std::move(row));
                }
                out.push_back(std::move(b));continue;
            }
        }
        if(trim(s).empty()){out.push_back({Kind::blank,{},{}});continue;}
        std::size_t n=0;while(n<s.size()&&s[n]==L'#')++n;
        if(n>=1&&n<=6&&n<s.size()&&s[n]==L' '){out.push_back({Kind::heading,std::wstring(s.substr(n+1)),{}});continue;}
        if(s.starts_with(L"- ")||s.starts_with(L"* ")){out.push_back({Kind::bullet,L"• "+std::wstring(s.substr(2)),{}});continue;}
        n=0;while(n<s.size()&&s[n]>=L'0'&&s[n]<=L'9')++n;
        if(n&&s.substr(n,2)==L". "){out.push_back({Kind::number,std::wstring(s),{}});continue;}
        out.push_back({Kind::paragraph,std::wstring(s),{}});
    }return out;
}
}
