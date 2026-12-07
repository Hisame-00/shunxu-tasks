// Compact event form and themed date/recurrence choices.
struct EditorState {
    HWND owner{},name{};
    HFONT font{};
    ComPtr<ID2D1HwndRenderTarget> target;
    std::vector<Hit> actions;
    Date date{},browse{};
    Repeat repeat{Repeat::once};
    unsigned weekdays{};
    int panel{}; // 0 closed, 1 date picker, 2 recurrence choices
    UINT dpi=96;
    float hoverX{-1},hoverY{-1};
    std::wstring error;
};
EditorState form;
constexpr float editorWidth=382;
float formHeight(){
    float h=294+(form.repeat==Repeat::weekly?42.f:0.f)+(form.error.empty()?0.f:30.f);
    if(form.panel==1)h+=260;
    if(form.panel==2)h+=190;
    return h;
}
float formScale(){return float(form.dpi)/96;}
void formResize(HWND w){
    RECT r{};GetWindowRect(w,&r);
    MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m);
    int h=int(formHeight()*formScale()),ww=int(editorWidth*formScale());
    int y=std::min(int(r.top),std::max(int(m.rcWork.top),int(m.rcWork.bottom)-h));
    SetWindowPos(w,nullptr,r.left,y,ww,h,SWP_NOZORDER|SWP_NOACTIVATE);
    InvalidateRect(w,nullptr,FALSE);
}
void formSave(HWND w){
    int n=GetWindowTextLengthW(form.name);
    std::wstring title(std::size_t(n)+1,L'\0');GetWindowTextW(form.name,title.data(),n+1);title.resize(std::size_t(n));
    auto first=title.find_first_not_of(L" \t\r\n"),last=title.find_last_not_of(L" \t\r\n");
    if(first==std::wstring::npos||(form.repeat==Repeat::weekly&&!form.weekdays)){
        form.error=tr(L"Enter a name and a valid recurrence.",L"Введите название и корректное повторение.");formResize(w);return;
    }
    Event e{editing?editing->id:0,utf8(title.substr(first,last-first+1)),form.date,form.repeat,form.repeat==Repeat::weekly?form.weekdays:0};
    {Store db(database);if(editing)db.edit(e,std::max(today(),editorDate));else db.add(e);}
    DestroyWindow(w);refresh();
}
const wchar_t* repeatLabel(Repeat r){
    switch(r){
        case Repeat::once:return tr(L"Do not repeat",L"Не повторять");
        case Repeat::daily:return tr(L"Daily",L"Ежедневно");
        case Repeat::weekly:return tr(L"Weekly",L"Еженедельно");
        case Repeat::monthly:return tr(L"Monthly",L"Ежемесячно");
        case Repeat::yearly:return tr(L"Yearly",L"Ежегодно");
        case Repeat::until_done:return tr(L"Until completed",L"До выполнения");
    }return L"";
}
void drawEditor(HWND w){
    if(!form.target){
        graphics();RECT r{};GetClientRect(w,&r);if(r.right<=0||r.bottom<=0)return;
        require(factory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(),float(form.dpi),float(form.dpi)),
            D2D1::HwndRenderTargetProperties(w,D2D1::SizeU(UINT(r.right),UINT(r.bottom))),form.target.GetAddressOf()));
    }
    auto rt=form.target.Get();rt->BeginDraw();rt->Clear(color(0x1f1f1f,0xf4f4f4));
    Paint p(rt);form.actions.clear();float right=editorWidth-16;
    auto hit=[&](D2D1_RECT_F r,std::function<void()> action){form.actions.push_back({r,std::move(action)});};
    auto control=[&](D2D1_RECT_F r,const std::wstring& label,std::function<void()> action,bool solid=false,bool selected=false,bool center=true){
        bool hovered=inside(form.hoverX,form.hoverY,r);
        if(hovered||solid||selected)p.fill(r,selected?selectedColor():hovered?surface():color(0x1f1f1f,0xf4f4f4),5);
        if(solid&&!selected)p.border(r,lineColor(),5);
        auto text=r;if(!center)text.left+=9;
        p.text(label,text,16,fg(),false,center);hit(r,std::move(action));
    };
    p.fill(D2D1::RectF(0,0,editorWidth,28),color(0x171717,0xe8e8e8));
    p.text(editing?tr(L"Edit event",L"Редактировать событие"):tr(L"Create event",L"Создать событие"),D2D1::RectF(10,0,right-32,28),15,fg());
    auto close=D2D1::RectF(editorWidth-44,0,editorWidth,28);
    if(inside(form.hoverX,form.hoverY,close))p.fill(close,D2D1::ColorF(0xb73535));
    auto cross=inside(form.hoverX,form.hoverY,close)?D2D1::ColorF(0xffffff):fg();
    p.line(editorWidth-27,9,editorWidth-17,19,cross,1.3f);p.line(editorWidth-17,9,editorWidth-27,19,cross,1.3f);hit(close,[w]{DestroyWindow(w);});
    p.text(tr(L"Name",L"Название"),D2D1::RectF(16,43,right,65),14,muted());
    p.border(D2D1::RectF(16,71,right,102),lineColor(),5);
    float y=110;
    p.text(tr(L"Date",L"Дата"),D2D1::RectF(16,y,right,y+24),14,muted());y+=27;
    auto label=wide(date_string(form.date));
    if(ru)label=label.substr(8,2)+L"."+label.substr(5,2)+L"."+label.substr(0,4);
    auto dateButton=D2D1::RectF(16,y,right,y+32);
    control(dateButton,label,[w]{form.panel=form.panel==1?0:1;form.browse=monthStart(form.date);formResize(w);},true,false,false);
    float cx=right-17,cy=y+16;
    p.border(D2D1::RectF(cx-6,cy-6,cx+6,cy+6),fg(),1);p.line(cx-6,cy-2,cx+6,cy-2,fg());
    y+=39;
    if(form.panel==1){
        float topY=y;auto yr=std::chrono::year_month_day{form.browse}.year();
        p.fill(D2D1::RectF(16,y,right,y+251),color(0x1f1f1f,0xf4f4f4),5);
        p.border(D2D1::RectF(16,y,right,y+251),lineColor(),5);
        control(D2D1::RectF(20,y+4,48,y+34),L"‹",[w]{form.browse=shiftMonth(form.browse,-1);InvalidateRect(w,nullptr,FALSE);});
        p.text(monthLabel(form.browse,false),D2D1::RectF(49,y+4,195,y+34),16,fg(),false,true);
        control(D2D1::RectF(196,y+4,224,y+34),L"›",[w]{form.browse=shiftMonth(form.browse,1);InvalidateRect(w,nullptr,FALSE);});
        control(D2D1::RectF(231,y+4,257,y+34),L"‹",[w]{form.browse=shiftMonth(form.browse,-12);InvalidateRect(w,nullptr,FALSE);});
        p.text(std::to_wstring(int(yr)),D2D1::RectF(257,y+4,right-31,y+34),16,fg(),false,true);
        control(D2D1::RectF(right-30,y+4,right-3,y+34),L"›",[w]{form.browse=shiftMonth(form.browse,12);InvalidateRect(w,nullptr,FALSE);});
        float cw=(right-24)/7;auto first=weekStart(form.browse);
        for(int i=0;i<7;++i)p.text(dayShort(firstWeekday+i),D2D1::RectF(20+i*cw,y+38,20+(i+1)*cw,y+60),13,muted(),false,true);
        for(int i=0;i<42;++i){
            auto d=first+std::chrono::days{i};float x=20+(i%7)*cw,yy=y+62+(i/7)*30;
            auto r=D2D1::RectF(x,yy,x+cw-2,yy+28);bool current=std::chrono::year_month_day{d}.month()==std::chrono::year_month_day{form.browse}.month();
            if(d==form.date||inside(form.hoverX,form.hoverY,r))p.fill(r,selectedColor(),4);
            p.text(std::to_wstring(unsigned(std::chrono::year_month_day{d}.day())),r,15,current?fg():muted(),false,true);
            hit(r,[w,d]{form.date=d;form.panel=0;if(form.repeat!=Repeat::weekly)form.weekdays=weekday_bit(d);formResize(w);});
        }
        y=topY+260;
    }
    p.text(tr(L"Repeat",L"Повторение"),D2D1::RectF(16,y,right,y+24),14,muted());y+=27;
    control(D2D1::RectF(16,y,right,y+32),repeatLabel(form.repeat),[w]{form.panel=form.panel==2?0:2;formResize(w);},true,false,false);
    chevron(p,right-17,y+16,form.panel==2,muted());y+=40;
    if(form.panel==2){
        auto panel=D2D1::RectF(16,y-3,right,y+187);p.fill(panel,color(0x1f1f1f,0xf4f4f4),5);p.border(panel,lineColor(),5);
        for(int i=0;i<6;++i){
            auto r=static_cast<Repeat>(i);
            control(D2D1::RectF(20,y,right-4,y+29),repeatLabel(r),[w,r]{form.repeat=r;form.panel=0;formResize(w);},false,form.repeat==r,false);y+=30;
        }y+=10;
    }
    if(form.repeat==Repeat::weekly){
        for(int i=0;i<7;++i){float x=16+i*50.f;auto mark=D2D1::RectF(x,y,x+21,y+21);
            if(inside(form.hoverX,form.hoverY,mark))p.fill(mark,surface(),4);
            p.border(mark,accent(),3);
            if(form.weekdays&(1u<<i)){p.line(x+5,y+5,x+16,y+16,fg(),1.5f);p.line(x+16,y+5,x+5,y+16,fg(),1.5f);}
            p.text(dayShort(i),D2D1::RectF(x+24,y,x+49,y+21),13,fg());
            hit(D2D1::RectF(x,y,x+49,y+21),[w,i]{form.weekdays^=1u<<i;InvalidateRect(w,nullptr,FALSE);});
        }y+=42;
    }
    if(!form.error.empty()){p.text(form.error,D2D1::RectF(16,y,right,y+25),13,fg());y+=30;}
    control(D2D1::RectF(right-170,y,right-86,y+32),tr(L"Cancel",L"Отмена"),[w]{DestroyWindow(w);});
    control(D2D1::RectF(right-80,y,right,y+32),editing?tr(L"Apply",L"Применить"):tr(L"Create",L"Создать"),[w]{formSave(w);},false,true);
    auto hr=rt->EndDraw();if(hr==D2DERR_RECREATE_TARGET)form.target.Reset();else require(hr);
}
LRESULT CALLBACK editorProc(HWND w,UINT message,WPARAM wp,LPARAM lp){
    try{
        switch(message){
        case WM_CREATE:{
            form.dpi=GetDpiForWindow(w);if(!form.dpi)form.dpi=96;auto sc=formScale();
            form.font=CreateFontW(-int(16*sc),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            form.name=CreateWindowExW(0,L"EDIT",editing?wide(editing->name).c_str():L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,
                int(25*sc),int(76*sc),int((editorWidth-50)*sc),int(22*sc),w,nullptr,instance,nullptr);
            if(!form.name)return -1;
            installEditShortcuts(form.name);
            SendMessageW(form.name,WM_SETFONT,reinterpret_cast<WPARAM>(form.font),TRUE);SendMessageW(form.name,EM_SETLIMITTEXT,1000,0);
            SetFocus(form.name);return 0;
        }
        case WM_PAINT:{PAINTSTRUCT ps{};BeginPaint(w,&ps);try{drawEditor(w);}catch(...){++renderFailures;form.target.Reset();}EndPaint(w,&ps);return 0;}
        case WM_ERASEBKGND:return 1;
        case WM_DPICHANGED:{form.dpi=HIWORD(wp);form.target.Reset();auto old=form.font;auto sc=formScale();form.font=CreateFontW(-int(16*sc),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");SendMessageW(form.name,WM_SETFONT,reinterpret_cast<WPARAM>(form.font),TRUE);if(old)DeleteObject(old);SetWindowPos(form.name,nullptr,int(25*sc),int(76*sc),int((editorWidth-50)*sc),int(22*sc),SWP_NOZORDER|SWP_NOACTIVATE);auto r=reinterpret_cast<RECT*>(lp);SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);formResize(w);return 0;}
        case WM_SIZE:if(form.target&&LOWORD(lp)&&HIWORD(lp)&&FAILED(form.target->Resize(D2D1::SizeU(LOWORD(lp),HIWORD(lp)))))form.target.Reset();InvalidateRect(w,nullptr,FALSE);return 0;
        case WM_MOUSEMOVE:{form.hoverX=GET_X_LPARAM(lp)/formScale();form.hoverY=GET_Y_LPARAM(lp)/formScale();TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);InvalidateRect(w,nullptr,FALSE);return 0;}
        case WM_MOUSELEAVE:form.hoverX=form.hoverY=-1;InvalidateRect(w,nullptr,FALSE);return 0;
        case WM_LBUTTONUP:{
            float x=GET_X_LPARAM(lp)/formScale(),y=GET_Y_LPARAM(lp)/formScale();
            for(auto i=form.actions.rbegin();i!=form.actions.rend();++i)if(inside(x,y,i->rect)){auto action=i->run;action();break;}
            if(IsWindow(w))InvalidateRect(w,nullptr,FALSE);return 0;
        }
        case WM_NCHITTEST:{POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&p);if(p.y<28*formScale()&&p.x<(editorWidth-44)*formScale())return HTCAPTION;return HTCLIENT;}
        case WM_CTLCOLOREDIT:{
            auto dc=reinterpret_cast<HDC>(wp);auto bg=light?RGB(244,244,244):RGB(31,31,31);
            SetTextColor(dc,light?RGB(37,37,37):RGB(238,238,238));SetBkColor(dc,bg);SetDCBrushColor(dc,bg);return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
        }
        case WM_CLOSE:DestroyWindow(w);return 0;
        case WM_DESTROY:{
            HWND owner=form.owner;form.target.Reset();if(form.font)DeleteObject(form.font);form=EditorState{};editor=nullptr;editing.reset();
            if(owner&&IsWindow(owner)){EnableWindow(owner,TRUE);SetForegroundWindow(owner);}releaseGraphics();return 0;
        }
        }
    }catch(...){if(message==WM_CREATE)return -1;form.error=tr(L"Could not save event.",L"Не удалось сохранить событие.");formResize(w);return 0;}
    return DefWindowProcW(w,message,wp,lp);
}
void createEvent(View& v,Date date,std::optional<Event> event,std::optional<D2D1_RECT_F> location){
    if(editor){SetForegroundWindow(editor);return;}
    editing=std::move(event);editorDate=date;form=EditorState{};form.owner=v.window;form.date=editing?editing->start:date;
    form.repeat=editing?editing->repeat:Repeat::once;form.weekdays=editing&&editing->repeat==Repeat::weekly?editing->weekdays:weekday_bit(form.date);
    form.dpi=v.dpi;
    auto anchor=location.value_or(addRect(v));POINT pos{LONG(anchor.right*scale(v)),LONG((anchor.bottom+28)*scale(v)+5)};ClientToScreen(v.window,&pos);
    int ww=int(editorWidth*formScale()),h=int(formHeight()*formScale());
    MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromWindow(v.window,MONITOR_DEFAULTTONEAREST),&m);
    int x=std::clamp(int(pos.x)-ww,int(m.rcWork.left),std::max(int(m.rcWork.left),int(m.rcWork.right)-ww));
    int y=std::clamp(int(pos.y),int(m.rcWork.top),std::max(int(m.rcWork.top),int(m.rcWork.bottom)-h));
    editor=CreateWindowExW(WS_EX_TOOLWINDOW,editorClass,L"顺序 Tasks",WS_POPUP|WS_CLIPCHILDREN,x,y,ww,h,v.window,nullptr,instance,nullptr);
    if(editor){DWORD corner=2;DwmSetWindowAttribute(editor,33,&corner,sizeof(corner));applyWindowBrand(editor);EnableWindow(v.window,FALSE);ShowWindow(editor,SW_SHOW);SetFocus(form.name);}
    else error(v.window);
}
