const wchar_t *repeatLabel(Repeat r);
// Included inside the Windows presentation namespace; Direct2D immediate-mode
// workspace.
float left(const View &) { return 80.f; }
auto fg(){return D2D1::ColorF(palette().text);}
auto muted(){return D2D1::ColorF(palette().muted);}
auto surface(){return D2D1::ColorF(palette().card);}
auto selectedColor(){return D2D1::ColorF(theme==Theme::plugsuit?0xD4D5DF:palette().border);}
D2D1_COLOR_F hoverColor(){
  auto a=surface(), b=D2D1::ColorF(palette().accent);
  constexpr float t=.14f;
  return D2D1::ColorF(a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t);
}
auto accent(){return D2D1::ColorF(palette().accent);}
auto lineColor(){return D2D1::ColorF(palette().border);}
auto glassEdge(){return lineColor();}

void todayTaskGlass(Paint &p,D2D1_RECT_F r,bool){p.fill(r,surface(),8);}
D2D1_COLOR_F secondary(const View &){return muted();}
void hit(View &v, D2D1_RECT_F r, std::function<void()> action) {
  v.actions.push_back({r, std::move(action)});
}
void button(View &v, Paint &p, D2D1_RECT_F r, const std::wstring &label,
            std::function<void()> action, bool solid = false,
            bool active = false, float font = 15) {
  bool hover = inside(v.hoverX, v.hoverY, r);
  if (active || hover || solid)
    p.fill(r,
           active  ? selectedColor()
           : hover ? hoverColor()
                   : color(0x1f1f1f, 0xf4f4f4),
           5);
  if (solid && !active)
    p.border(r, hover ? accent() : lineColor(), 5);
  if (label == L"+") {
    p.fill(r,accent(),7); if(hover)p.fill(r,D2D1::ColorF(1.f,1.f,1.f,.17f),7); auto ink=D2D1::ColorF(palette().background);
    float x = (r.left + r.right) / 2, y = (r.top + r.bottom) / 2;
    p.line(x - 4.5f, y, x + 4.5f, y, ink, 1.4f);
    p.line(x, y - 4.5f, x, y + 4.5f, ink, 1.4f);
  } else {
    float available = std::max(1.f, r.right - r.left - 12);
    float width = p.textWidth(label, font);
    if (width > available)
      font = std::max(10.f, font * available / width);
    p.text(label, r, font, fg(), false, true);
  }
  hit(v, r, std::move(action));
}
void chevron(Paint &p, float x, float y, bool open, D2D1_COLOR_F c) {
  float d = open ? -1.f : 1.f;
  p.line(x - 4, y - 2 * d, x, y + 2 * d, c, 1.3f);
  p.line(x, y + 2 * d, x + 4, y - 2 * d, c, 1.3f);
}
// Keep each outline in a 24-unit coordinate system. Reuse geometry across
// rows and frames, and release it together with its Direct2D factory.
ID2D1PathGeometry *symbolOutline(EventIcon icon) {
  auto &cached = symbolPaths[static_cast<std::size_t>(icon)];
  if (!cached) {
    ComPtr<ID2D1PathGeometry> path;
    ComPtr<ID2D1GeometrySink> sink;
    require(factory->CreatePathGeometry(path.GetAddressOf()));
    require(path->Open(sink.GetAddressOf()));
    auto move = [&](float x, float y) {
      sink->BeginFigure(D2D1::Point2F(x,y), D2D1_FIGURE_BEGIN_HOLLOW);
    };
    auto line = [&](float x, float y) { sink->AddLine(D2D1::Point2F(x,y)); };
    auto curve = [&](float a, float b, float c, float d, float x, float y) {
      sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(a,b),
                      D2D1::Point2F(c,d), D2D1::Point2F(x,y)));
    };
    auto end = [&](bool closed) {
      sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
    };
    switch (icon) {
    case EventIcon::plane:
      move(21.6f, 2.4f);
      curve(20.5f, 1.3f, 18.4f, 2.1f, 16.9f, 3.6f);
      line(13, 7.5f);
      line(4.7f, 4.7f);
      line(2.5f, 6.9f);
      line(9.1f, 11.4f);
      line(5.9f, 15.4f);
      line(3, 15);
      line(1.8f, 16.3f);
      line(5.7f, 18.3f);
      line(7.7f, 22.2f);
      line(9, 21);
      line(8.6f, 18.1f);
      line(12.6f, 14.9f);
      line(17.1f, 21.5f);
      line(19.3f, 19.3f);
      line(16.5f, 11);
      line(20.4f, 7.1f);
      curve(21.9f, 5.6f, 22.7f, 3.5f, 21.6f, 2.4f);
      end(true);
      break;
    case EventIcon::wrench:
      move(21.6f, 6.2f);
      line(17.9f, 9.9f);
      line(14.8f, 9.2f);
      line(14.1f, 6.1f);
      line(17.8f, 2.4f);
      curve(13.2f, 0.8f, 8.5f, 4.7f, 9.3f, 9.3f);
      line(9.6f, 10.8f);
      line(2.8f, 17.6f);
      curve(0.4f, 20, 4, 23.6f, 6.4f, 21.2f);
      line(13.2f, 14.4f);
      curve(18.3f, 16.1f, 23.2f, 11.5f, 21.6f, 6.2f);
      end(true);
      break;
    case EventIcon::piggy_bank:
      move(4, 12);
      curve(4, 7.5f, 8.6f, 4.6f, 14.2f, 6);
      line(17.6f, 4.4f);
      line(17.6f, 7.4f);
      curve(18.9f, 8.1f, 19.6f, 9.2f, 20, 10.5f);
      line(22.2f, 10.5f);
      line(22.2f, 14.6f);
      line(20, 15.3f);
      curve(19.5f, 16.4f, 18.9f, 17, 18, 17.5f);
      line(18, 20);
      line(14.4f, 20);
      line(14.4f, 18);
      curve(13.1f, 18.3f, 11.5f, 18.3f, 10, 18);
      line(10, 20);
      line(6.5f, 20);
      line(6.5f, 17);
      curve(4.8f, 15.6f, 4, 14.2f, 4, 12);
      end(true);
      move(4, 11.6f);
      curve(2.3f, 11.6f, 1.3f, 10.2f, 1.7f, 8.7f);
      end(false);
      break;
    case EventIcon::calendar:
      move(4.5f, 4);
      line(19.5f, 4);
      curve(21, 4, 21.5f, 5, 21.5f, 6);
      line(21.5f, 20);
      curve(21.5f, 21.2f, 20.7f, 22, 19.5f, 22);
      line(4.5f, 22);
      curve(3.3f, 22, 2.5f, 21.2f, 2.5f, 20);
      line(2.5f, 6);
      curve(2.5f, 5, 3.3f, 4, 4.5f, 4);
      end(true);
      move(7.5f, 2);
      line(7.5f, 6);
      end(false);
      move(16.5f, 2);
      line(16.5f, 6);
      end(false);
      move(2.5f, 10);
      line(21.5f, 10);
      end(false);
      break;
    case EventIcon::flag:
      move(4, 22);
      line(4, 3);
      curve(9.6f, -0.5f, 14.4f, 6.6f, 20, 3);
      line(20, 15);
      curve(14.4f, 18.6f, 9.6f, 11.5f, 4, 15);
      end(false);
      break;
    default: return nullptr;
    }
    require(sink->Close());
    cached = std::move(path);
  }
  return cached.Get();
}

void drawOutlineSymbol(Paint &p, EventIcon icon, float x, float y, float size,
                       D2D1_COLOR_F ink) {
  auto path = symbolOutline(icon);
  if (!path) return;
  if (!symbolStroke) {
    auto props = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    require(factory->CreateStrokeStyle(&props, nullptr, 0, symbolStroke.GetAddressOf()));
  }
  D2D1::Matrix3x2F previous;
  p.rt->GetTransform(&previous);
  float scaleFactor = size / 24.f;
  p.rt->SetTransform(D2D1::Matrix3x2F::Scale(scaleFactor,scaleFactor) *
                     D2D1::Matrix3x2F::Translation(x,y) * previous);
  p.brush->SetColor(ink);
  p.rt->DrawGeometry(path, p.brush.Get(), 2.f, symbolStroke.Get());
  auto dot = [&](float cx, float cy) {
    p.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx,cy),1.12f,1.12f),p.brush.Get());
  };
  if (icon == EventIcon::piggy_bank) dot(16,10.6f);
  if (icon == EventIcon::calendar)
    for (float row : {14.f,18.f})
      for (float col : {7.f,12.f,17.f}) dot(col,row);
  p.rt->SetTransform(previous);
}


// Small vector marks use the same ink as text, independent of emoji fonts.
void drawEventIcon(Paint &p, EventIcon icon, float x, float y, float size,
                   D2D1_COLOR_F ink) {
  ink=accent();
  float k = size / 16.f, stroke = 1.55f * k;
  auto line = [&](float a, float b, float c, float d) {
    p.line(x + a * k, y + b * k, x + c * k, y + d * k, ink, stroke);
  };
  auto rect = [&](float a, float b, float c, float d, float radius = 0.f) {
    p.border(D2D1::RectF(x + a * k, y + b * k, x + c * k, y + d * k), ink,
             radius * k, stroke);
  };
  switch (icon) {
  case EventIcon::none:
    break;
  case EventIcon::cake:
    rect(1.5f, 7, 14.5f, 14.5f, 1);
    line(1.5f, 10, 14.5f, 10);
    for (float c : {4.f, 8.f, 12.f}) {
      line(c, 7, c, 3.8f);
      line(c, 1, c, 2);
    }
    break;
  case EventIcon::dumbbell:
    rect(1, 4, 4, 12, 1);
    rect(12, 4, 15, 12, 1);
    rect(4, 2.5f, 6, 13.5f, 1);
    rect(10, 2.5f, 12, 13.5f, 1);
    line(6, 8, 10, 8);
    break;
  case EventIcon::books:
    line(8,3,8,14);line(8,3,2,1.5f);line(2,1.5f,2,12);line(2,12,8,14);
    line(8,3,14,1.5f);line(14,1.5f,14,12);line(14,12,8,14);break;
  case EventIcon::study:
    rect(1.5f, 2, 5.5f, 14, 1);
    rect(5.5f, 2, 9.5f, 14, 1);
    line(10.5f, 3, 13, 2);
    line(13, 2, 15, 13);
    line(15, 13, 12.5f, 14);
    line(12.5f, 14, 10.5f, 3);
    line(2.5f, 11, 4.5f, 11);
    line(6.5f, 11, 8.5f, 11);
    break;
  case EventIcon::briefcase:
    rect(1, 5, 15, 14, 1.5f);
    rect(5, 2, 11, 5, 1);
    line(1, 9, 15, 9);
    rect(7, 8, 9, 10, .5f);
    break;
  case EventIcon::heart:
    line(8, 14, 2, 8);
    line(2, 8, 1, 5);
    line(1, 5, 3, 2.5f);
    line(3, 2.5f, 6, 2.5f);
    line(6, 2.5f, 8, 5);
    line(8, 5, 10, 2.5f);
    line(10, 2.5f, 13, 2.5f);
    line(13, 2.5f, 15, 5);
    line(15, 5, 14, 8);
    line(14, 8, 8, 14);
    break;
  case EventIcon::television: rect(1,5,15,14,1);line(4,1,8,5);line(12,1,8,5);break;
  case EventIcon::important: line(8,2,8,10);line(8,13,8,14);break;
  case EventIcon::cleaning: line(13,1,7,9);line(7,9,3,7);line(3,7,1,12);line(1,12,7,15);line(7,15,10,10);line(10,10,7,9);line(3,10,8,13);break;
  case EventIcon::programming: line(5,5,1,8);line(1,8,5,11);line(11,5,15,8);line(15,8,11,11);line(9,4,7,12);break;
  case EventIcon::pulse:
    line(1,8,4,8);line(4,8,6,3);line(6,3,9,13);
    line(9,13,11,6);line(11,6,13,8);line(13,8,15,8);break;
  case EventIcon::plane:
  case EventIcon::wrench:
  case EventIcon::piggy_bank:
  case EventIcon::calendar:
  case EventIcon::flag:
    drawOutlineSymbol(p,icon,x,y,size,ink);
    break;
  case EventIcon::star: {
    constexpr float points[][2] = {
        {8, 1},     {10, 5.7f}, {15, 6.1f},   {11.2f, 9.5f}, {12.3f, 15},
        {8, 12.2f}, {3.7f, 15}, {4.8f, 9.5f}, {1, 6.1f},     {6, 5.7f}};
    for (int i = 0; i < 10; ++i)
      line(points[i][0], points[i][1], points[(i + 1) % 10][0],
           points[(i + 1) % 10][1]);
    break;
  }
  }
}
void heading(View &v, Paint &p, const wchar_t *label) {
  p.text(label, D2D1::RectF(left(v), 12, logical(v).width - 60, 54), 25, fg(),
         true);
}
const wchar_t *dayShort(int day) {
  static const wchar_t *en[] = {L"Mon", L"Tue", L"Wed", L"Thu",
                                L"Fri", L"Sat", L"Sun"};
  static const wchar_t *r[] = {L"Пн", L"Вт", L"Ср", L"Чт", L"Пт", L"Сб", L"Вс"};
  return (ru ? r : en)[day % 7];
}
std::wstring monthLabel(Date date, bool year = true) {
  auto d = std::chrono::year_month_day{date};
  SYSTEMTIME s{};
  s.wYear = WORD(year ? int(d.year()) : 2000);
  s.wMonth = WORD(unsigned(d.month()));
  s.wDay = 1;
  wchar_t result[80]{};
  GetDateFormatEx(ru ? L"ru-RU" : L"en-US", 0, &s,
                  year ? L"MMMM yyyy" : L"MMMM", result, 80, nullptr);
  return result;
}
Date chooseCalendarPart(HWND owner,Date anchor,bool year){
  auto d=std::chrono::year_month_day{anchor};int y=int(d.year());unsigned m=unsigned(d.month());
  if(year){int picked=chooseNumber(owner,1,9999,y,[](int n){return std::to_wstring(n);});if(!picked)return anchor;y=picked;}
  else {int picked=chooseNumber(owner,1,12,int(m),[y](int n){return monthLabel(make_date(y,unsigned(n),1),false);});if(!picked)return anchor;m=unsigned(picked);}
  return make_date(y,m,1);
}
void layoutSearch(View &v) {
  if (!v.searchBox || !v.window)
    return;
  auto z = logical(v);
  auto sc = scale(v);
  SetWindowPos(v.searchBox, nullptr, int((left(v) + 36) * sc), int((28 + 73) * sc),
               int(std::max(80.f, z.width - left(v) - 100) * sc), int(22 * sc),
               SWP_NOZORDER | SWP_NOACTIVATE);
}
bool contains(const std::wstring &value, const std::wstring &query) {
  if (query.empty() || query.size() > value.size())
    return false;
  for (std::size_t i = 0; i + query.size() <= value.size(); ++i)
    if (CompareStringOrdinal(value.data() + i, int(query.size()), query.data(),
                             int(query.size()), TRUE) == CSTR_EQUAL)
      return true;
  return false;
}
void search(View &v) {
  if (!v.searchBox)
    return;
  int n = GetWindowTextLengthW(v.searchBox);
  v.query.resize(std::size_t(n) + 1);
  GetWindowTextW(v.searchBox, v.query.data(), n + 1);
  v.query.resize(std::size_t(n));
  stopScroll(v);
  v.hits.clear();
  v.searchWrap = {};
  v.offset = 0;
  if (v.query.find_first_not_of(L" \t\r\n") != std::wstring::npos) {
    Store db(database);
    auto now=today();
    std::map<std::int64_t,Occurrence> best;
    for(auto &window:db.schedule(make_date(9999,12,31),now)){
      if(!contains(wide(window.event.name),v.query)&&!contains(wide(window.event.description),v.query))continue;
      auto d=std::max(now,window.first);
      bool future=false;
      for(;d<=window.last;d+=std::chrono::days{1})if(occurs(window.event,d)){future=true;break;}
      if(!future){
        d=std::min(now,window.last);
        for(;d>=window.first;d-=std::chrono::days{1})if(occurs(window.event,d))break;
        if(d<window.first)continue;
      }
      auto it=best.find(window.event.id);
      if(it!=best.end()){
        auto old=it->second.date;
        if((old>=now&&(d<now||old<=d))||(old<now&&d<now&&old>=d))continue;
      }
      window.event.description.clear();
      best.insert_or_assign(window.event.id,Occurrence{window.event,d,false});
    }
    for(auto &entry:best)v.hits.push_back(std::move(entry.second));
    auto order = db.taskOrder();
    std::map<std::int64_t, std::size_t> ranks;
    for (std::size_t i = 0; i < order.size(); ++i)
      ranks.emplace(order[i], i);
    auto rank = [&](auto id) {
      auto it = ranks.find(id);
      return it == ranks.end() ? order.size() : it->second;
    };
    std::stable_sort(v.hits.begin(), v.hits.end(), [&](auto &a, auto &b) {
      return a.date != b.date ? a.date < b.date
                              : rank(a.event.id) < rank(b.event.id);
    });
  }
  InvalidateRect(v.window, nullptr, FALSE);
}
void resetSettingsDraft(View &v) {
  v.draftAuto=autostart; v.draftTray=closeToTray; v.draftTheme=theme; v.draftRu=ru;
  v.draftWeek=firstWeekday; v.draftTimeZone=timeZoneKey; v.expanded=-1;
}
void applySettings(View &v){
  if(v.draftAuto!=autostart)changeStartup(v.draftAuto);
  Store db(database);
  db.preference("autostart",v.draftAuto?"true":"false");
  db.preference("theme",themeKeys[int(v.draftTheme)]);
  db.preference("language",v.draftRu?"ru":"en");
  db.preference("closeToTray",v.draftTray?"true":"false");
  db.preference("firstWeekday",std::to_string(v.draftWeek));
  db.preference("timeZone",utf8(v.draftTimeZone));
  autostart=v.draftAuto; theme=v.draftTheme; light=theme==Theme::light || theme==Theme::plugsuit;
  ru=v.draftRu; closeToTray=v.draftTray; firstWeekday=v.draftWeek; timeZoneKey=v.draftTimeZone;
  applyWindowBrand(v.window); resetSettingsDraft(v); refresh();
}
bool allowLeavingSettings(View &){return true;}
void navigate(View &v, Page page) {
  bool leaving = v.page == Page::settings;
  if (leaving && page != Page::settings && !allowLeavingSettings(v))
    return;
  if (v.searchBox) {
    DestroyWindow(v.searchBox);
    v.searchBox = nullptr;
    KillTimer(v.window, 2);
  }
  if (v.searchFont) {
    DeleteObject(v.searchFont);
    v.searchFont = nullptr;
  }
  stopScroll(v);
  v.page = page;
  v.offset = 0;
  v.gridOffset = 0;
  v.scrollLimit = 0;
  v.gridLimit = 0;
  if (page != Page::calendar) {
    std::vector<std::vector<Occurrence>>().swap(v.calendar);
    v.calendarCounts.clear();
    v.selected.reset();
  }
  v.tableOffsets.clear();
  if (page != Page::search) {
    std::vector<Occurrence>().swap(v.hits);
    v.searchWrap = {};
    v.query.clear();
  }
  if (page == Page::search) {
    v.searchBox = CreateWindowExW(
        0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0,
        0, 1, 1, v.window, nullptr, instance, nullptr);
    if (v.searchBox) {
      installEditShortcuts(v.searchBox);
      v.searchFont = CreateFontW(-int(16 * scale(v)), 0, 0, 0, FW_NORMAL, FALSE,
                                 FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
      SendMessageW(v.searchBox, WM_SETFONT,
                   reinterpret_cast<WPARAM>(v.searchFont), TRUE);
      SendMessageW(v.searchBox, EM_SETLIMITTEXT, 256, 0);
      SendMessageW(
          v.searchBox, EM_SETCUEBANNER, TRUE,
          reinterpret_cast<LPARAM>(tr(L"Find an event…", L"Найти событие…")));
      layoutSearch(v);
      SetFocus(v.searchBox);
    }
  }
  if (page == Page::settings)
    resetSettingsDraft(v);

  load(v);
}
void drawNavigation(View &v, Paint &p) {
  auto z = logical(v);
  p.fill(D2D1::RectF(0, 0, 58, z.height), color(0x171717, 0xe8e8e8));
  for (int i = 0; i < 4; ++i) {
    auto page = static_cast<Page>(i);
    float y = i == 3 ? z.height - 54 : 12 + 52.f * i;
    auto r = D2D1::RectF(8, y, 50, y + 42);
    bool active = v.page == page;
    if (active || inside(v.hoverX, v.hoverY, r))
      p.fill(r, theme==Theme::plugsuit?D2D1::ColorF(0x393B4C):selectedColor(), 6);
    float sc = scale(v), stroke = std::max(1.f, std::round(1.7f * sc)) / sc;
    auto snap = [&](float n) {
      return (std::round(n * sc - stroke * sc / 2) + stroke * sc / 2) / sc;
    };
    float x = snap(29), cy = snap(y + 21);
    auto c = theme==Theme::plugsuit ? D2D1::ColorF(active?0xF17A73:0xDDDFE9) : active ? accent() : muted();
    auto line = [&](float x1, float y1, float x2, float y2) {
      p.line(snap(x1), snap(y1), snap(x2), snap(y2), c, stroke);
    };
    auto path = [&](const std::vector<D2D1_POINT_2F> &points, bool closed) {
      ComPtr<ID2D1PathGeometry> geometry;
      ComPtr<ID2D1GeometrySink> sink;
      require(factory->CreatePathGeometry(geometry.GetAddressOf()));
      require(geometry->Open(sink.GetAddressOf()));
      sink->BeginFigure(points.front(), D2D1_FIGURE_BEGIN_HOLLOW);
      for (std::size_t j = 1; j < points.size(); ++j)
        sink->AddLine(points[j]);
      sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
      require(sink->Close());
      p.brush->SetColor(c);
      p.rt->DrawGeometry(geometry.Get(), p.brush.Get(), stroke);
    };
    if (i == 0) {
      path({{x - 10, cy - 1}, {x, cy - 10}, {x + 10, cy - 1}}, false);
      path({{x - 7, cy - 3},
            {x - 7, cy + 9},
            {x - 2.5f, cy + 9},
            {x - 2.5f, cy + 2},
            {x + 2.5f, cy + 2},
            {x + 2.5f, cy + 9},
            {x + 7, cy + 9},
            {x + 7, cy - 3}},
           false);
    }
    if (i == 1) {
      p.border(
          D2D1::RectF(snap(x - 9), snap(cy - 8), snap(x + 9), snap(cy + 9)), c,
          2, stroke);
      line(x - 9, cy - 3, x + 9, cy - 3);
      line(x - 5, cy - 11, x - 5, cy - 5);
      line(x + 5, cy - 11, x + 5, cy - 5);
    }
    if (i == 2) {
      p.brush->SetColor(c);
      p.rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x - 2, cy - 2), 7, 7),
                        p.brush.Get(), stroke);
      line(x + 3, cy + 3, x + 10, cy + 10);
    }
    if (i == 3) {
      std::vector<D2D1_POINT_2F> points;
      points.reserve(48);
      constexpr float pi = 3.14159265358979323846f;
      for (int j = 0; j < 8; ++j) {
        constexpr float radius[] = {8, 8, 10.5f, 10.5f, 8, 8};
        constexpr float angles[] = {-22.5f, -12, -9, 9, 12, 22.5f};
        for (int k = 0; k < 6; ++k) {
          float a = (j * 45 + angles[k]) * pi / 180;
          points.push_back(
              {x + radius[k] * std::cos(a), cy + radius[k] * std::sin(a)});
        }
      }
      path(points, true);
      p.brush->SetColor(c);
      p.rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, cy), 3.7f, 3.7f),
                        p.brush.Get(), stroke);
    }
    hit(v, r, [&v, page] {
      if (v.page != page)
        navigate(v, page);
    });
  }
}
void scrollbar(View &v, Paint &p, float topY, float bottomY, float total,
               float offset, bool grid = false) {
  float h = bottomY - topY;
  if (total <= h || h <= 0)
    return;
  float thumb = std::min(h, std::max(20.f, h * h / total)),
        y = topY + (h - thumb) * offset / (total - h), w = logical(v).width;
  v.scrollTracks.push_back({topY, bottomY, y, thumb, grid});
  auto c = muted();
  c.a =
      (v.hoverX >= w - 15 || v.draggingScroll)
          ? .85f
          : ((v.hoverY >= topY && v.hoverY <= bottomY && v.hoverX >= left(v)) ||
                     v.scrolling
                 ? .45f
                 : 0.f);
  p.fill(D2D1::RectF(w - 8, y, w - 4, y + thumb), c, 2);
}
// Uniform line spacing keeps every continuation aligned and the checkbox on
// line one.
float wrapLine(float font) { return std::ceil(font * 1.35f); }
ComPtr<IDWriteTextFormat> wrapFormat(float font, bool bold = false) {
  ComPtr<IDWriteTextFormat> format;
  require(writing->CreateTextFormat(
      L"Segoe UI", nullptr,
      bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
      DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, font,
      ru ? L"ru-RU" : L"en-US", format.GetAddressOf()));
  require(format->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP));
  require(format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR));
  require(format->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM,
                                 wrapLine(font), wrapLine(font) * .8f));
  return format;
}
ComPtr<IDWriteTextLayout> wrapLayout(const std::string &name,
                                     IDWriteTextFormat *format, float width) {
  auto value = wide(name);
  ComPtr<IDWriteTextLayout> layout;
  require(writing->CreateTextLayout(value.data(), UINT32(value.size()), format,
                                    std::max(1.f, width), 100000.f,
                                    layout.GetAddressOf()));
  return layout;
}
// Inline event symbols share the exact text-layout origin and final line
// height, including when a title wraps onto multiple lines.
std::optional<D2D1_RECT_F> inlineIconBounds(IDWriteTextLayout *layout,
    std::size_t length, float textX, float titleY, float right, float size) {
  DWRITE_HIT_TEST_METRICS metrics{};
  float x=0,y=0;
  if(!length||FAILED(layout->HitTestTextPosition(
        UINT32(length-1),TRUE,&x,&y,&metrics)))return std::nullopt;
  float iconX=std::clamp(textX+x+4.f,textX,std::max(textX,right-size));
  float iconY=titleY+y+(metrics.height-size)/2;
  return D2D1::RectF(iconX,iconY,iconX+size,iconY+size);
}
#include "markdown_view.inc"
using RowHeights =
    std::map<std::tuple<std::string_view, std::string_view, bool>, float>;
void measureRows(WrapCache &cache, const std::vector<Occurrence> &rows,
                 float width, float font, float minimum, bool bold,
                 IDWriteTextFormat *format, bool descriptions = false,
                 float iconReserve = 0.f, RowHeights *sharedHeights = nullptr) {
  width = std::max(1.f, width);
  if (cache.starts.size() == rows.size() + 1 && cache.width == width &&
      cache.font == font && cache.minimum == minimum && cache.bold == bold &&
      cache.russian == ru && cache.descriptions == descriptions &&
      cache.iconReserve == iconReserve)
    return;
  cache = {width, font, minimum, bold, ru, descriptions, iconReserve, {0}};
  cache.starts.reserve(rows.size() + 1);
  RowHeights localHeights;
  auto &heights = sharedHeights ? *sharedHeights : localHeights;
  for (const auto &row : rows) {
    bool hasIcon = iconReserve > 0 && row.event.icon != EventIcon::none;
    auto [it, inserted] = heights.try_emplace(
        std::make_tuple(std::string_view(row.event.name),
                        descriptions ? std::string_view(row.event.description)
                                     : std::string_view{},
                        hasIcon),
        minimum);
    if (inserted) {
      auto layout =
          wrapLayout(row.event.name, format,
                     std::max(1.f, width - (hasIcon ? iconReserve : 0.f)));
      DWRITE_TEXT_METRICS m{};
      require(layout->GetMetrics(&m));
      it->second =
          minimum + std::max(0.f, std::ceil(m.height) - wrapLine(font));
      if (descriptions && !row.event.description.empty())
        it->second += 5 + descriptionLayout(row.event.description, width);
    }
    cache.starts.push_back(cache.starts.back() + it->second);
  }
}
std::size_t visibleRow(const WrapCache &cache, float offset) {
  auto it = std::upper_bound(cache.starts.begin(), cache.starts.end(),
                             std::max(0.f, offset));
  return it == cache.starts.begin()
             ? 0
             : std::size_t(it - cache.starts.begin() - 1);
}
// Hit-test against unshifted row boundaries, even between paint frames.
std::optional<std::size_t> taskDropIndex(const View &v) {
  if (v.rows.empty() || v.rowWrap.starts.size()!=v.rows.size()+1 ||
      v.listBottom<=v.listTop || v.dragPointerX<left(v) ||
      v.dragPointerX>logical(v).width-18) return {};
  float y=std::clamp(v.dragPointerY,v.listTop,v.listBottom-.01f);
  return std::min(v.rows.size()-1,visibleRow(v.rowWrap,v.offset+y-v.listTop));
}
bool advanceTaskDrag(View &v,float seconds) {
  auto before=v.offset;
  float zone=std::min(56.f,(v.listBottom-v.listTop)*.25f);
  if(zone>0 && taskDropIndex(v)) {
    float speed=std::clamp((v.dragPointerY-v.listBottom+zone)/zone,0.f,1.f)
               -std::clamp((v.listTop+zone-v.dragPointerY)/zone,0.f,1.f);
    v.offset=std::clamp(v.offset+speed*780.f*seconds,0.f,v.scrollLimit);
    v.scrollGoal=v.offset;
  }
  auto next=taskDropIndex(v);
  bool changed=v.dragDirty || before!=v.offset || next!=v.dropTask;
  v.dropTask=next;
  v.dragDirty=false;
  return changed;
}
void drawRows(View &v, Paint &p, float y, float bottom, float height) {
  v.taskRects.clear();
  v.listTop=y;
  v.listBottom=bottom;
  auto w = logical(v).width, l = left(v);
  float visible = std::max(0.f, bottom - y), font = 16.f,
        textX = l + 31, textRight = w - 58;
  bool cards = v.page == Page::today || v.page == Page::calendar;
  if (cards)
    textRight = w - 58;
  const float markSize = 17.f, markSpace = markSize + 6;
  // Keep wrapping identical during dragging, with room for the inline mark.
  auto format = wrapFormat(font, cards);
  measureRows(v.rowWrap, v.rows, textRight - textX, font, height,
              cards, format.Get(), true, markSpace);
  auto &starts = v.rowWrap.starts;
  v.scrollLimit = std::max(0.f, starts.back() - visible);
  clamp(v);
  if (visible <= 0)
    return;
  p.rt->PushAxisAlignedClip(D2D1::RectF(l - (cards ? 10 : 0), y-2, w - 10, bottom),
                            D2D1_ANTIALIAS_MODE_ALIASED);
  if (v.rows.empty()) {
    p.text(tr(L"No events", L"Нет событий"), D2D1::RectF(l, y, w - 20, y + 28),
           15, secondary(v));
  }
  const float cardRight =
      w - 18;
  auto drawTask = [&](std::size_t i, float yy, bool lifted) {
    auto &row = v.rows[i];
    const float rowSize = starts[i + 1] - starts[i];
    auto panel = D2D1::RectF(l - 7, yy + 1, cardRight, yy + rowSize - 3);
    if (lifted) {
      auto shadow = panel;
      shadow.left += 2;
      shadow.right += 2;
      shadow.top += 3;
      shadow.bottom += 3;
      p.fill(shadow, D2D1::ColorF(0.f, 0.f, 0.f, light ? .10f : .24f), 7);
      auto fill = color(0x303030, 0xf5f5f5);
      fill.a = .97f;
      p.fill(panel, fill, 6);
      auto edge = accent();
      edge.a = .75f;
      p.border(panel, edge, 6);
    } else if (cards) {
      todayTaskGlass(p, panel, !row.event.description.empty());
    }
    auto r =
        D2D1::RectF(l, yy + (height - 22) / 2, l + 22, yy + (height + 22) / 2);
    if (!v.dragTask && inside(v.hoverX, v.hoverY, r))
      p.fill(r, hoverColor(), 4);
    p.border(r, accent(), 4);
    if (row.done) {
      p.line(r.left+5,r.top+11,r.left+9,r.top+15,accent(),1.7f);
      p.line(r.left+9,r.top+15,r.right-4,r.top+5,accent(),1.7f);
    }
    auto click = r;
    click.top = std::max(click.top, y);
    click.bottom = std::min(click.bottom, bottom);
    if (click.bottom > click.top)
      hit(v, click, [&v, i] {
        auto row = v.rows.at(i);
        {
          Store db(database);
          db.mark(row.event.id, row.date, !row.done);
        }
        refresh();
      });
    auto nameColor = fg();
    if (row.done)
      nameColor.a = cards ? .76f : .62f;
    auto layout = wrapLayout(
        row.event.name, format.Get(),
        std::max(1.f,
                 textRight - textX -
                     (row.event.icon != EventIcon::none ? markSpace : 0.f)));
    float titleTop = yy + (height - wrapLine(font)) / 2;
    if(row.done)layout->SetStrikethrough(TRUE,DWRITE_TEXT_RANGE{0,UINT32(wide(row.event.name).size())});
    p.wrapped(layout.Get(), textX, titleTop, nameColor);
    if (row.event.icon != EventIcon::none) {
      DWRITE_HIT_TEST_METRICS metrics{};
      float x = 0, iconY = 0;
      auto length = wide(row.event.name).size();
      if (length && SUCCEEDED(layout->HitTestTextPosition(
                        UINT32(length - 1), TRUE, &x, &iconY, &metrics))) {
        float iconX = std::clamp(textX + x + 4.f, textX,
                                 std::max(textX, textRight - markSize));
        drawEventIcon(p, row.event.icon, iconX,
                      titleTop + iconY + (metrics.height - markSize) / 2, markSize,
                      nameColor);
      }
    }
    if (!row.event.description.empty()) {
      auto ink = secondary(v);
      ink.a *= cards ? (row.done ? .77f : .95f) : (row.done ? .65f : .9f);
      auto begin = v.actions.size();
      descriptionLayout(row.event.description, textRight - textX, &p, &v, &row,
                        textX, titleTop + layoutHeight(layout.Get()) + 5, ink);
      for (std::size_t j = begin; j < v.actions.size(); ++j) {
        v.actions[j].rect.top = std::max(v.actions[j].rect.top, y);
        v.actions[j].rect.bottom = std::min(v.actions[j].rect.bottom, bottom);
      }
    }
    {
      float menuRight = w - 18;
      float cy=yy+height/2, cx=menuRight-18;
      auto m=D2D1::RectF(cx-15,cy-15,cx+15,cy+15);
      if (!v.dragTask && inside(v.hoverX, v.hoverY, m))
        p.fill(m, hoverColor(), 5);
      p.brush->SetColor(muted());
      for(int dot=-1;dot<=1;++dot)
        p.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx+dot*4.f,cy),1.f,1.f),p.brush.Get());
      m.top = std::max(m.top, y);
      m.bottom = std::min(m.bottom, bottom);
      if (m.bottom > m.top)
        hit(v, m, [&v, i, m] {
          rowMenu(v, i, int(m.right * scale(v)),
                  int((m.bottom + 28) * scale(v)));
        });
    }
  };
  // Include rows just beyond the viewport that move into the insertion gap.
  const auto from=v.dragTask.value_or(v.rows.size());
  const auto to=v.dropTask.value_or(from);
  const float gap=from<v.rows.size()?starts[from+1]-starts[from]:0.f;
  for (auto i=visibleRow(v.rowWrap,v.offset-(from>to?gap:0.f)); i<v.rows.size(); ++i) {
    float yy=y+starts[i]-v.offset;
    if(yy>=bottom+(from<to?gap:0.f))break;
    if (!v.dragTask && v.page==Page::today)
      v.taskRects.emplace_back(i,D2D1::RectF(l,std::max(y,yy),cardRight,
                                 std::min(bottom,y+starts[i+1]-v.offset)));
    if(i==from)continue;
    if(i>from && i<=to)yy-=gap;
    if(i>=to && i<from)yy+=gap;
    if(yy<bottom && yy+(starts[i+1]-starts[i])>y)drawTask(i,yy,false);
  }
  if(from!=to && to<v.rows.size()){
    float edge=y-v.offset+(from<to?starts[to+1]-2:starts[to]+2);
    p.line(l,edge,cardRight,edge,accent(),2);
  }
  if (v.dragTask && *v.dragTask < v.rows.size()) {
    auto i = *v.dragTask;
    auto count = v.actions.size();
    D2D1_MATRIX_3X2_F original{};
    p.rt->GetTransform(&original);
    auto dx = v.dragPointerX - v.dragPressX;
    // Keep the lifted card inside the list horizontally, allowing a small
    // sideways motion.
    dx =
        std::clamp(dx, -(cards ? 2.f : 0.f), std::max(0.f, w - 12 - cardRight));
    auto translated = original;
    translated._31 += dx;
    p.rt->SetTransform(translated);
    float maxY=std::max(y,bottom-(starts[i+1]-starts[i]));
    drawTask(i, std::clamp(v.dragPointerY - v.grabY,y,maxY), true);
    p.rt->SetTransform(original);
    v.actions.resize(count);
  }
  p.rt->PopAxisAlignedClip();
  scrollbar(v, p, y, bottom, starts.back(), v.offset);
}
void drawToday(View &v, Paint &p) {
  auto z = logical(v);
  float l = left(v);
  p.text(tr(L"Today", L"Сегодня"), D2D1::RectF(l, 8, z.width - 60, 44), 32,
         fg(), true);
  auto date=dateLabel(v.date);
  p.text(date,D2D1::RectF(l, 54, z.width - 22, 79),17,secondary(v));
  auto completed = std::count_if(v.rows.begin(), v.rows.end(),
                                 [](auto &r) { return r.done; });
  int percent = v.rows.empty() ? 0 : int(100.0 * completed / v.rows.size() + .5);
  if (!v.rows.empty()) {
    float progressWidth=std::clamp(p.textWidth(date,17),160.f,360.f);
    p.fill(D2D1::RectF(l, 88, l + progressWidth, 93),lineColor(),3);
    if (percent)
      p.fill(D2D1::RectF(l, 88, l + progressWidth * percent / 100, 93),accent(),3);
    p.text(std::to_wstring(percent)+L"%",D2D1::RectF(l+progressWidth+10,79,l+progressWidth+62,102),14,accent());
  }
  button(v, p, addRect(v), L"+", [&v] { createEvent(v, today()); }, true, false, 20);
  drawRows(v,p,v.rows.empty()?96.f:112.f,contentBottom(v),45.f);
}
void chooseDate(View &v, Date d) {
  stopScroll(v);
  if (v.selected == d)
    v.selected.reset();
  else
    v.selected = d;
  v.offset = 0;
  load(v);
}
struct DayRect {
  Date date;
  D2D1_RECT_F rect;
};
std::vector<DayRect> dayRects;
std::optional<Date> calendarDateAt(View &v, float x, float y) {
  if (v.page != Page::calendar || y < 167 || y >= v.detailTop)
    return {};
  for (auto &d : dayRects)
    if (inside(x, y, d.rect))
      return d.date;
  return {};
}
void shift(View &v, int amount) {
  stopScroll(v);
  if (v.mode == Mode::day)
    v.anchor += std::chrono::days{amount};
  else if (v.mode == Mode::week)
    v.anchor += std::chrono::days{7 * amount};
  else
    v.anchor = shiftMonth(v.anchor, (v.mode == Mode::year ? 12 : 1) * amount);
  v.selected.reset();
  v.offset = v.gridOffset = 0;
  load(v);
}
void drawCalendar(View &v, Paint &p) {
  auto z = logical(v);
  float l = left(v), right = z.width - 20, w = right - l;
  heading(v, p, tr(L"Calendar", L"Календарь"));
  button(
      v, p, addRect(v), L"+",
      [&v] { createEvent(v, v.selected.value_or(v.anchor)); }, true, false, 20);
  const wchar_t *modes[] = {tr(L"Day", L"День"), tr(L"Week", L"Неделя"),
                            tr(L"Month", L"Месяц"), tr(L"Year", L"Год")};
  for (int i = 1; i < 4; ++i)
    button(
        v, p, D2D1::RectF(l + (i-1) * 79, 65, l + (i-1) * 79 + 75, 98), modes[i],
        [&v, i] {
          if (v.mode == static_cast<Mode>(i))
            return;
          stopScroll(v);
          v.mode = static_cast<Mode>(i);
          {
            Store db(database);
            db.preference("calendar.mode", std::to_string(i));
          }
          v.selected.reset();
          v.offset = v.gridOffset = 0;
          load(v);
        },
        false, v.mode == static_cast<Mode>(i));
  button(
      v, p, D2D1::RectF(l, 112, l + 32, 143), L"‹", [&v] { shift(v, -1); },
      false, false, 23);
  button(
      v, p, D2D1::RectF(right - 120, 112, right - 86, 143), L"›",
      [&v] { shift(v, 1); }, false, false, 23);
  button(
      v, p, D2D1::RectF(right - 82, 112, right, 143), tr(L"Today", L"Сегодня"),
      [&v] {
        stopScroll(v);
        v.anchor = today();
        v.selected = v.anchor;
        v.offset = v.gridOffset = 0;
        load(v);
      },
      true);
  auto weekLabel = [](Date d, bool year) {
    auto date = std::chrono::year_month_day{d};
    SYSTEMTIME st{};
    st.wYear = WORD(int(date.year()));
    st.wMonth = WORD(unsigned(date.month()));
    st.wDay = WORD(unsigned(date.day()));
    wchar_t result[80]{};
    GetDateFormatEx(ru ? L"ru-RU" : L"en-US", 0, &st,
                    year ? L"d MMM yyyy" : L"d MMM", result, 80, nullptr);
    return std::wstring(result);
  };
  auto label =
      v.mode == Mode::year
          ? std::to_wstring(int(std::chrono::year_month_day{v.anchor}.year()))
      : v.mode == Mode::day ? dateLabel(v.anchor)
      : v.mode == Mode::week
          ? weekLabel(v.first, false) + L" – " +
                weekLabel(v.first + std::chrono::days{6}, true)
          : monthLabel(v.anchor);
  float middle=(l+right)/2;
  if(v.mode==Mode::week)p.text(label,D2D1::RectF(l+38,98,right-126,116),12,muted(),false,true);
  auto selectAnchor=[&v](Date date){
    auto yr=int(std::chrono::year_month_day{date}.year());
    if(date==v.anchor||yr<1||yr>9999)return;
    stopScroll(v);v.anchor=date;v.selected.reset();v.offset=v.gridOffset=0;load(v);
  };
  auto monthRect=D2D1::RectF(middle-160,113,middle-25,146);
  auto yearRect=D2D1::RectF(middle+25,113,middle+103,146);
  button(v,p,D2D1::RectF(middle-190,113,middle-163,146),L"‹",[&v,selectAnchor]{selectAnchor(shiftMonth(v.anchor,-1));},false,false,22);
  button(v,p,monthRect,monthLabel(v.anchor,false),[&v,selectAnchor]{selectAnchor(chooseCalendarPart(v.window,v.anchor,false));},false,false,18);
  button(v,p,D2D1::RectF(middle-22,113,middle+3,146),L"›",[&v,selectAnchor]{selectAnchor(shiftMonth(v.anchor,1));},false,false,22);
  button(v,p,D2D1::RectF(middle+4,113,middle+25,146),L"‹",[&v,selectAnchor]{selectAnchor(shiftMonth(v.anchor,-12));},false,false,22);
  button(v,p,yearRect,std::to_wstring(int(std::chrono::year_month_day{v.anchor}.year())),[&v,selectAnchor]{selectAnchor(chooseCalendarPart(v.window,v.anchor,true));},false,false,18);
  button(v,p,D2D1::RectF(middle+105,113,middle+132,146),L"›",[&v,selectAnchor]{selectAnchor(shiftMonth(v.anchor,12));},false,false,22);
  float gridTop = 167, available = std::max(80.f, z.height - gridTop - 14);
  int weeks = int((v.calendarCounts.size() + 6) / 7);
  float minGrid = v.mode == Mode::month ? 24 + weeks * 46.f : 160.f;
  float detail = 0;
  if (v.selected) {
    auto format = wrapFormat(16,true);
    measureRows(v.rowWrap, v.rows, z.width - 58 - (l + 31), 16, 40, true,
                format.Get(), true, 23.f);
    detail = std::min(std::max(70.f, available - minGrid - 8),
                      48 + std::max(40.f, v.rowWrap.starts.back()));
  }
  float gridBottom = z.height - 14 - detail - (v.selected ? 8 : 0);
  if(v.mode==Mode::month)gridBottom=std::min(gridBottom,gridTop+minGrid);
  v.detailTop = gridBottom;
  dayRects.clear();
  v.gridLimit = 0;
  p.rt->PushAxisAlignedClip(D2D1::RectF(l, gridTop, right, gridBottom),
                            D2D1_ANTIALIAS_MODE_ALIASED);
  auto box = [&](Date date, D2D1_RECT_F r, bool outside) {
    bool hovered=inside(v.hoverX,v.hoverY,r);
    auto fill = v.selected == date ? accent() : hovered ? hoverColor() : D2D1::ColorF(theme==Theme::plugsuit?0xF6F6FA:palette().sidebar);
    float opacity = outside ? .5f : 1.f;
    if (v.selected == date)
      opacity = 1;
    fill.a *= opacity;
    auto edge = v.selected == date || inside(v.hoverX, v.hoverY, r)
                    ? accent()
                    : lineColor();
    edge.a *= opacity;
    p.fill(r, fill, 6);
    if(v.selected==date || hovered)p.border(r,edge,5);
    auto day = unsigned(std::chrono::year_month_day{date}.day());
    auto ink = v.selected==date?D2D1::ColorF(palette().background):fg();
    ink.a = opacity;
    auto count =
        v.calendarCounts[static_cast<std::size_t>((date - v.first).count())];
    auto numberRect = r;
    numberRect.bottom-=9;
    p.text(std::to_wstring(day), numberRect, 15, ink, false, true);
    if (count){
      p.brush->SetColor(v.selected==date?ink:accent());
      p.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F((r.left+r.right)/2,r.bottom-5),1.6f,1.6f),p.brush.Get());
    }
    if(int(std::chrono::year_month_day{date}.year())<1||int(std::chrono::year_month_day{date}.year())>9999)return;
    auto q = r;
    q.top = std::max(q.top, gridTop);
    q.bottom = std::min(q.bottom, gridBottom);
    if (q.bottom > q.top) {
      dayRects.push_back({date, q});
      hit(v, q, [&v, date] { chooseDate(v, date); });
    }
  };
  if (v.mode == Mode::month) {
    float cw = (w + 5) / 7, cell = 46.f;
    v.gridLimit = std::max(0.f, 24 + weeks * cell - (gridBottom - gridTop));
    v.gridOffset = std::clamp(v.gridOffset, 0.f, v.gridLimit);
    for (int i = 0; i < 7; ++i)
      p.text(dayShort(firstWeekday + i),
             D2D1::RectF(l + i * cw, gridTop - v.gridOffset, l + (i + 1) * cw,
                         gridTop + 22 - v.gridOffset),
             14, muted(),false,true);
    for (std::size_t i = 0; i < v.calendarCounts.size(); ++i) {
      auto d = v.first + std::chrono::days{static_cast<long long>(i)};
      float x = l + (i % 7) * cw,
            y = gridTop + 24 + (i / 7) * cell - v.gridOffset;
      box(d, D2D1::RectF(x, y, x + cw - 5, y + cell - 5),
          std::chrono::year_month_day{d}.month() !=
              std::chrono::year_month_day{v.anchor}.month());
    }
  } else if (v.mode == Mode::year) {
    float cw = (w + 7) / 3, bh = 190;
    v.gridLimit = std::max(0.f, 4 * bh - (gridBottom - gridTop));
    v.gridOffset = std::clamp(v.gridOffset, 0.f, v.gridLimit);
    auto yr = std::chrono::year_month_day{v.anchor}.year();
    for (int m = 0; m < 12; ++m) {
      auto date = Date{yr / std::chrono::month{unsigned(m + 1)} / 1};
      float x = l + (m % 3) * cw, y = gridTop + (m / 3) * bh - v.gridOffset;
      p.fill(D2D1::RectF(x, y, x + cw - 7, y + bh - 7),
             surface(), 6);
      p.border(D2D1::RectF(x, y, x + cw - 7, y + bh - 7),
               lineColor(), 6);
      p.text(monthLabel(date, false),
             D2D1::RectF(x + 8, y + 3, x + cw - 8, y + 28), 15, fg(), true);
      auto count = (shiftMonth(date, 1) - date).count();
      int offset = int((date - weekStart(date)).count());
      float dw = (cw - 18) / 7;
      for (int j = 0; j < count; ++j) {
        auto d = date + std::chrono::days{j};
        int n = offset + j;
        float xx = x + 6 + (n % 7) * dw, yy = y + 29 + (n / 7) * 25.f;
        auto r = D2D1::RectF(xx, yy, xx + dw - 2, yy + 23);
        if (v.selected == d || inside(v.hoverX,v.hoverY,r)) {
          p.fill(r, v.selected==d?selectedColor():hoverColor(), 4);
          p.border(r, accent(), 4);
        }
        auto idx = std::size_t((d - v.first).count());
        bool active =
            idx < v.calendarCounts.size() && v.calendarCounts[idx] != 0;
        auto numberRect=r;
        numberRect.bottom-=6;
        p.text(std::to_wstring(j + 1), numberRect, 11, active ? fg() : muted(), false, true);
        if(active){
          p.brush->SetColor(accent());
          p.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F((r.left+r.right)/2,r.bottom-3.5f),1.4f,1.4f),p.brush.Get());
        }
        r.top = std::max(r.top, gridTop);
        r.bottom = std::min(r.bottom, gridBottom);
        if (r.bottom > r.top) {
          dayRects.push_back({d, r});
          hit(v, r, [&v, d] { chooseDate(v, d); });
        }
      }
    }
  } else {
    float cw = w / std::max<std::size_t>(1, v.calendar.size()), maxRows = 0;
    auto format = wrapFormat(14);
    v.gridWrap.resize(v.calendar.size());
    // All columns use the same text width and format during this paint.
    RowHeights heights;
    for (std::size_t i = 0; i < v.calendar.size(); ++i) {
      measureRows(v.gridWrap[i], v.calendar[i], cw - 20, 14, 34, false,
                  format.Get(), false, 16.f, &heights);
      maxRows = std::max(maxRows, v.gridWrap[i].starts.back());
    }
    float total = std::max(gridBottom - gridTop, 36 + maxRows);
    v.gridLimit = std::max(0.f, total - (gridBottom - gridTop));
    v.gridOffset = std::clamp(v.gridOffset, 0.f, v.gridLimit);
    for (std::size_t i = 0; i < v.calendar.size(); ++i) {
      auto d = v.first + std::chrono::days{static_cast<long long>(i)};
      float x = l + i * cw, y = gridTop - v.gridOffset;
      auto r = D2D1::RectF(x, y, x + cw - 5, y + total - 2);
      p.fill(r,
              v.selected == d ? selectedColor() : inside(v.hoverX,v.hoverY,r)?hoverColor():surface(),
             5);
      p.border(r,
               v.selected == d ? accent() : lineColor(),
               5);
      p.text(
          std::wstring(
              dayShort(int(std::chrono::weekday{d}.iso_encoding()) - 1)) +
              L" " +
              std::to_wstring(unsigned(std::chrono::year_month_day{d}.day())),
          D2D1::RectF(x + 6, y + 3, x + cw - 8, y + 28), 15, fg(), true);
      auto &cache = v.gridWrap[i];
      for (std::size_t j = visibleRow(cache, gridTop - y - 34);
           j < v.calendar[i].size(); ++j) {
        float yy = y + 34 + cache.starts[j];
        if (yy >= gridBottom)
          break;
        auto &row = v.calendar[i][j];
        auto rr = D2D1::RectF(x + 5, yy, x + cw - 10,
                              y + 34 + cache.starts[j + 1] - 5);
        auto entry = color(0x1f1f1f, 0xf4f4f4);

        p.fill(rr, entry, 4);
        auto layout = wrapLayout(row.event.name, format.Get(), cw - 20 - (row.event.icon==EventIcon::none?0.f:16.f));
        float textX=rr.left+5, titleY=yy+(29-wrapLine(14))/2;
        p.wrapped(layout.Get(),textX,titleY,row.done?muted():fg());
        if(row.event.icon!=EventIcon::none){
          constexpr float iconSize=12;
          if(auto icon=inlineIconBounds(layout.Get(),wide(row.event.name).size(),
                                      textX,titleY,rr.right-2,iconSize))
            drawEventIcon(p,row.event.icon,icon->left,icon->top,iconSize,accent());
        }
      }
      r.top = std::max(r.top, gridTop);
      r.bottom = std::min(r.bottom, gridBottom);
      dayRects.push_back({d, r});
      hit(v, r, [&v, d] { chooseDate(v, d); });
    }
  }
  p.rt->PopAxisAlignedClip();
  scrollbar(v, p, gridTop, gridBottom, gridBottom - gridTop + v.gridLimit,
            v.gridOffset, true);
  if (v.selected) {
    float y = gridBottom + 8;
    float panelBottom=std::min(z.height-8,y+50+std::max(40.f,v.rowWrap.starts.back()));
    auto detailBg = D2D1::ColorF(palette().background);
    p.fill(D2D1::RectF(l - 8, y, right + 4, panelBottom), detailBg, 5);
    p.border(D2D1::RectF(l-8,y,right+4,panelBottom),lineColor(),5);
    p.text(dateLabel(*v.selected), D2D1::RectF(l, y + 4, right - 40, y + 36),
           15, fg());
    auto detailAdd = D2D1::RectF(right - 34, y + 4, right, y + 36);
    button(
        v, p, detailAdd, L"+",
        [&v, detailAdd] { createEvent(v, *v.selected, {}, detailAdd); }, true,
        false, 20);
    drawRows(v, p, y + 40, panelBottom - 8, 40);
  } else {
    v.scrollLimit = 0;
    v.offset = 0;
  }
}
void drawSearch(View &v, Paint &p) {
  auto z = logical(v);
  float l = left(v);
  heading(v, p, tr(L"Search", L"Поиск"));
  p.fill(D2D1::RectF(l, 66, z.width - 22, 98), color(0x1f1f1f, 0xf4f4f4), 5);
  p.border(D2D1::RectF(l, 66, z.width - 22, 98), lineColor(), 5);
  p.brush->SetColor(muted());
  p.rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(l+16,80),5,5),p.brush.Get(),1.4f);
  p.line(l+20,84,l+24,88,muted(),1.4f);
  if (v.query.empty())
    return;
  button(v,p,D2D1::RectF(z.width-53,66,z.width-23,98),L"×",[&v]{SetWindowTextW(v.searchBox,L"");search(v);},false,false,18);
  p.text(std::wstring(tr(L"Results: ", L"Результатов: ")) +
             std::to_wstring(v.hits.size()),
         D2D1::RectF(l, 108, z.width - 20, 132), 14, muted());
  float y = 140, bottom = z.height - 12, h = 68, width = z.width - 80 - l;
  auto format = wrapFormat(16, true);
  measureRows(v.searchWrap, v.hits, std::max(1.f, width - 12), 16, h, true,
              format.Get(),false,22.f);
  auto &starts = v.searchWrap.starts;
  v.scrollLimit = std::max(0.f, starts.back() - std::max(0.f, bottom - y));
  clamp(v);
  p.rt->PushAxisAlignedClip(D2D1::RectF(l, y, z.width - 12, bottom),
                            D2D1_ANTIALIAS_MODE_ALIASED);
  for (std::size_t i = visibleRow(v.searchWrap, v.offset); i < v.hits.size();
       ++i) {
    float yy = y + starts[i] - v.offset;
    if (yy >= bottom)
      break;
    auto &row = v.hits[i];
    auto card=D2D1::RectF(l,yy,z.width-22,y+starts[i+1]-v.offset-7);
    bool hovered=inside(v.hoverX,v.hoverY,card);
    p.fill(card,hovered?hoverColor():surface(),7);
    auto layout=wrapLayout(row.event.name,format.Get(),std::max(1.f,width-12-(row.event.icon==EventIcon::none?0.f:22.f)));
    float textX=l+12,titleY=yy+8;
    p.wrapped(layout.Get(),textX,titleY,fg());
    if(row.event.icon!=EventIcon::none){
      DWRITE_HIT_TEST_METRICS m{};float ix=0,iy=0;
      auto len=wide(row.event.name).size();
      if(len&&SUCCEEDED(layout->HitTestTextPosition(UINT32(len-1),TRUE,&ix,&iy,&m)))
        drawEventIcon(p,row.event.icon,textX+ix+4,titleY+iy+(m.height-17.f)/2,17.f,accent());
    }
    float extra=starts[i+1]-starts[i]-h;
    auto iso=wide(date_string(row.date));
    auto shortDate=iso.substr(8,2)+L"."+iso.substr(5,2)+L"."+iso.substr(0,4);
    p.text(shortDate+L" · "+repeatLabel(row.event.repeat),
           D2D1::RectF(textX,yy+29+extra,z.width-65,yy+51+extra),13,muted());
    float ax=card.right-20,ay=titleY+wrapLine(16)/2;
    auto arrow=hovered?accent():muted();
    p.line(ax-3,ay-5,ax+2,ay,arrow,1.5f);
    p.line(ax+2,ay,ax-3,ay+5,arrow,1.5f);
    card.top=std::max(card.top,y);card.bottom=std::min(card.bottom,bottom);
    auto d=row.date;
    if(card.bottom>card.top)
      hit(v,card,[&v,d]{
        navigate(v,Page::calendar);v.mode=Mode::month;
        {Store db(database);db.preference("calendar.mode","2");}
        v.anchor=d;v.selected=d;load(v);
      });
  }
  p.rt->PopAxisAlignedClip();
  scrollbar(v, p, y, bottom, starts.back(), v.offset);
}
void drawSettings(View &v, Paint &p) {
  auto z = logical(v);
  float l = left(v), right = std::min(z.width - 20, l + 800), x = right - 245,
        y = 66 - v.offset;
  p.text(tr(L"Settings", L"Настройки"), D2D1::RectF(l, 12, z.width - 60, 54), 25,
         fg(), true);
  auto startActions = v.actions.size();
  p.rt->PushAxisAlignedClip(D2D1::RectF(l, 65, z.width - 12, z.height - 55),
                            D2D1_ANTIALIAS_MODE_ALIASED);
  auto choice = [&](int id, const wchar_t *label,
                    std::vector<std::wstring> values, int current,
                    std::function<void(int)> set) {
    p.text(label, D2D1::RectF(l, y, x - 10, y + 32), 16, fg());
    auto summary = D2D1::RectF(x, y, right, y + 32);
    p.fill(summary,
           inside(v.hoverX, v.hoverY, summary) ? hoverColor()
                                               : color(0x1f1f1f, 0xf4f4f4),
           5);
    p.border(summary, inside(v.hoverX,v.hoverY,summary)?accent():lineColor(), 5);
    p.text(values[std::size_t(current)],
           D2D1::RectF(x + 10, y, right - 30, y + 32), 16, fg(), false, false,
           true);
    chevron(p, right - 15, y + 16, v.expanded == id, muted());
    hit(v, summary, [&v, id] { v.expanded = v.expanded == id ? -1 : id; });
    y += 43;
    if (v.expanded == id) {
      float bottom = y + 8 + 30.f * values.size();
      auto panel = D2D1::RectF(x, y - 5, right, bottom - 5);
      p.fill(panel, color(0x1f1f1f, 0xf4f4f4), 5);
      p.border(panel, lineColor(), 5);
      y -= 1;
      for (int i = 0; i < int(values.size()); ++i) {
        auto item = D2D1::RectF(x + 4, y, right - 4, y + 29);
        if (i == current || inside(v.hoverX, v.hoverY, item))
          p.fill(item, selectedColor(), 4);
        p.text(
            values[std::size_t(i)],
            D2D1::RectF(item.left + 7, item.top, item.right - 6, item.bottom),
            16, fg(), false, false, true);
        hit(v, item, [&v, set, i] {
          set(i);
          v.expanded = -1; applySettings(v);
        });
        y += 30;
      }
      y = bottom + 5;
    }
  };
  p.text(tr(L"General",L"Общие"),D2D1::RectF(l,y,right,y+24),18,fg(),true); y+=34;
  choice(1, tr(L"Language / Язык", L"Язык / Language"),
         {L"English", L"Русский"}, v.draftRu ? 1 : 0,
         [&v](int i) { v.draftRu = i != 0; });
  std::vector<std::wstring> days;
  const wchar_t *enDays[] = {L"Monday", L"Tuesday",  L"Wednesday", L"Thursday",
                             L"Friday", L"Saturday", L"Sunday"};
  const wchar_t *ruDays[] = {L"понедельник", L"вторник", L"среда",
                             L"четверг",     L"пятница", L"суббота",
                             L"воскресенье"};
  for (int i = 0; i < 7; ++i)
    days.push_back((ru ? ruDays : enDays)[i]);
  choice(2, tr(L"First weekday", L"Первый день недели"), days, v.draftWeek,
         [&v](int i) { v.draftWeek = i; });
  std::vector<std::wstring> zoneLabels{
      tr(L"Automatic (system)", L"Автоматически (система)")};
  int zoneIndex = 0;
  std::vector<std::wstring> zoneKeys{L""};
  for(int mins=-720;mins<=840;mins+=15){
    zoneKeys.push_back(L"UTC:"+std::to_wstring(mins));zoneLabels.push_back(offsetLabel(mins));
    if(v.draftTimeZone==zoneKeys.back())zoneIndex=int(zoneKeys.size())-1;
  }
  choice(3,tr(L"Time zone",L"Часовой пояс"),zoneLabels,zoneIndex,[&v,zoneKeys](int i){v.draftTimeZone=zoneKeys[std::size_t(i)];});
  auto r = D2D1::RectF(l, y, l + 22, y + 22);
  if (inside(v.hoverX, v.hoverY, D2D1::RectF(l,y,right,y+26)))
    p.fill(r, hoverColor(), 4);
  p.border(r, accent(), 4);
  if (v.draftTray) {
    p.line(l + 5, y + 5, l + 17, y + 17, fg(), 1.5f);
    p.line(l + 17, y + 5, l + 5, y + 17, fg(), 1.5f);
  }
  p.text(tr(L"Close to tray", L"При закрытии сворачивать в трей"),
         D2D1::RectF(l + 31, y - 4, right, y + 28), 16, fg());
  hit(v, D2D1::RectF(l, y, right, y + 26),
      [&v] { v.draftTray = !v.draftTray; applySettings(v); });
  y += 34;
  r = D2D1::RectF(l, y, l + 22, y + 22);
  if (inside(v.hoverX, v.hoverY, D2D1::RectF(l,y,right,y+26)))
    p.fill(r, hoverColor(), 4);
  p.border(r, accent(), 4);
  if (v.draftAuto) {
    p.line(l + 5, y + 5, l + 17, y + 17, fg(), 1.5f);
    p.line(l + 17, y + 5, l + 5, y + 17, fg(), 1.5f);
  }
  p.text(tr(L"Start with Windows", L"Запускать вместе с Windows"),
         D2D1::RectF(l + 31, y - 4, right, y + 28), 16, fg());
  hit(v, D2D1::RectF(l, y, right, y + 26),
      [&v] { v.draftAuto = !v.draftAuto; applySettings(v); });
  y += 42;
  p.line(l, y, right, y, lineColor());
  y += 14;
  p.text(tr(L"Appearance",L"Внешний вид"),D2D1::RectF(l,y,right,y+26),18,fg(),true);y+=36;
  const wchar_t* names[]={tr(L"Light",L"Светлая"),tr(L"Winter forest",L"Зимний лес"),tr(L"Forest",L"Лесная чаща"),tr(L"Slate",L"Сланец"),tr(L"Almost black",L"Почти чёрная"),tr(L"Plugsuit",L"Комбинезон"),tr(L"Phantom",L"Фантом")};
  float tw=(right-l-16)/3;
  for(int i=0;i<7;++i){float xx=l+(i%3)*(tw+8), yy=y+(i/3)*86;auto &pal=palettes[i];auto r=D2D1::RectF(xx,yy,xx+tw,yy+56);
    p.fill(r,D2D1::ColorF(pal.background),6);p.fill(D2D1::RectF(xx+3,yy+3,xx+16,yy+53),D2D1::ColorF(pal.sidebar),3);
    p.fill(D2D1::RectF(xx+22,yy+7,xx+tw*.45f,yy+10),D2D1::ColorF(pal.accent),1);
    for(int j=0;j<2;++j)p.fill(D2D1::RectF(xx+22,yy+15+17*j,xx+tw-7,yy+28+17*j),D2D1::ColorF(pal.card),4);
    p.border(r,theme==static_cast<Theme>(i)?accent():lineColor(),6,theme==static_cast<Theme>(i)?2:1);
    p.text(names[i],D2D1::RectF(xx,yy+57,xx+tw,yy+81),13,muted(),false,true);
    hit(v,D2D1::RectF(xx,yy,xx+tw,yy+81),[&v,i]{v.draftTheme=static_cast<Theme>(i);applySettings(v);});
  }
  y+=266;p.line(l,y,right,y,lineColor());y+=12;
  p.text(tr(L"Backups",L"Резервные копии"),D2D1::RectF(l,y,right,y+26),18,fg(),true);y+=36;
  button(
      v, p, D2D1::RectF(l, y, std::min(right,l+340), y + 32),
      tr(L"Create backup", L"Создать резервную копию"), [&v] { saveBackup(v); },
      true);
  y += 40;
  button(
      v, p, D2D1::RectF(l, y, std::min(right,l+340), y + 32),
      tr(L"Restore backup", L"Восстановить из копии"),
      [&v] { restoreBackup(v); }, true);
  y += 40;
  button(
      v, p, D2D1::RectF(l, y, std::min(right,l+340), y + 32),
      tr(L"Open backup folder", L"Открыть папку резервных копий"),
      [&v] { openBackups(v); }, true);
  y += 37;
  p.text(
      tr(L"Manual backups contain local data and settings.",
         L"Только ручные копии. Копия содержит локальные данные и настройки."),
      D2D1::RectF(l, y, right, y + 24), 13, secondary(v));
  y += 35;
  p.rt->PopAxisAlignedClip();
  for (std::size_t i = startActions; i < v.actions.size(); ++i) {
    auto &clipped = v.actions[i].rect;
    clipped.top = std::max(clipped.top, 65.f);
    clipped.bottom = std::min(clipped.bottom, z.height - 55);
  }
  v.scrollLimit = std::max(0.f, y + v.offset + 50 - (z.height - 55));
  clamp(v);
  scrollbar(v, p, 65, z.height - 55, z.height - 120 + v.scrollLimit, v.offset);
  auto about = fg();
  about.a = .45f;
  p.text(L"Shunxu-Tasks · 2.3.0",
         D2D1::RectF(l, z.height - 23, l+220, z.height - 9), 12, about);
  button(v,p,D2D1::RectF(l,z.height-51,l+125,z.height-27),tr(L"License",L"Лицензия"),[&v]{showLicense(v.window);},true,false,14);
}
