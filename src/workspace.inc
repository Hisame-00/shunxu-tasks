// Included inside the Windows presentation namespace; Direct2D immediate-mode workspace.
float left(const View& v){return v.popup?22.f:80.f;}
auto fg(){return color(0xeeeeee,0x252525);}
auto muted(){return color(0xa7a7a7,0x666666);}
D2D1_COLOR_F glass(){return light?D2D1::ColorF(250.f/255,250.f/255,250.f/255,.40f):D2D1::ColorF(22.f/255,22.f/255,22.f/255,.38f);}
D2D1_COLOR_F glassEdge(){return light?D2D1::ColorF(60.f/255,60.f/255,60.f/255,.22f):D2D1::ColorF(235.f/255,235.f/255,235.f/255,.22f);}
D2D1_COLOR_F glassSelection(){return light?D2D1::ColorF(220.f/255,220.f/255,220.f/255,.58f):D2D1::ColorF(55.f/255,55.f/255,55.f/255,.54f);}
void taskGlass(Paint& p,D2D1_RECT_F r,bool =false){
    p.fill(r,glass(),6);p.border(r,glassEdge(),6);
}
void todayTaskGlass(Paint& p,D2D1_RECT_F r,bool detailed){
    taskGlass(p,r,detailed);
}
D2D1_COLOR_F secondary(const View& v){if(v.wallpaperBitmap){auto ink=fg();ink.a=.92f;return ink;}return muted();}
auto surface(){return color(0x292929,0xeeeeee);}
auto selectedColor(){return color(0x383838,0xdddddd);}
auto accent(){return color(0xbbbbbb,0x666666);}
auto lineColor(){return color(0x414141,0xd0d0d0);}
void hit(View& v,D2D1_RECT_F r,std::function<void()> action){v.actions.push_back({r,std::move(action)});}
void button(View& v,Paint& p,D2D1_RECT_F r,const std::wstring& label,std::function<void()> action,bool solid=false,bool active=false,float font=15){
    bool hover=inside(v.hoverX,v.hoverY,r);
    if(active||hover||solid)p.fill(r,active?selectedColor():hover?surface():color(0x1f1f1f,0xf4f4f4),5);
    if(solid&&!active)p.border(r,lineColor(),5);
    if(label==L"+"){
        float x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
        p.line(x-4.5f,y,x+4.5f,y,fg(),1.4f);p.line(x,y-4.5f,x,y+4.5f,fg(),1.4f);
    }else {float available=std::max(1.f,r.right-r.left-12);float width=p.textWidth(label,font);if(width>available)font=std::max(10.f,font*available/width);p.text(label,r,font,fg(),false,true);}
    hit(v,r,std::move(action));
}
void chevron(Paint& p,float x,float y,bool open,D2D1_COLOR_F c){float d=open?-1.f:1.f;p.line(x-4,y-2*d,x,y+2*d,c,1.3f);p.line(x,y+2*d,x+4,y-2*d,c,1.3f);}
void heading(View& v,Paint& p,const wchar_t* label){p.text(label,D2D1::RectF(left(v),12,logical(v).width-60,54),25,fg(),true);}
const wchar_t* dayShort(int day){static const wchar_t* en[]={L"Mon",L"Tue",L"Wed",L"Thu",L"Fri",L"Sat",L"Sun"};static const wchar_t* r[]={L"Пн",L"Вт",L"Ср",L"Чт",L"Пт",L"Сб",L"Вс"};return (ru?r:en)[day%7];}
std::wstring monthLabel(Date date,bool year=true){
    auto d=std::chrono::year_month_day{date};SYSTEMTIME s{};s.wYear=WORD(int(d.year()));s.wMonth=WORD(unsigned(d.month()));s.wDay=1;
    wchar_t result[80]{};GetDateFormatEx(ru?L"ru-RU":L"en-US",0,&s,year?L"MMMM yyyy":L"MMMM",result,80,nullptr);return result;
}
void layoutSearch(View& v){
    if(!v.searchBox||!v.window)return;auto z=logical(v);auto sc=scale(v);
    SetWindowPos(v.searchBox,nullptr,int((left(v)+9)*sc),int(99*sc),int(std::max(80.f,z.width-left(v)-39)*sc),int(22*sc),SWP_NOZORDER|SWP_NOACTIVATE);
}
bool contains(const std::wstring& value,const std::wstring& query){
    if(query.empty()||query.size()>value.size())return false;
    for(std::size_t i=0;i+query.size()<=value.size();++i)
        if(CompareStringOrdinal(value.data()+i,int(query.size()),query.data(),int(query.size()),TRUE)==CSTR_EQUAL)return true;
    return false;
}
void search(View& v){
    if(!v.searchBox)return;
    int n=GetWindowTextLengthW(v.searchBox);v.query.resize(std::size_t(n)+1);GetWindowTextW(v.searchBox,v.query.data(),n+1);v.query.resize(std::size_t(n));
    stopScroll(v);v.hits.clear();v.searchWrap={};v.offset=0;
    if(v.query.find_first_not_of(L" \t\r\n")!=std::wstring::npos){
        Store db(database);auto end=today()+std::chrono::days{365};
        for(auto& window:db.schedule(end,today())){
            if(!contains(wide(window.event.name),v.query)&&!contains(wide(window.event.description),v.query))continue;
            std::string().swap(window.event.description);
            for(auto d=window.first;d<=window.last;d+=std::chrono::days{1}){
                if(occurs(window.event,d))v.hits.push_back({window.event,d,false});
                if(v.hits.size()>=10000)break;
            }
            if(v.hits.size()>=10000)break;
        }
        auto order=db.taskOrder();std::map<std::int64_t,std::size_t> ranks;for(std::size_t i=0;i<order.size();++i)ranks.emplace(order[i],i);auto rank=[&](auto id){auto it=ranks.find(id);return it==ranks.end()?order.size():it->second;};
        std::stable_sort(v.hits.begin(),v.hits.end(),[&](auto& a,auto& b){return a.date!=b.date?a.date<b.date:rank(a.event.id)<rank(b.event.id);});
    }
    InvalidateRect(v.window,nullptr,FALSE);
}
bool settingsDirty(const View& v){
    return !v.popup&&v.page==Page::settings&&(
        v.draftAuto!=autostart||v.draftTray!=closeToTray||v.draftLight!=light||v.draftRu!=ru||
        v.draftTimeZone!=timeZoneKey||v.draftWeek!=firstWeekday||v.draftDarkShade!=darkShade||v.draftLightShade!=lightShade||
        v.draftWallpaperX!=wallpaperX||v.draftWallpaperY!=wallpaperY||
        v.draftWallpaper!=wallpaperPresent||(v.wallpaperChanged&&v.draftWallpaper));
}
void resetSettingsDraft(View& v){
    bool changed=v.wallpaperChanged;
    v.draftAuto=autostart;v.draftTray=closeToTray;v.draftLight=light;v.draftRu=ru;v.draftWeek=firstWeekday;v.draftTimeZone=timeZoneKey;
    v.draftDarkShade=darkShade;v.draftLightShade=lightShade;v.draftWallpaperX=wallpaperX;v.draftWallpaperY=wallpaperY;v.draftWallpaper=wallpaperPresent;
    v.wallpaperChanged=false;std::vector<unsigned char>().swap(v.newWallpaper);v.expanded=-1;
    if(changed)invalidateWallpapers();else repaintWallpaper();
}
void applySettings(View& v){
    if(v.draftAuto!=autostart)changeStartup(v.draftAuto);
    Store db(database);db.preference("autostart",v.draftAuto?"true":"false");autostart=v.draftAuto;
    if(v.wallpaperChanged){db.wallpaper(v.newWallpaper);wallpaperPresent=db.hasWallpaper();}
    db.preference("wallpaperShadeDark",std::to_string(v.draftDarkShade));db.preference("wallpaperShadeLight",std::to_string(v.draftLightShade));darkShade=v.draftDarkShade;lightShade=v.draftLightShade;
    db.preference("wallpaperX",std::to_string(v.draftWallpaperX));db.preference("wallpaperY",std::to_string(v.draftWallpaperY));
    wallpaperX=v.draftWallpaperX;wallpaperY=v.draftWallpaperY;
    db.preference("theme",v.draftLight?"LIGHT":"DARK");db.preference("language",v.draftRu?"ru":"en");db.preference("closeToTray",v.draftTray?"true":"false");db.preference("firstWeekday",std::to_string(v.draftWeek));db.preference("timeZone",utf8(v.draftTimeZone));timeZoneKey=v.draftTimeZone;
    if(v.wallpaperChanged||light!=v.draftLight)invalidateWallpapers();light=v.draftLight;ru=v.draftRu;closeToTray=v.draftTray;firstWeekday=v.draftWeek;
    applyWindowBrand(v.window);if(trayView.window)applyWindowBrand(trayView.window);
    resetSettingsDraft(v);refresh();
}
bool resolveSettings(View& v,SettingsDecision decision){
    if(!settingsDirty(v))return true;
    if(decision==SettingsDecision::cancel)return false;
    if(decision==SettingsDecision::save)applySettings(v);else resetSettingsDraft(v);
    return true;
}
bool allowLeavingSettings(View& v){
    if(!settingsDirty(v))return true;
    return resolveSettings(v,askUnsavedSettings(v.window));
}
void navigate(View& v,Page page){
    bool leaving=v.page==Page::settings;
    if(leaving&&page!=Page::settings&&!allowLeavingSettings(v))return;
    if(v.searchBox){DestroyWindow(v.searchBox);v.searchBox=nullptr;KillTimer(v.window,2);}if(v.searchFont){DeleteObject(v.searchFont);v.searchFont=nullptr;}
    stopScroll(v);v.page=page;v.offset=0;v.gridOffset=0;v.scrollLimit=0;v.gridLimit=0;
    if(page!=Page::calendar){std::vector<std::vector<Occurrence>>().swap(v.calendar);v.selected.reset();}
    v.tableOffsets.clear();
    if(page!=Page::search){std::vector<Occurrence>().swap(v.hits);v.searchWrap={};v.query.clear();}
    if(page==Page::search){
        v.searchBox=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,0,0,1,1,v.window,nullptr,instance,nullptr);
        if(v.searchBox){installEditShortcuts(v.searchBox);v.searchFont=CreateFontW(-int(16*scale(v)),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        SendMessageW(v.searchBox,WM_SETFONT,reinterpret_cast<WPARAM>(v.searchFont),TRUE);SendMessageW(v.searchBox,EM_SETLIMITTEXT,256,0);SendMessageW(v.searchBox,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(tr(L"Find an event…",L"Найти событие…")));layoutSearch(v);SetFocus(v.searchBox);}
    }
    if(page==Page::settings)resetSettingsDraft(v);
    if(leaving){v.wallpaperChanged=false;std::vector<unsigned char>().swap(v.newWallpaper);invalidateWallpapers();}
    load(v);
}
void drawNavigation(View& v,Paint& p){
    auto z=logical(v);p.fill(D2D1::RectF(0,0,58,z.height),color(0x171717,0xe8e8e8));
    for(int i=0;i<4;++i){
        auto page=static_cast<Page>(i);float y=i==3?z.height-54:12+52.f*i;
        auto r=D2D1::RectF(8,y,50,y+42);bool active=v.page==page;
        if(active||inside(v.hoverX,v.hoverY,r))p.fill(r,selectedColor(),6);
        float sc=scale(v),stroke=std::max(1.f,std::round(1.7f*sc))/sc;
        auto snap=[&](float n){return (std::round(n*sc-stroke*sc/2)+stroke*sc/2)/sc;};
        float x=snap(29),cy=snap(y+21);auto c=active?fg():muted();
        auto line=[&](float x1,float y1,float x2,float y2){p.line(snap(x1),snap(y1),snap(x2),snap(y2),c,stroke);};
        auto path=[&](const std::vector<D2D1_POINT_2F>& points,bool closed){
            ComPtr<ID2D1PathGeometry> geometry;ComPtr<ID2D1GeometrySink> sink;
            require(factory->CreatePathGeometry(geometry.GetAddressOf()));require(geometry->Open(sink.GetAddressOf()));
            sink->BeginFigure(points.front(),D2D1_FIGURE_BEGIN_HOLLOW);
            for(std::size_t j=1;j<points.size();++j)sink->AddLine(points[j]);
            sink->EndFigure(closed?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN);require(sink->Close());
            p.brush->SetColor(c);p.rt->DrawGeometry(geometry.Get(),p.brush.Get(),stroke);
        };
        if(i==0){path({{x-10,cy-1},{x,cy-10},{x+10,cy-1}},false);
            path({{x-7,cy-3},{x-7,cy+9},{x-2.5f,cy+9},{x-2.5f,cy+2},{x+2.5f,cy+2},{x+2.5f,cy+9},{x+7,cy+9},{x+7,cy-3}},false);}
        if(i==1){p.border(D2D1::RectF(snap(x-9),snap(cy-8),snap(x+9),snap(cy+9)),c,2,stroke);line(x-9,cy-3,x+9,cy-3);line(x-5,cy-11,x-5,cy-5);line(x+5,cy-11,x+5,cy-5);}
        if(i==2){p.brush->SetColor(c);p.rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x-2,cy-2),7,7),p.brush.Get(),stroke);line(x+3,cy+3,x+10,cy+10);}
        if(i==3){
            std::vector<D2D1_POINT_2F> points;points.reserve(48);
            constexpr float pi=3.14159265358979323846f;
            for(int j=0;j<8;++j){
                constexpr float radius[]={8,8,10.5f,10.5f,8,8};
                constexpr float angles[]={-22.5f,-12,-9,9,12,22.5f};
                for(int k=0;k<6;++k){float a=(j*45+angles[k])*pi/180;points.push_back({x+radius[k]*std::cos(a),cy+radius[k]*std::sin(a)});}
            }path(points,true);p.brush->SetColor(c);p.rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x,cy),3.7f,3.7f),p.brush.Get(),stroke);
        }
        hit(v,r,[&v,page]{if(v.page!=page)navigate(v,page);});
    }
}
void scrollbar(View& v,Paint& p,float topY,float bottomY,float total,float offset,bool grid=false){
    float h=bottomY-topY;if(total<=h||h<=0)return;
    float thumb=std::min(h,std::max(20.f,h*h/total)),y=topY+(h-thumb)*offset/(total-h),w=logical(v).width;
    v.scrollTracks.push_back({topY,bottomY,y,thumb,grid});
    auto c=muted();c.a=(v.hoverX>=w-15||v.draggingScroll)?.85f:((v.hoverY>=topY&&v.hoverY<=bottomY&&v.hoverX>=left(v))||v.scrolling?.45f:0.f);
    if(v.popup)c.a=std::max(c.a,.45f);
    p.fill(D2D1::RectF(w-8,y,w-4,y+thumb),c,2);
}
// Uniform line spacing keeps every continuation aligned and the checkbox on line one.
float wrapLine(float font){return std::ceil(font*1.35f);}
ComPtr<IDWriteTextFormat> wrapFormat(float font,bool bold=false){
    ComPtr<IDWriteTextFormat> format;
    require(writing->CreateTextFormat(L"Segoe UI",nullptr,bold?DWRITE_FONT_WEIGHT_BOLD:DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,font,ru?L"ru-RU":L"en-US",format.GetAddressOf()));
    require(format->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP));
    require(format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR));
    require(format->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM,wrapLine(font),wrapLine(font)*.8f));
    return format;
}
ComPtr<IDWriteTextLayout> wrapLayout(const std::string& name,IDWriteTextFormat* format,float width){
    auto value=wide(name);ComPtr<IDWriteTextLayout> layout;
    require(writing->CreateTextLayout(value.data(),UINT32(value.size()),format,std::max(1.f,width),100000.f,layout.GetAddressOf()));
    return layout;
}
 #include "markdown_view.inc"
void measureRows(WrapCache& cache,const std::vector<Occurrence>& rows,float width,float font,float minimum,bool bold,IDWriteTextFormat* format,bool descriptions=false){
    width=std::max(1.f,width);
    if(cache.starts.size()==rows.size()+1&&cache.width==width&&cache.font==font&&cache.minimum==minimum&&cache.bold==bold&&cache.russian==ru&&cache.descriptions==descriptions)return;
    cache={width,font,minimum,bold,ru,descriptions,{0}};cache.starts.reserve(rows.size()+1);
    // Recurring search results often share the same name; measure each distinct name once.
    std::map<std::pair<std::string_view,std::string_view>,float> heights;
    for(const auto& row:rows){
        auto [it,inserted]=heights.try_emplace(std::make_pair(std::string_view(row.event.name),descriptions?std::string_view(row.event.description):std::string_view{}),minimum);
        if(inserted){auto layout=wrapLayout(row.event.name,format,width);DWRITE_TEXT_METRICS m{};require(layout->GetMetrics(&m));it->second=minimum+std::max(0.f,std::ceil(m.height)-wrapLine(font));if(descriptions&&!row.event.description.empty())it->second+=5+descriptionLayout(row.event.description,width);}
        cache.starts.push_back(cache.starts.back()+it->second);
    }
}
std::size_t visibleRow(const WrapCache& cache,float offset){
    auto it=std::upper_bound(cache.starts.begin(),cache.starts.end(),std::max(0.f,offset));
    return it==cache.starts.begin()?0:std::size_t(it-cache.starts.begin()-1);
}
void drawRows(View& v,Paint& p,float y,float bottom,float height){
    v.taskRects.clear();
    auto w=logical(v).width,l=left(v);
    float visible=std::max(0.f,bottom-y),font=v.popup?15.f:16.f,textX=l+31,textRight=w-(v.popup?18:58);
    bool cards=v.wallpaperBitmap.Get()&&(v.popup||v.page==Page::today);
    if(cards&&!v.popup)textRight=std::min(textRight,l+850.f-58);
    auto format=wrapFormat(font,cards&&!v.popup);measureRows(v.rowWrap,v.rows,textRight-textX,font,height,cards&&!v.popup,format.Get(),!v.popup);
    auto& starts=v.rowWrap.starts;
    v.scrollLimit=std::max(0.f,starts.back()-visible);clamp(v);
    if(visible<=0)return;
    p.rt->PushAxisAlignedClip(D2D1::RectF(l-(cards?8:0),y,w-12,bottom),D2D1_ANTIALIAS_MODE_ALIASED);
    if(v.rows.empty()){p.text(tr(L"No events",L"Нет событий"),D2D1::RectF(l,y,w-20,y+28),15,secondary(v));}
    const float cardRight=cards&&!v.popup?std::min(w-18,l+832.f):w-18;
    auto drawTask=[&](std::size_t i,float yy,bool lifted){
        auto& row=v.rows[i];
        const float rowSize=starts[i+1]-starts[i];
        auto panel=D2D1::RectF(l-7,yy+1,cardRight,yy+rowSize-3);
        if(lifted){
            auto shadow=panel;shadow.left+=2;shadow.right+=2;shadow.top+=3;shadow.bottom+=3;
            p.fill(shadow,D2D1::ColorF(0.f,0.f,0.f,light?.10f:.24f),7);
            auto fill=color(0x303030,0xf5f5f5);fill.a=.97f;
            p.fill(panel,fill,6);auto edge=accent();edge.a=.75f;p.border(panel,edge,6);
        }else if(cards){
            if(v.popup)taskGlass(p,panel,!row.event.description.empty());else todayTaskGlass(p,panel,!row.event.description.empty());}
        auto r=D2D1::RectF(l,yy+(height-22)/2,l+22,yy+(height+22)/2);
        if(!v.dragTask&&inside(v.hoverX,v.hoverY,r))p.fill(r,surface(),4);
        p.border(r,cards?fg():accent(),4);if(row.done){p.line(r.left+5,r.top+5,r.right-5,r.bottom-5,fg(),1.5f);p.line(r.right-5,r.top+5,r.left+5,r.bottom-5,fg(),1.5f);}
        auto click=r;click.top=std::max(click.top,y);click.bottom=std::min(click.bottom,bottom);
        if(click.bottom>click.top)hit(v,click,[&v,i]{auto row=v.rows.at(i);{Store db(database);db.mark(row.event.id,row.date,!row.done);}refresh();});
        float shadow=p.wallpaperInk;if(cards||lifted)p.wallpaperInk=0;
        auto nameColor=fg();if(row.done)nameColor.a=cards?.76f:.62f;
        auto layout=wrapLayout(row.event.name,format.Get(),textRight-textX);
        float titleTop=yy+(height-wrapLine(font))/2;
        p.wrapped(layout.Get(),textX,titleTop,nameColor);
        if(!v.popup&&!row.event.description.empty()){
            auto ink=secondary(v);ink.a*=cards?(row.done?.77f:.95f):(row.done?.65f:.9f);
            auto begin=v.actions.size();descriptionLayout(row.event.description,textRight-textX,&p,&v,&row,textX,titleTop+layoutHeight(layout.Get())+5,ink);
            for(std::size_t j=begin;j<v.actions.size();++j){v.actions[j].rect.top=std::max(v.actions[j].rect.top,y);v.actions[j].rect.bottom=std::min(v.actions[j].rect.bottom,bottom);}
        }
        if(!v.popup){float menuRight=cards?std::min(w-18,l+850.f-18):w-18;auto m=D2D1::RectF(menuRight-31,yy+7,menuRight-5,yy+height-7);if(!v.dragTask&&inside(v.hoverX,v.hoverY,m))p.fill(m,glassSelection(),5);p.text(L"⋯",m,17,muted(),false,true);
            m.top=std::max(m.top,y);m.bottom=std::min(m.bottom,bottom);if(m.bottom>m.top)hit(v,m,[&v,i,m]{rowMenu(v,i,int(m.right*scale(v)),int((m.bottom+28)*scale(v)));});}
        p.wallpaperInk=shadow;
    };
    for(std::size_t i=visibleRow(v.rowWrap,v.offset);i<v.rows.size();++i){
        float yy=y+starts[i]-v.offset;if(yy>=bottom)break;
        auto area=D2D1::RectF(l,std::max(y,yy),cardRight,std::min(bottom,y+starts[i+1]-v.offset));
        if(!v.popup&&v.page==Page::today)v.taskRects.emplace_back(i,area);
        if(v.dragTask==i){
            auto placeholder=D2D1::RectF(l-7,yy+1,cardRight,y+starts[i+1]-v.offset-3);
            auto ink=accent();ink.a=.12f;p.fill(placeholder,ink,6);ink.a=.38f;p.border(placeholder,ink,6);
        }else drawTask(i,yy,false);
        if(v.dragTask&&v.dropTask==i&&*v.dragTask!=i){float edge=*v.dragTask<i?area.bottom-2:area.top+2;p.line(area.left,edge,area.right,edge,accent(),2);}
    }
    if(v.dragTask&&*v.dragTask<v.rows.size()){
        auto i=*v.dragTask;auto count=v.actions.size();
        D2D1_MATRIX_3X2_F original{};p.rt->GetTransform(&original);
        auto dx=v.dragPointerX-v.dragPressX;
        // Keep the lifted card inside the list horizontally, allowing a small sideways motion.
        dx=std::clamp(dx,-(cards?2.f:0.f),std::max(0.f,w-12-cardRight));
        auto translated=original;translated._31+=dx;p.rt->SetTransform(translated);
        drawTask(i,y+starts[i]-v.offset+v.dragPointerY-v.dragPressY,true);
        p.rt->SetTransform(original);
        v.actions.resize(count);
    }
    p.rt->PopAxisAlignedClip();scrollbar(v,p,y,bottom,starts.back(),v.offset);
}
void drawToday(View& v,Paint& p){
    auto z=logical(v);float l=left(v);
    float oldShadow=p.wallpaperInk;
    if(v.popup)p.text(tr(L"Today",L"Сегодня"),D2D1::RectF(l,10,z.width-18,44),23,fg(),true);
    else p.text(tr(L"Today",L"Сегодня"),D2D1::RectF(l,10,z.width-60,54),32,fg(),true);
    auto completed=std::count_if(v.rows.begin(),v.rows.end(),[](auto& r){return r.done;});
    int percent=v.rows.empty()?0:int(100.0*completed/v.rows.size()+.5);
    if(!v.rows.empty()||v.popup){
        if(v.popup){p.fill(D2D1::RectF(l,51,l+115,56),color(0x3d3d3d,0xdadada),2.5f);if(percent)p.fill(D2D1::RectF(l,51,l+115.f*percent/100,56),color(0xaaaaaa,0x666666),2.5f);}
        else{
            constexpr float progressWidth=184.f;
            auto track=light?D2D1::ColorF(.30f,.35f,.34f,.32f):D2D1::ColorF(.78f,.84f,.84f,.30f);
            auto progress=color(0xd1e4d8,0x53796a);
            p.fill(D2D1::RectF(l,57,l+progressWidth,69),track,6);
            if(percent)p.fill(D2D1::RectF(l,57,l+progressWidth*percent/100,69),progress,6);
        }
        if(v.popup)p.text(std::to_wstring(percent)+L"%",D2D1::RectF(l+123,42,l+190,64),13,secondary(v));
        else p.text(std::to_wstring(percent)+L"%",D2D1::RectF(l+195,49,l+260,77),17,fg());
    }
    if(v.popup)p.text(dateLabel(v.date),D2D1::RectF(l,65,z.width-22,88),14,secondary(v));
    else p.text(dateLabel(v.date),D2D1::RectF(l,v.rows.empty()?57.f:76.f,z.width-22,v.rows.empty()?86.f:104.f),17,secondary(v));
    if(!v.popup)button(v,p,addRect(v),L"+",[&v]{createEvent(v,today());},true,false,20);
    p.wallpaperInk=oldShadow;
    drawRows(v,p,v.popup?105.f:(v.rows.empty()?99.f:117.f),contentBottom(v),v.popup?39.f:45.f);
    if(v.popup)button(v,p,D2D1::RectF(z.width-113,z.height-43,z.width-18,z.height-12),tr(L"Open",L"Открыть"),[&v]{DestroyWindow(v.window);showMain();},true);
}
void chooseDate(View& v,Date d){stopScroll(v);if(v.selected==d)v.selected.reset();else v.selected=d;v.offset=0;load(v);}
struct DayRect { Date date;D2D1_RECT_F rect; };
std::vector<DayRect> dayRects;
std::optional<Date> calendarDateAt(View& v,float x,float y){
    if(v.popup||v.page!=Page::calendar||y<167||y>=v.detailTop)return {};
    for(auto& d:dayRects)if(inside(x,y,d.rect))return d.date;return {};
}
void shift(View& v,int amount){stopScroll(v);
    if(v.mode==Mode::day)v.anchor+=std::chrono::days{amount};
    else if(v.mode==Mode::week)v.anchor+=std::chrono::days{7*amount};
    else v.anchor=shiftMonth(v.anchor,(v.mode==Mode::year?12:1)*amount);
    v.selected.reset();v.offset=v.gridOffset=0;load(v);
}
void drawCalendar(View& v,Paint& p){
    auto z=logical(v);float l=left(v),right=z.width-20,w=right-l;
    heading(v,p,tr(L"Calendar",L"Календарь"));
    button(v,p,addRect(v),L"+",[&v]{createEvent(v,v.selected.value_or(v.anchor));},true,false,20);
    const wchar_t* modes[]={tr(L"Day",L"День"),tr(L"Week",L"Неделя"),tr(L"Month",L"Месяц"),tr(L"Year",L"Год")};
    for(int i=0;i<4;++i)button(v,p,D2D1::RectF(l+i*79,65,l+i*79+75,98),modes[i],[&v,i]{if(v.mode==static_cast<Mode>(i))return;stopScroll(v);v.mode=static_cast<Mode>(i);{Store db(database);db.preference("calendar.mode",std::to_string(i));}v.selected.reset();v.offset=v.gridOffset=0;load(v);},false,v.mode==static_cast<Mode>(i));
    button(v,p,D2D1::RectF(l,112,l+32,143),L"‹",[&v]{shift(v,-1);},false,false,23);
    button(v,p,D2D1::RectF(right-120,112,right-86,143),L"›",[&v]{shift(v,1);},false,false,23);
    button(v,p,D2D1::RectF(right-82,112,right,143),tr(L"Today",L"Сегодня"),[&v]{stopScroll(v);v.anchor=today();v.selected=v.anchor;v.offset=v.gridOffset=0;load(v);},true);
    auto weekLabel=[](Date d,bool year){
        auto date=std::chrono::year_month_day{d};SYSTEMTIME st{};st.wYear=WORD(int(date.year()));st.wMonth=WORD(unsigned(date.month()));st.wDay=WORD(unsigned(date.day()));
        wchar_t result[80]{};GetDateFormatEx(ru?L"ru-RU":L"en-US",0,&st,year?L"d MMM yyyy":L"d MMM",result,80,nullptr);return std::wstring(result);
    };
    auto label=v.mode==Mode::year?std::to_wstring(int(std::chrono::year_month_day{v.anchor}.year())):v.mode==Mode::day?dateLabel(v.anchor):v.mode==Mode::week?weekLabel(v.first,false)+L" – "+weekLabel(v.first+std::chrono::days{6},true):monthLabel(v.anchor);
    p.text(label,D2D1::RectF(l+38,112,right-126,143),16,fg(),true,true);
    float gridTop=167,available=std::max(80.f,z.height-gridTop-14);
    int weeks=int((v.calendar.size()+6)/7);
    float minGrid=v.mode==Mode::month?24+weeks*57.f:160.f;
    float detail=0;
    if(v.selected){
        auto format=wrapFormat(16);
        measureRows(v.rowWrap,v.rows,z.width-58-(l+31),16,30,false,format.Get(),true);
        detail=std::min(std::max(70.f,available-minGrid-8),42+std::max(30.f,v.rowWrap.starts.back()));
    }
    float gridBottom=z.height-14-detail-(v.selected?8:0);v.detailTop=gridBottom;
    dayRects.clear();v.gridLimit=0;
    p.rt->PushAxisAlignedClip(D2D1::RectF(l,gridTop,right,gridBottom),D2D1_ANTIALIAS_MODE_ALIASED);
    auto box=[&](Date date,D2D1_RECT_F r,bool outside){
        auto fill=wallpaperPresent?(v.selected==date?glassSelection():glass()):(v.selected==date?selectedColor():surface());
        float opacity=(outside?.42f:1.f)*(date<today()?.75f:1.f);if(v.selected==date)opacity=1;
        fill.a*=opacity;auto edge=v.selected==date||inside(v.hoverX,v.hoverY,r)?accent():(wallpaperPresent?glassEdge():lineColor());edge.a*=opacity;
        p.fill(r,fill,6);p.border(r,edge,6);
        auto day=unsigned(std::chrono::year_month_day{date}.day());
        auto ink=fg();ink.a=opacity;
        p.text(std::to_wstring(day),D2D1::RectF(r.left+6,r.top+3,r.right-3,r.top+24),15,ink,true);
        auto idx=(date-v.first).count();if(idx>=0&&std::size_t(idx)<v.calendar.size()&&!v.calendar[std::size_t(idx)].empty())
            p.text(std::to_wstring(v.calendar[std::size_t(idx)].size())+L"  •",D2D1::RectF(r.left+6,r.top+24,r.right-2,r.top+46),13,ink);
        auto q=r;q.top=std::max(q.top,gridTop);q.bottom=std::min(q.bottom,gridBottom);
        if(q.bottom>q.top){dayRects.push_back({date,q});hit(v,q,[&v,date]{chooseDate(v,date);});}
    };
    if(v.mode==Mode::month){
        float cw=(w+5)/7,cell=std::max(57.f,(gridBottom-gridTop-24)/std::max(1,weeks));
        v.gridLimit=std::max(0.f,24+weeks*cell-(gridBottom-gridTop));v.gridOffset=std::clamp(v.gridOffset,0.f,v.gridLimit);
        for(int i=0;i<7;++i)p.text(dayShort(firstWeekday+i),D2D1::RectF(l+i*cw,gridTop-v.gridOffset,l+(i+1)*cw,gridTop+22-v.gridOffset),14,muted());
        for(std::size_t i=0;i<v.calendar.size();++i){auto d=v.first+std::chrono::days{static_cast<long long>(i)};float x=l+(i%7)*cw,y=gridTop+24+(i/7)*cell-v.gridOffset;
            box(d,D2D1::RectF(x,y,x+cw-5,y+cell-5),std::chrono::year_month_day{d}.month()!=std::chrono::year_month_day{v.anchor}.month());}
    }else if(v.mode==Mode::year){
        float cw=(w+7)/3,bh=190;v.gridLimit=std::max(0.f,4*bh-(gridBottom-gridTop));v.gridOffset=std::clamp(v.gridOffset,0.f,v.gridLimit);
        auto yr=std::chrono::year_month_day{v.anchor}.year();
        for(int m=0;m<12;++m){
            auto date=Date{yr/std::chrono::month{unsigned(m+1)}/1};float x=l+(m%3)*cw,y=gridTop+(m/3)*bh-v.gridOffset;
            p.fill(D2D1::RectF(x,y,x+cw-7,y+bh-7),wallpaperPresent?glass():surface(),6);p.border(D2D1::RectF(x,y,x+cw-7,y+bh-7),wallpaperPresent?glassEdge():lineColor(),6);p.text(monthLabel(date,false),D2D1::RectF(x+8,y+3,x+cw-8,y+28),15,fg(),true);
            auto count=(shiftMonth(date,1)-date).count();int offset=int((date-weekStart(date)).count());float dw=(cw-18)/7;
            for(int j=0;j<count;++j){auto d=date+std::chrono::days{j};int n=offset+j;float xx=x+6+(n%7)*dw,yy=y+29+(n/7)*25.f;auto r=D2D1::RectF(xx,yy,xx+dw-2,yy+23);
                if(v.selected==d){p.fill(r,wallpaperPresent?glassSelection():selectedColor(),4);p.border(r,accent(),4);}
                auto idx=std::size_t((d-v.first).count());bool active=idx<v.calendar.size()&&!v.calendar[idx].empty();
                p.text(std::to_wstring(j+1),r,11,active?accent():muted(),active,true);
                r.top=std::max(r.top,gridTop);r.bottom=std::min(r.bottom,gridBottom);
                if(r.bottom>r.top){dayRects.push_back({d,r});hit(v,r,[&v,d]{chooseDate(v,d);});}
            }
        }
    }else{
        float cw=w/std::max<std::size_t>(1,v.calendar.size()),maxRows=0;
        auto format=wrapFormat(14);v.gridWrap.resize(v.calendar.size());
        for(std::size_t i=0;i<v.calendar.size();++i){
            measureRows(v.gridWrap[i],v.calendar[i],cw-20,14,34,false,format.Get());
            maxRows=std::max(maxRows,v.gridWrap[i].starts.back());
        }
        float total=std::max(gridBottom-gridTop,36+maxRows);v.gridLimit=std::max(0.f,total-(gridBottom-gridTop));v.gridOffset=std::clamp(v.gridOffset,0.f,v.gridLimit);
        for(std::size_t i=0;i<v.calendar.size();++i){auto d=v.first+std::chrono::days{static_cast<long long>(i)};float x=l+i*cw,y=gridTop-v.gridOffset;
            auto r=D2D1::RectF(x,y,x+cw-5,y+total-2);p.fill(r,wallpaperPresent?(v.selected==d?glassSelection():glass()):(v.selected==d?selectedColor():surface()),5);p.border(r,v.selected==d?accent():wallpaperPresent?glassEdge():lineColor(),5);
            p.text(std::wstring(dayShort(int(std::chrono::weekday{d}.iso_encoding())-1))+L" "+std::to_wstring(unsigned(std::chrono::year_month_day{d}.day())),D2D1::RectF(x+6,y+3,x+cw-8,y+28),15,fg(),true);
            auto& cache=v.gridWrap[i];
            for(std::size_t j=visibleRow(cache,gridTop-y-34);j<v.calendar[i].size();++j){
                float yy=y+34+cache.starts[j];if(yy>=gridBottom)break;auto& row=v.calendar[i][j];
                auto rr=D2D1::RectF(x+5,yy,x+cw-10,y+34+cache.starts[j+1]-5);
                auto entry=color(0x1f1f1f,0xf4f4f4);if(wallpaperPresent){entry=glass();entry.a=.28f;}p.fill(rr,entry,4);
                auto layout=wrapLayout(row.event.name,format.Get(),cw-20);p.wrapped(layout.Get(),rr.left+5,yy+(29-wrapLine(14))/2,row.done?muted():fg());
            }
            r.top=std::max(r.top,gridTop);r.bottom=std::min(r.bottom,gridBottom);dayRects.push_back({d,r});hit(v,r,[&v,d]{chooseDate(v,d);});
        }
    }
    p.rt->PopAxisAlignedClip();
    scrollbar(v,p,gridTop,gridBottom,gridBottom-gridTop+v.gridLimit,v.gridOffset,true);
    if(v.selected){
        float y=gridBottom+8;auto detailBg=color(0x282828,0xf1f1f1);if(wallpaperPresent)detailBg=glass();p.fill(D2D1::RectF(l-8,y,right+4,z.height-8),detailBg,5);p.line(l,y,right,y,wallpaperPresent?glassEdge():lineColor());p.text(dateLabel(*v.selected),D2D1::RectF(l,y+4,right-40,y+36),15,fg());
        auto detailAdd=D2D1::RectF(right-34,y+4,right,y+36);
        button(v,p,detailAdd,L"+",[&v,detailAdd]{createEvent(v,*v.selected,{},detailAdd);},true,false,20);
        drawRows(v,p,y+40,z.height-10,30);
    }else{v.scrollLimit=0;v.offset=0;}
}
void drawSearch(View& v,Paint& p){
    auto z=logical(v);float l=left(v);heading(v,p,tr(L"Search",L"Поиск"));
    p.fill(D2D1::RectF(l,66,z.width-22,98),color(0x1f1f1f,0xf4f4f4),5);p.border(D2D1::RectF(l,66,z.width-22,98),lineColor(),5);
    if(v.query.empty())return;
    p.text(std::wstring(tr(L"Results: ",L"Результатов: "))+std::to_wstring(v.hits.size())+(v.hits.size()==10000?L"+":L""),D2D1::RectF(l,108,z.width-20,132),14,muted());
    float y=140,bottom=z.height-12,h=53,width=z.width-225-l;
    auto format=wrapFormat(16,true);measureRows(v.searchWrap,v.hits,std::max(1.f,width-12),16,h,true,format.Get());auto& starts=v.searchWrap.starts;
    v.scrollLimit=std::max(0.f,starts.back()-std::max(0.f,bottom-y));clamp(v);
    p.rt->PushAxisAlignedClip(D2D1::RectF(l,y,z.width-12,bottom),D2D1_ANTIALIAS_MODE_ALIASED);
    for(std::size_t i=visibleRow(v.searchWrap,v.offset);i<v.hits.size();++i){
        float yy=y+starts[i]-v.offset;if(yy>=bottom)break;auto& row=v.hits[i];
        if(v.wallpaperBitmap){auto panel=D2D1::RectF(l,yy+1,z.width-18,y+starts[i+1]-v.offset-3);p.fill(panel,glass(),6);p.border(panel,glassEdge(),6);}
        auto layout=wrapLayout(row.event.name,format.Get(),std::max(1.f,width-12));p.wrapped(layout.Get(),l+6,yy+(25-wrapLine(16))/2,fg());
        float extra=starts[i+1]-starts[i]-h;
        p.text(dateLabel(row.date),D2D1::RectF(l+6,yy+25+extra,z.width-225,yy+48+extra),14,muted());
        auto r=D2D1::RectF(z.width-216,yy+9,z.width-20,yy+40);auto d=row.date;
        if(r.top>=y&&r.bottom<=bottom)button(v,p,r,tr(L"Go to event",L"Перейти к событию"),[&v,d]{navigate(v,Page::calendar);v.mode=Mode::month;{Store db(database);db.preference("calendar.mode","2");}v.anchor=d;v.selected=d;load(v);},true,false,14);
    }
    p.rt->PopAxisAlignedClip();scrollbar(v,p,y,bottom,starts.back(),v.offset);
}
void drawSettings(View& v,Paint& p){
    auto z=logical(v);float l=left(v),right=std::min(z.width-20,l+800),x=right-245,y=66-v.offset;
    p.text(tr(L"Settings",L"Настройки"),D2D1::RectF(l,0,z.width-60,40),25,fg(),true);
    auto startActions=v.actions.size();p.rt->PushAxisAlignedClip(D2D1::RectF(l,65,z.width-12,z.height-55),D2D1_ANTIALIAS_MODE_ALIASED);
    auto choice=[&](int id,const wchar_t* label,std::vector<std::wstring> values,int current,std::function<void(int)> set){
        p.text(label,D2D1::RectF(l,y,x-10,y+32),16,fg());
        auto summary=D2D1::RectF(x,y,right,y+32);p.fill(summary,inside(v.hoverX,v.hoverY,summary)?surface():color(0x1f1f1f,0xf4f4f4),5);p.border(summary,lineColor(),5);
        p.text(values[std::size_t(current)],D2D1::RectF(x+10,y,right-30,y+32),16,fg(),false,false,true);chevron(p,right-15,y+16,v.expanded==id,muted());hit(v,summary,[&v,id]{v.expanded=v.expanded==id?-1:id;});
        y+=43;
        if(v.expanded==id){
            float bottom=y+8+30.f*values.size();auto panel=D2D1::RectF(x,y-5,right,bottom-5);
            p.fill(panel,color(0x1f1f1f,0xf4f4f4),5);p.border(panel,lineColor(),5);
            y-=1;for(int i=0;i<int(values.size());++i){auto item=D2D1::RectF(x+4,y,right-4,y+29);
                if(i==current||inside(v.hoverX,v.hoverY,item))p.fill(item,selectedColor(),4);
                p.text(values[std::size_t(i)],D2D1::RectF(item.left+7,item.top,item.right-6,item.bottom),16,fg(),false,false,true);
                hit(v,item,[&v,set,i]{set(i);v.expanded=-1;});y+=30;
            }y=bottom+5;
        }
    };
    choice(0,tr(L"Theme",L"Тема"),{tr(L"Dark",L"Тёмная"),tr(L"Light",L"Светлая")},v.draftLight?1:0,[&v](int i){v.draftLight=i!=0;});
    choice(1,tr(L"Language / Язык",L"Язык / Language"),{L"English",L"Русский"},v.draftRu?1:0,[&v](int i){v.draftRu=i!=0;});
    std::vector<std::wstring> days;const wchar_t* enDays[]={L"Monday",L"Tuesday",L"Wednesday",L"Thursday",L"Friday",L"Saturday",L"Sunday"};const wchar_t* ruDays[]={L"понедельник",L"вторник",L"среда",L"четверг",L"пятница",L"суббота",L"воскресенье"};for(int i=0;i<7;++i)days.push_back((ru?ruDays:enDays)[i]);
    choice(2,tr(L"First weekday",L"Первый день недели"),days,v.draftWeek,[&v](int i){v.draftWeek=i;});
    std::vector<std::wstring> zoneLabels{tr(L"Automatic (system)",L"Автоматически (система)")};
    int zoneIndex=0;
    for(auto& zone:timeZones){zoneLabels.emplace_back(zone.TimeZoneKeyName);if(v.draftTimeZone==zone.TimeZoneKeyName)zoneIndex=int(zoneLabels.size())-1;}
    choice(3,tr(L"Time zone",L"Часовой пояс"),zoneLabels,zoneIndex,[&v](int i){v.draftTimeZone=i?std::wstring(timeZones[std::size_t(i-1)].TimeZoneKeyName):std::wstring{};});
    float chooseWidth=ru?184.f:156.f,removeWidth=78.f;
    float chooseX=right-chooseWidth,removeX=chooseX-8-removeWidth;
    float statusLeft=std::max(l+205,removeX-165);
    p.text(tr(L"Workspace background",L"Фон рабочей области"),D2D1::RectF(l,y,statusLeft-8,y+32),16,fg(),false,false,true);
    p.text(v.draftWallpaper?tr(L"Image selected",L"Изображение установлено"):tr(L"No image",L"Без изображения"),D2D1::RectF(statusLeft,y,removeX-8,y+32),13,muted(),false,false,true);
    button(v,p,D2D1::RectF(removeX,y,chooseX-8,y+32),tr(L"Remove",L"Убрать"),[&v]{v.draftWallpaper=false;v.wallpaperChanged=true;std::vector<unsigned char>().swap(v.newWallpaper);invalidateWallpapers();},true,false,14);
    button(v,p,D2D1::RectF(chooseX,y,right,y+32),tr(L"Choose image",L"Выбрать изображение"),[&v]{chooseWallpaper(v);},true,false,14);y+=46;
    // Three live sliders with the same Apply/Cancel/Revert semantics.
    auto slider=[&](int index,const wchar_t* label,int value,int saved,int minimum,int maximum){
        p.text(label,D2D1::RectF(l+20,y,x-10,y+32),16,fg(),false,false,true);
        auto revert=D2D1::RectF(right-88,y,right,y+32);
        auto track=D2D1::RectF(x,y+5,right-140,y+27);
        v.wallpaperTracks[std::size_t(index)]=track;
        float knob=track.left+(track.right-track.left)*(value-minimum)/float(maximum-minimum);
        auto trackInk=lineColor();p.fill(D2D1::RectF(track.left,y+14,track.right,y+18),trackInk,2);
        if(index==0)p.fill(D2D1::RectF(track.left,y+14,knob,y+18),accent(),2);
        else{float center=(track.left+track.right)/2;p.line(center,y+10,center,y+22,accent());p.fill(D2D1::RectF(std::min(center,knob),y+14,std::max(center,knob),y+18),accent(),2);}
        p.brush->SetColor(v.draftWallpaper?fg():muted());p.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knob,y+16),6,6),p.brush.Get());
        auto number=(index&&value>0?std::wstring(L"+"):std::wstring{})+std::to_wstring(value)+L"%";
        p.text(number,D2D1::RectF(right-138,y,right-92,y+32),13,fg(),false,true);
        if(value!=saved)button(v,p,revert,tr(L"Revert",L"Вернуть"),[&v,index]{if(index==0){if(light)v.draftLightShade=lightShade;else v.draftDarkShade=darkShade;}else if(index==1)v.draftWallpaperY=wallpaperY;else v.draftWallpaperX=wallpaperX;repaintWallpaper();},true,false,14);
        else{p.border(revert,lineColor(),5);p.text(tr(L"Revert",L"Вернуть"),revert,14,muted(),false,true);}
        auto& clipped=v.wallpaperTracks[std::size_t(index)];clipped.top=std::max(clipped.top,65.f);clipped.bottom=std::min(clipped.bottom,z.height-55);
        y+=38;
    };
    slider(0,tr(L"Background dimming",L"Приглушение фона"),light?v.draftLightShade:v.draftDarkShade,light?lightShade:darkShade,0,100);
    slider(1,tr(L"Vertical position",L"Положение по вертикали"),v.draftWallpaperY,wallpaperY,-100,100);
    slider(2,tr(L"Horizontal position",L"Положение по горизонтали"),v.draftWallpaperX,wallpaperX,-100,100);
    y+=5;
    auto r=D2D1::RectF(l,y,l+22,y+22);if(inside(v.hoverX,v.hoverY,r))p.fill(r,surface(),4);p.border(r,accent(),4);
    if(v.draftTray){p.line(l+5,y+5,l+17,y+17,fg(),1.5f);p.line(l+17,y+5,l+5,y+17,fg(),1.5f);}
    p.text(tr(L"Close to tray",L"При закрытии сворачивать в трей"),D2D1::RectF(l+31,y-4,right,y+28),16,fg());hit(v,D2D1::RectF(l,y,right,y+26),[&v]{v.draftTray=!v.draftTray;});y+=34;
    r=D2D1::RectF(l,y,l+22,y+22);if(inside(v.hoverX,v.hoverY,r))p.fill(r,surface(),4);p.border(r,accent(),4);
    if(v.draftAuto){p.line(l+5,y+5,l+17,y+17,fg(),1.5f);p.line(l+17,y+5,l+5,y+17,fg(),1.5f);}
    p.text(tr(L"Start with Windows",L"Запускать вместе с Windows"),D2D1::RectF(l+31,y-4,right,y+28),16,fg());hit(v,D2D1::RectF(l,y,right,y+26),[&v]{v.draftAuto=!v.draftAuto;});y+=42;
    p.line(l,y,right,y,lineColor());y+=14;
    button(v,p,D2D1::RectF(l,y,l+250,y+32),tr(L"Create backup",L"Создать резервную копию"),[&v]{saveBackup(v);},true);y+=40;
    button(v,p,D2D1::RectF(l,y,l+250,y+32),tr(L"Open backup folder",L"Открыть папку копий"),[&v]{openBackups(v);},true);y+=40;
    button(v,p,D2D1::RectF(l,y,l+250,y+32),tr(L"Restore backup",L"Восстановить из копии"),[&v]{restoreBackup(v);},true);y+=37;
    p.text(tr(L"Manual backups contain local data and settings.",L"Только ручные копии. Копия содержит локальные данные и настройки."),D2D1::RectF(l,y,right,y+24),13,secondary(v));y+=35;
    float applyWidth=std::max(100.f,p.textWidth(tr(L"Apply",L"Применить"),15)+24),cancelWidth=std::max(94.f,p.textWidth(tr(L"Cancel",L"Отмена"),15)+24);
    button(v,p,D2D1::RectF(right-applyWidth-cancelWidth-8,y,right-applyWidth-8,y+32),tr(L"Cancel",L"Отмена"),[&v]{resetSettingsDraft(v);},true);
    button(v,p,D2D1::RectF(right-applyWidth,y,right,y+32),tr(L"Apply",L"Применить"),[&v]{
        applySettings(v);
    },true);
    p.rt->PopAxisAlignedClip();for(std::size_t i=startActions;i<v.actions.size();++i){auto& clipped=v.actions[i].rect;clipped.top=std::max(clipped.top,65.f);clipped.bottom=std::min(clipped.bottom,z.height-55);}
    v.scrollLimit=std::max(0.f,y+v.offset+50-(z.height-55));clamp(v);
    scrollbar(v,p,65,z.height-55,z.height-120+v.scrollLimit,v.offset);
    auto about=fg();about.a=.45f;p.text(L"Shunxu-Tasks · 1.2.0",D2D1::RectF(l,z.height-23,right,z.height-9),11,about);
    button(v,p,D2D1::RectF(l+130,z.height-45,l+250,z.height-13),tr(L"License",L"Лицензия"),[&v]{showLicense(v.window);},true,false,14);
    button(v,p,D2D1::RectF(z.width-180,z.height-45,z.width-20,z.height-13),tr(L"Reset settings",L"Сбросить настройки"),[&v]{
        if(!confirm(v.window,tr(L"Reset settings?",L"Сбросить настройки?")))return;
        changeStartup(false);resetPreferences();
        readSettings();applyWindowBrand(v.window);if(trayView.window)applyWindowBrand(trayView.window);refresh();navigate(v,Page::settings);
    },true,false,14);
}
