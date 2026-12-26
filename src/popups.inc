// Theme-matched short-lived menus and modal confirmations.
struct PopupState {
  HWND window{}, owner{};
  bool menu{}, finished{}, wheel{}, trayMenu{};
  int first{}, selected{-1}, wheelRemainder{};
  bool scrollDrag{};
  int answer{}, hover{-1}, pressed{-3};
  UINT dpi = 96;
  std::wstring message;
  std::vector<std::pair<int, std::wstring>> entries;
  ComPtr<ID2D1HwndRenderTarget> target;
  float width{}, height{};
};
int popupEnd(const PopupState &s){
  return s.wheel ? std::min(int(s.entries.size()),s.first+5):int(s.entries.size());
}
D2D1_RECT_F popupButton(const PopupState &s, std::size_t i) {
  if (s.wheel)
    return D2D1::RectF(6,6+float(int(i)-s.first)*38,s.width-11,42+float(int(i)-s.first)*38);
  if (s.menu)
    return D2D1::RectF(5, 5 + float(i) * 34, s.width - 5, 37 + float(i) * 34);
  float right = s.width - 16 - float(s.entries.size() - i - 1) * 110;
  return D2D1::RectF(right - 102, s.height - 48, right, s.height - 16);
}
void popupPaint(PopupState &s) {
  if (!s.target) {
    graphics();
    RECT r{};
    GetClientRect(s.window, &r);
    require(factory->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                     D2D1::PixelFormat(), float(s.dpi),
                                     float(s.dpi)),
        D2D1::HwndRenderTargetProperties(
            s.window, D2D1::SizeU(UINT(r.right), UINT(r.bottom))),
        s.target.GetAddressOf()));
  }
  auto rt = s.target.Get();
  rt->BeginDraw();
  rt->Clear(color(0x1f1f1f, 0xf4f4f4));
  Paint p(rt);
  if (!s.menu) {
    p.fill(D2D1::RectF(0, 0, s.width, 28),
           light ? D2D1::ColorF(1, 1, 1, .26f) : D2D1::ColorF(0, 0, 0, .22f));
    p.text(L"顺序 Tasks", D2D1::RectF(10, 0, s.width - 45, 28), 15, fg());
    auto r = D2D1::RectF(s.width - 44, 0, s.width, 28);
    if (s.hover == -2)
      p.fill(r, D2D1::ColorF(0xb73535));
    auto c = s.hover == -2 ? D2D1::ColorF(0xffffff) : fg();
    p.line(s.width - 27, 9, s.width - 17, 19, c, 1.3f);
    p.line(s.width - 17, 9, s.width - 27, 19, c, 1.3f);
    ComPtr<IDWriteTextFormat> fmt;
    require(writing->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 16,
        ru ? L"ru-RU" : L"en-US", fmt.GetAddressOf()));
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    p.brush->SetColor(fg());
    rt->DrawText(s.message.data(), UINT32(s.message.size()), fmt.Get(),
                 D2D1::RectF(16, 40, s.width - 16, s.height - 62),
                 p.brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
  }
  if(s.menu)p.border(D2D1::RectF(.5f,.5f,s.width-.5f,s.height-.5f),lineColor(),7);
  for (int i=s.first;i<popupEnd(s);++i) {
    auto r=popupButton(s,std::size_t(i));
    bool active=s.wheel&&i==s.selected, hovered=i==s.hover;
    if(active||hovered||!s.menu)
      p.fill(r,hovered?hoverColor():active?selectedColor():surface(),6);
    if(active)p.border(r,accent(),6);
    if(!s.menu)p.border(r,lineColor(),5);
    float font=s.wheel?19.f:16.f;
    if(s.trayMenu){
      float cx=r.left+15,cy=(r.top+r.bottom)/2;
      if(i==0){p.border(D2D1::RectF(cx-6,cy-5,cx+6,cy+5),fg(),2,1.3f);p.line(cx-6,cy-2,cx+6,cy-2,fg(),1.1f);}
      else {p.line(cx-5,cy-6,cx-5,cy+6,fg(),1.3f);p.line(cx-5,cy-6,cx,cy-6,fg(),1.3f);p.line(cx-5,cy+6,cx,cy+6,fg(),1.3f);p.line(cx-1,cy,cx+7,cy,fg(),1.3f);p.line(cx+3,cy-4,cx+7,cy,fg(),1.3f);p.line(cx+7,cy,cx+3,cy+4,fg(),1.3f);}
      r.left+=31;
    }else if(s.menu&&!s.wheel)r.left+=10;
    if(!s.menu){
      float width=p.textWidth(s.entries[std::size_t(i)].second,font);
      if(width>r.right-r.left-12)font=std::max(11.f,font*(r.right-r.left-12)/width);
    }
    p.text(s.entries[std::size_t(i)].second,r,font,active?accent():fg(),active,s.wheel||!s.menu);
  }
  if(s.wheel&&s.entries.size()>5){
    float track=s.height-12,thumb=std::max(12.f,track*5.f/float(s.entries.size()));
    float yy=6+(track-thumb)*float(s.first)/float(s.entries.size()-5);
    p.fill(D2D1::RectF(s.width-6,yy,s.width-3,yy+thumb),muted(),1.5f);
  }
  auto hr = rt->EndDraw();
  if (hr == D2DERR_RECREATE_TARGET) {
    s.target.Reset();
  } else
    require(hr);
}
void popupScrollTo(PopupState &s,float y){
  float track=s.height-12,thumb=std::max(12.f,track*5.f/float(s.entries.size()));
  s.first=std::clamp(int(std::round((y-6-thumb/2)*float(s.entries.size()-5)/std::max(1.f,track-thumb))),0,int(s.entries.size())-5);
  s.hover=-1;s.pressed=-3;InvalidateRect(s.window,nullptr,FALSE);
}
LRESULT CALLBACK popupProc(HWND w, UINT message, WPARAM wp, LPARAM lp) {
  if (message == WM_NCCREATE) {
    auto state = static_cast<PopupState *>(
        reinterpret_cast<CREATESTRUCTW *>(lp)->lpCreateParams);
    state->window = w;
    SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
    return TRUE;
  }
  auto s = reinterpret_cast<PopupState *>(GetWindowLongPtrW(w, GWLP_USERDATA));
  if (!s)
    return DefWindowProcW(w, message, wp, lp);
  switch (message) {
  case WM_ERASEBKGND:
    return 1;
  case WM_MOVE:
    InvalidateRect(w, nullptr, FALSE);
    return 0;
  case WM_PAINT: {
    PAINTSTRUCT ps{};
    BeginPaint(w, &ps);
    try {
      popupPaint(*s);
    } catch (...) {
      ++renderFailures;
      s->target.Reset();
    }
    EndPaint(w, &ps);
    return 0;
  }
  case WM_MOUSEMOVE: {
    float x = GET_X_LPARAM(lp) * 96.f / s->dpi,
          y = GET_Y_LPARAM(lp) * 96.f / s->dpi;
    if(s->scrollDrag){popupScrollTo(*s,y);return 0;}
    int next = -1;
    if (!s->menu && x >= s->width - 44 && y < 28)
      next = -2;
    for (int i=s->first;i<popupEnd(*s);++i)
      if (inside(x, y, popupButton(*s, std::size_t(i))))
        next = int(i);
    if (next != s->hover) {
      s->hover = next;
      InvalidateRect(w, nullptr, FALSE);
    }
    TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, w, 0};
    TrackMouseEvent(&t);
    return 0;
  }
  case WM_MOUSELEAVE:
    s->hover = -1;
    InvalidateRect(w, nullptr, FALSE);
    return 0;
  case WM_LBUTTONDBLCLK:
  case WM_LBUTTONDOWN: {
    s->pressed = -3;
    float x = GET_X_LPARAM(lp) * 96.f / s->dpi,
          y = GET_Y_LPARAM(lp) * 96.f / s->dpi;
    if(s->wheel&&s->entries.size()>5&&x>=s->width-11){s->scrollDrag=true;SetCapture(w);popupScrollTo(*s,y);return 0;}
    if (!s->menu && x >= s->width - 44 && y < 28)
      s->pressed = -2;
    for (int i=s->first;i<popupEnd(*s);++i)
      if (inside(x, y, popupButton(*s, std::size_t(i))))
        s->pressed = int(i);
    return 0;
  }
  case WM_CAPTURECHANGED:
    s->scrollDrag=false;break;
  case WM_LBUTTONUP: {
    if(s->scrollDrag){s->scrollDrag=false;ReleaseCapture();return 0;}
    float x = GET_X_LPARAM(lp) * 96.f / s->dpi,
          y = GET_Y_LPARAM(lp) * 96.f / s->dpi;
    int pressed = s->pressed;
    s->pressed = -3;
    if (pressed == -2 && !s->menu && x >= s->width - 44 && y < 28) {
      DestroyWindow(w);
      return 0;
    }
    for (int i=s->first;i<popupEnd(*s);++i)
      if (pressed == int(i) && inside(x, y, popupButton(*s, std::size_t(i)))) {
        s->answer = s->entries[std::size_t(i)].first;
        DestroyWindow(w);
        return 0;
      }
    return 0;
  }
  case WM_MOUSEWHEEL:
    if(s->wheel){
      s->wheelRemainder+=GET_WHEEL_DELTA_WPARAM(wp);
      int steps=s->wheelRemainder/WHEEL_DELTA;
      s->wheelRemainder%=WHEEL_DELTA;
      s->first=std::clamp(s->first-steps,0,std::max(0,int(s->entries.size())-5));
      s->hover=-1;s->pressed=-3;
      POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&point);
      for(int i=s->first;i<popupEnd(*s);++i)
        if(inside(point.x*96.f/s->dpi,point.y*96.f/s->dpi,popupButton(*s,std::size_t(i))))s->hover=i;
      InvalidateRect(w,nullptr,FALSE);return 0;
    }
    break;
  case WM_KEYDOWN:
    if (wp == VK_ESCAPE) {
      DestroyWindow(w);
      return 0;
    }
    if(wp==VK_UP||wp==VK_LEFT||wp==VK_DOWN||wp==VK_RIGHT||wp==VK_PRIOR||wp==VK_NEXT||wp==VK_HOME||wp==VK_END){
      int next=s->hover>=0?s->hover:(s->wheel?s->selected:0);
      if(wp==VK_HOME)next=0;
      else if(wp==VK_END)next=int(s->entries.size())-1;
      else next+=(wp==VK_UP||wp==VK_LEFT?-1:wp==VK_PRIOR?-5:wp==VK_NEXT?5:1);
      s->hover=std::clamp(next,0,int(s->entries.size())-1);
      if(s->wheel){
        if(s->hover<s->first)s->first=s->hover;
        if(s->hover>=s->first+5)s->first=s->hover-4;
      }
      InvalidateRect(w,nullptr,FALSE);return 0;
    }
    if (wp == VK_RETURN) {
      int index=s->hover>=0?s->hover:(s->wheel?s->selected:-1);
      if(index>=0)s->answer=s->entries[std::size_t(index)].first;
      else if(!s->menu&&s->entries.size()==1)s->answer=s->entries.back().first;
      DestroyWindow(w);return 0;
    }
    break;
  case WM_ACTIVATE:
    if (s->menu && LOWORD(wp) == WA_INACTIVE) {
      DestroyWindow(w);
      return 0;
    }
    break;
  case WM_NCHITTEST: {
    if (!s->menu) {
      POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      ScreenToClient(w, &p);
      if (p.y < 28.f * s->dpi / 96 && p.x < (s->width - 44) * s->dpi / 96)
        return HTCAPTION;
    }
    return HTCLIENT;
  }
  case WM_CLOSE:
    DestroyWindow(w);
    return 0;
  case WM_NCDESTROY:
    s->target.Reset();
    s->finished = true;
    s->window = nullptr;
    break;
  }
  return DefWindowProcW(w, message, wp, lp);
}
int runPopup(HWND owner, PopupState &state, POINT point, bool right) {
  if (popupActive)
    return 0;
  state.owner = owner;
  struct Active {
    Active() { popupActive = true; }
    ~Active() { popupActive = false; }
  } active;
  static bool registered = false;
  if (!registered) {
    WNDCLASSW cls{};
    cls.hInstance = instance;
    cls.lpfnWndProc = popupProc;
    cls.lpszClassName = L"ShunxuStyledPopup";
    cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&cls))
      return 0;
    registered = true;
  }
  state.dpi = owner ? GetDpiForWindow(owner) : GetDpiForSystem();
  if (!state.dpi)
    state.dpi = 96;
  int w = int(state.width * state.dpi / 96),
      h = int(state.height * state.dpi / 96);
  MONITORINFO m{};m.cbSize=sizeof(m);
  GetMonitorInfoW(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST), &m);
  int x = point.x - (state.wheel ? w/2 : right ? w : 0), y = point.y;
  if(state.wheel)y+=10;
  if (state.menu && y + h > m.rcWork.bottom)
    y -= h;
  x = std::clamp(x, int(m.rcWork.left),
                 std::max(int(m.rcWork.left), int(m.rcWork.right) - w));
  y = std::clamp(y, int(m.rcWork.top),
                 std::max(int(m.rcWork.top), int(m.rcWork.bottom) - h));
  bool disable = !state.menu && owner && IsWindowEnabled(owner);
  HWND window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                                L"ShunxuStyledPopup", L"顺序 Tasks", WS_POPUP,
                                x, y, w, h, owner, nullptr, instance, &state);
  if (!window)
    return 0;
  if (disable)
    EnableWindow(owner, FALSE);
  if(state.menu){int radius=MulDiv(14,int(state.dpi),96);auto region=CreateRoundRectRgn(0,0,w+1,h+1,radius,radius);if(region&&!SetWindowRgn(window,region,TRUE))DeleteObject(region);}
  DWORD corner = 2;
  DwmSetWindowAttribute(window, 33, &corner, sizeof(corner));
  // Native compositor transition when Windows animations are enabled; no
  // blocking animation loop.
  ShowWindow(window, SW_SHOW);
  SetForegroundWindow(window);
  SetFocus(window);
  MSG msg{};
  while (!state.finished) {
    int result = GetMessageW(&msg, nullptr, 0, 0);
    if (result <= 0) {
      if (state.window)
        DestroyWindow(state.window);
      if (result == 0)
        PostQuitMessage(int(msg.wParam));
      break;
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (disable && IsWindow(owner)) {
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
  }
  guardAfterPopup(owner);
  state.target.Reset();
  releaseGraphics();
  return state.answer;
}
int themedMenu(HWND owner, POINT point,
               const std::vector<std::pair<int, std::wstring>> &entries,
               bool alignRight) {
  if (entries.empty())
    return 0;
  PopupState state;
  state.menu = true;
  state.width = 200;
  state.height = 10 + 34.f * entries.size();
  state.entries = entries;
  return runPopup(owner, state, point, alignRight);
}
int chooseNumber(HWND owner,int first,int last,int current,const std::function<std::wstring(int)> &label){
  PopupState state;state.menu=true;state.wheel=true;state.width=last-first>20?154.f:192.f;
  state.height=202;state.selected=std::clamp(current-first,0,last-first);
  state.first=std::clamp(state.selected-2,0,std::max(0,last-first-4));
  for(int n=first;n<=last;++n)state.entries.emplace_back(n,label(n));
  POINT point{};GetCursorPos(&point);
  return runPopup(owner,state,point,false);
}
int styledTrayMenu(HWND owner,POINT point){
  PopupState state;state.menu=true;state.trayMenu=true;state.width=170;state.height=78;
  state.entries={{1,tr(L"Open",L"Открыть")},{2,tr(L"Exit",L"Выход")}};
  return runPopup(owner,state,point,true);
}
int messagePopup(HWND owner, const std::wstring &message, bool question) {
  PopupState state;
  state.width = 382;
  state.height = 136;
  state.message = message;
  // Content-sized confirmation instead of a fixed empty rectangle.
  graphics();
  ComPtr<IDWriteTextFormat> fmt;
  require(writing->CreateTextFormat(
      L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
      DWRITE_FONT_STRETCH_NORMAL, 16, ru ? L"ru-RU" : L"en-US",
      fmt.GetAddressOf()));
  fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
  ComPtr<IDWriteTextLayout> layout;
  require(writing->CreateTextLayout(message.data(), UINT32(message.size()),
                                    fmt.Get(), 350, 1000,
                                    layout.GetAddressOf()));
  DWRITE_TEXT_METRICS metrics{};
  require(layout->GetMetrics(&metrics));
  state.height = std::max(120.f, 40 + metrics.height + 16 + 32 + 16);
  if (question)
    state.entries = {{0, tr(L"Cancel", L"Отмена")},
                     {1, tr(L"Confirm", L"Подтвердить")}};
  else
    state.entries = {{1, L"OK"}};
  RECT r{};
  if (!owner || !GetWindowRect(owner, &r))
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
  UINT dpi = owner ? GetDpiForWindow(owner) : GetDpiForSystem();
  if (!dpi)
    dpi = 96;
  POINT p{(r.left + r.right - int(state.width * dpi / 96)) / 2,
          (r.top + r.bottom - int(state.height * dpi / 96)) / 2};
  return runPopup(owner, state, p, false);
}
void info(HWND owner, const std::wstring &message) {
  try {
    messagePopup(owner, message, false);
  } catch (...) {
    MessageBoxW(owner, message.c_str(), L"顺序 Tasks", MB_OK);
  }
}
bool confirm(HWND owner, const std::wstring &message) {
  return messagePopup(owner, message, true) == 1;
}

