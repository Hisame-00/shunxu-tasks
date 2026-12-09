// Theme-matched short-lived menus and modal confirmations.
struct PopupState {
    HWND window{};
    bool menu{},finished{};
    int answer{},hover{-1},pressed{-3};
    UINT dpi=96;
    std::wstring message;
    std::vector<std::pair<int,std::wstring>> entries;
    ComPtr<ID2D1HwndRenderTarget> target;
    FrostImage frost;ComPtr<ID2D1Bitmap> frostTexture;
    float width{},height{};
};
D2D1_RECT_F popupButton(const PopupState& s,std::size_t i){
    if(s.menu)return D2D1::RectF(5,5+float(i)*34,s.width-5,37+float(i)*34);
    float right=s.width-16-float(s.entries.size()-i-1)*110;
    return D2D1::RectF(right-102,s.height-48,right,s.height-16);
}
void popupPaint(PopupState& s){
    if(!s.target){
        graphics();RECT r{};GetClientRect(s.window,&r);
        require(factory->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(),float(s.dpi),float(s.dpi)),
            D2D1::HwndRenderTargetProperties(s.window,D2D1::SizeU(UINT(r.right),UINT(r.bottom))),s.target.GetAddressOf()));
    }
    auto rt=s.target.Get();rt->BeginDraw();rt->Clear(color(0x1f1f1f,0xf4f4f4));Paint p(rt);paintPopupGlass(p,s.frostTexture,s.frost,s.width,s.height);
    p.border(D2D1::RectF(.5f,.5f,s.width-.5f,s.height-.5f),lineColor(),5);
    if(!s.menu){
        p.fill(D2D1::RectF(0,0,s.width,28),light?D2D1::ColorF(1,1,1,.26f):D2D1::ColorF(0,0,0,.22f));
        p.text(L"顺序 Tasks",D2D1::RectF(10,0,s.width-45,28),15,fg());
        auto r=D2D1::RectF(s.width-44,0,s.width,28);
        if(s.hover==-2)p.fill(r,D2D1::ColorF(0xb73535));
        auto c=s.hover==-2?D2D1::ColorF(0xffffff):fg();
        p.line(s.width-27,9,s.width-17,19,c,1.3f);p.line(s.width-17,9,s.width-27,19,c,1.3f);
        ComPtr<IDWriteTextFormat> fmt;require(writing->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,16,ru?L"ru-RU":L"en-US",fmt.GetAddressOf()));
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        p.brush->SetColor(fg());rt->DrawText(s.message.data(),UINT32(s.message.size()),fmt.Get(),D2D1::RectF(16,40,s.width-16,s.height-62),p.brush.Get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    for(std::size_t i=0;i<s.entries.size();++i){
        auto r=popupButton(s,i);
        if(int(i)==s.hover||!s.menu)p.fill(r,int(i)==s.hover?selectedColor():surface(),5);
        if(!s.menu)p.border(r,lineColor(),5);
        if(s.menu)r.left+=10;
        float font=16;if(!s.menu){float width=p.textWidth(s.entries[i].second,font);if(width>r.right-r.left-12)font=std::max(11.f,font*(r.right-r.left-12)/width);}
        p.text(s.entries[i].second,r,font,fg(),false,!s.menu);
    }
    auto hr=rt->EndDraw();if(hr==D2DERR_RECREATE_TARGET){s.frostTexture.Reset();s.target.Reset();}else require(hr);
}
LRESULT CALLBACK popupProc(HWND w,UINT message,WPARAM wp,LPARAM lp){
    if(message==WM_NCCREATE){
        auto state=static_cast<PopupState*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        state->window=w;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(state));return TRUE;
    }
    auto s=reinterpret_cast<PopupState*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(!s)return DefWindowProcW(w,message,wp,lp);
    switch(message){
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{PAINTSTRUCT ps{};BeginPaint(w,&ps);try{popupPaint(*s);}catch(...){++renderFailures;s->frostTexture.Reset();s->target.Reset();}EndPaint(w,&ps);return 0;}
        case WM_MOUSEMOVE:{
            float x=GET_X_LPARAM(lp)*96.f/s->dpi,y=GET_Y_LPARAM(lp)*96.f/s->dpi;
            int next=-1;if(!s->menu&&x>=s->width-44&&y<28)next=-2;
            for(std::size_t i=0;i<s->entries.size();++i)if(inside(x,y,popupButton(*s,i)))next=int(i);
            if(next!=s->hover){s->hover=next;InvalidateRect(w,nullptr,FALSE);}
            TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);return 0;
        }
        case WM_MOUSELEAVE:s->hover=-1;InvalidateRect(w,nullptr,FALSE);return 0;
        case WM_LBUTTONDBLCLK:
        case WM_LBUTTONDOWN:{
            s->pressed=-3;float x=GET_X_LPARAM(lp)*96.f/s->dpi,y=GET_Y_LPARAM(lp)*96.f/s->dpi;
            if(!s->menu&&x>=s->width-44&&y<28)s->pressed=-2;
            for(std::size_t i=0;i<s->entries.size();++i)if(inside(x,y,popupButton(*s,i)))s->pressed=int(i);
            return 0;
        }
        case WM_LBUTTONUP:{
            float x=GET_X_LPARAM(lp)*96.f/s->dpi,y=GET_Y_LPARAM(lp)*96.f/s->dpi;
            int pressed=s->pressed;s->pressed=-3;
            if(pressed==-2&&!s->menu&&x>=s->width-44&&y<28){DestroyWindow(w);return 0;}
            for(std::size_t i=0;i<s->entries.size();++i)if(pressed==int(i)&&inside(x,y,popupButton(*s,i))){s->answer=s->entries[i].first;DestroyWindow(w);return 0;}
            return 0;
        }
        case WM_KEYDOWN:
            if(wp==VK_ESCAPE){DestroyWindow(w);return 0;}
            if(wp==VK_UP||wp==VK_LEFT){s->hover=std::max(0,s->hover-1);InvalidateRect(w,nullptr,FALSE);return 0;}
            if(wp==VK_DOWN||wp==VK_RIGHT){s->hover=std::min(int(s->entries.size())-1,s->hover+1);InvalidateRect(w,nullptr,FALSE);return 0;}
            if(wp==VK_RETURN){if(s->hover>=0)s->answer=s->entries[std::size_t(s->hover)].first;else if(!s->menu&&s->entries.size()==1)s->answer=s->entries.back().first;DestroyWindow(w);return 0;}
            break;
        case WM_ACTIVATE:if(s->menu&&LOWORD(wp)==WA_INACTIVE){DestroyWindow(w);return 0;}break;
        case WM_NCHITTEST:{if(!s->menu){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&p);if(p.y<28.f*s->dpi/96&&p.x<(s->width-44)*s->dpi/96)return HTCAPTION;}return HTCLIENT;}
        case WM_CLOSE:DestroyWindow(w);return 0;
        case WM_NCDESTROY:s->frostTexture.Reset();s->target.Reset();s->finished=true;s->window=nullptr;break;
    }
    return DefWindowProcW(w,message,wp,lp);
}
int runPopup(HWND owner,PopupState& state,POINT point,bool right){
    if(popupActive)return 0;
    state.frost=popupFrost(owner);
    struct Active {Active(){popupActive=true;}~Active(){popupActive=false;}} active;
    static bool registered=false;
    if(!registered){
        WNDCLASSW cls{};cls.hInstance=instance;cls.lpfnWndProc=popupProc;cls.lpszClassName=L"ShunxuStyledPopup";cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        if(!RegisterClassW(&cls))return 0;registered=true;
    }
    state.dpi=owner?GetDpiForWindow(owner):GetDpiForSystem();if(!state.dpi)state.dpi=96;
    int w=int(state.width*state.dpi/96),h=int(state.height*state.dpi/96);
    MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromPoint(point,MONITOR_DEFAULTTONEAREST),&m);
    int x=point.x-(right?w:0),y=point.y;
    if(state.menu&&y+h>m.rcWork.bottom)y-=h;
    x=std::clamp(x,int(m.rcWork.left),std::max(int(m.rcWork.left),int(m.rcWork.right)-w));
    y=std::clamp(y,int(m.rcWork.top),std::max(int(m.rcWork.top),int(m.rcWork.bottom)-h));
    bool disable=!state.menu&&owner&&IsWindowEnabled(owner);
    HWND window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"ShunxuStyledPopup",L"顺序 Tasks",WS_POPUP,x,y,w,h,owner,nullptr,instance,&state);
    if(!window)return 0;
    if(disable)EnableWindow(owner,FALSE);
    DWORD corner=2;DwmSetWindowAttribute(window,33,&corner,sizeof(corner));
    // Native compositor transition when Windows animations are enabled; no blocking animation loop.
    ShowWindow(window,SW_SHOW);SetForegroundWindow(window);SetFocus(window);
    MSG msg{};while(!state.finished){
        int result=GetMessageW(&msg,nullptr,0,0);
        if(result<=0){if(state.window)DestroyWindow(state.window);if(result==0)PostQuitMessage(int(msg.wParam));break;}
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    if(disable&&IsWindow(owner)){EnableWindow(owner,TRUE);SetForegroundWindow(owner);}
    guardAfterPopup(owner);state.target.Reset();releaseGraphics();return state.answer;
}
int themedMenu(HWND owner,POINT point,const std::vector<std::pair<int,std::wstring>>& entries,bool alignRight){
    if(entries.empty())return 0;
    PopupState state;state.menu=true;state.width=200;state.height=10+34.f*entries.size();state.entries=entries;
    return runPopup(owner,state,point,alignRight);
}
int messagePopup(HWND owner,const std::wstring& message,bool question){
    PopupState state;state.width=382;state.height=136;state.message=message;
    // Content-sized confirmation instead of a fixed empty rectangle.
    graphics();ComPtr<IDWriteTextFormat> fmt;require(writing->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,16,ru?L"ru-RU":L"en-US",fmt.GetAddressOf()));
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);ComPtr<IDWriteTextLayout> layout;require(writing->CreateTextLayout(message.data(),UINT32(message.size()),fmt.Get(),350,1000,layout.GetAddressOf()));
    DWRITE_TEXT_METRICS metrics{};require(layout->GetMetrics(&metrics));state.height=std::max(120.f,40+metrics.height+16+32+16);
    if(question)state.entries={{0,tr(L"Cancel",L"Отмена")},{1,tr(L"Confirm",L"Подтвердить")}};
    else state.entries={{1,L"OK"}};
    RECT r{};if(!owner||!GetWindowRect(owner,&r))SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
    UINT dpi=owner?GetDpiForWindow(owner):GetDpiForSystem();if(!dpi)dpi=96;
    POINT p{(r.left+r.right-int(state.width*dpi/96))/2,(r.top+r.bottom-int(state.height*dpi/96))/2};
    return runPopup(owner,state,p,false);
}
void info(HWND owner,const std::wstring& message){try{messagePopup(owner,message,false);}catch(...){MessageBoxW(owner,message.c_str(),L"顺序 Tasks",MB_OK);}}
bool confirm(HWND owner,const std::wstring& message){return messagePopup(owner,message,true)==1;}

// Three explicit choices, close/Escape defaults to staying in Settings.
SettingsDecision askUnsavedSettings(HWND owner){
    PopupState state;state.width=420;state.height=148;
    state.message=tr(L"You have unsaved settings. Save changes before leaving?",L"Есть несохранённые настройки. Сохранить изменения перед выходом?");
    state.entries={{0,tr(L"Cancel",L"Отмена")},{2,tr(L"Discard",L"Не сохранять")},{1,tr(L"Save",L"Сохранить")}};
    RECT r{};if(!owner||!GetWindowRect(owner,&r))SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
    UINT dpi=owner?GetDpiForWindow(owner):GetDpiForSystem();if(!dpi)dpi=96;
    POINT pos{(r.left+r.right-int(state.width*dpi/96))/2,(r.top+r.bottom-int(state.height*dpi/96))/2};
    auto result=runPopup(owner,state,pos,false);
    return result==1?SettingsDecision::save:result==2?SettingsDecision::discard:SettingsDecision::cancel;
}
