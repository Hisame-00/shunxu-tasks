// Compact event form and themed date/recurrence choices.
struct EditorState {
  HWND owner{}, name{}, description{};
  HFONT font{};
  ComPtr<ID2D1HwndRenderTarget> target;
  std::vector<Hit> actions;
  Date date{}, browse{};
  Repeat repeat{Repeat::until_done};
  EventIcon icon{EventIcon::none};
  unsigned weekdays{};
  CalendarRule rule{0,4,6};
  int panel{}; // 0 closed, 1 date picker, 2 recurrence choices, 3 icon choices
  UINT dpi = 96;
  float hoverX{-1}, hoverY{-1}, scroll{};
  float viewport{};
  HWND draggingField{};
  bool pressed{};
  D2D1_RECT_F pressedRect{};
  std::wstring error, manualDate;
  bool manualDateActive{};
  std::size_t dateCursor{};
  D2D1_RECT_F dateRect{};
};
EditorState form;
constexpr float editorWidth = 382, nameRight = editorWidth - 16;

constexpr std::array<Repeat, 6> repeatChoices{Repeat::until_done, Repeat::daily,
                                              Repeat::weekly, Repeat::monthly,
                                              Repeat::yearly, Repeat::rule};
float descriptionShift() { return 0.f; }

// Only ASCII date digits and the three supported separators reach the buffer.
// Keep typing and clipboard input on the same normalization path.
bool insertDateChar(std::wstring &value, std::size_t &cursor, wchar_t ch) {
  if(ch==L'.'||ch==L'/'||ch==L'\\'){
    if(cursor<value.size()&&value[cursor]==L'.'){++cursor;return true;}
    if(value.size()<10&&(cursor==2||cursor==5)){
      value.insert(cursor++,1,L'.');return true;
    }
    return false;
  }
  if(ch<L'0'||ch>L'9'||value.size()>=10||
     std::count_if(value.begin(),value.end(),[](wchar_t c){return c>=L'0'&&c<=L'9';})>=8)
    return false;
  if(cursor==value.size()&&(cursor==2||cursor==5)){value+=L'.';++cursor;}
  value.insert(cursor++,1,ch);
  return true;
}
std::optional<std::wstring> filteredDatePaste(std::wstring_view input) {
  std::wstring value;
  std::size_t cursor=0, digits=0;
  for(wchar_t ch:input){
    if(ch>=L'0'&&ch<=L'9'&&++digits>8)return std::nullopt;
    insertDateChar(value,cursor,ch);
  }
  if(!digits)return std::nullopt;
  return value;
}

float formHeight() {
  float h = 467 + (form.repeat==Repeat::rule ? 102.f : 0.f) + (form.repeat == Repeat::weekly ? 42.f : 0.f) +
            (form.error.empty() ? 0.f : 30.f);
  if (form.panel == 1)
    h += 260;
  if (form.panel == 2)
    h += 190;

  return h;
}
float formScale() { return float(form.dpi) / 96; }
std::wstring editText(HWND field) {
  int n = GetWindowTextLengthW(field);
  std::wstring value(std::size_t(n) + 1, L'\0');
  GetWindowTextW(field, value.data(), n + 1);
  value.resize(std::size_t(n));
  return value;
}
std::wstring windowsLines(std::wstring text) {
  std::wstring out;
  out.reserve(text.size());
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r'))
      out += L'\r';
    out += text[i];
  }
  return out;
}
std::string sourceText(HWND field) {
  auto value = editText(field);
  std::wstring out;
  out.reserve(value.size());
  for (std::size_t i = 0; i < value.size(); ++i) {
    if (value[i] == L'\r') {
      if (i + 1 < value.size() && value[i + 1] == L'\n')
        ++i;
      out += L'\n';
    } else
      out += value[i];
  }
  return utf8(out);
}
void formLayoutFields(HWND w) {
  RECT r{};
  GetClientRect(w, &r);
  float sc = formScale();
  form.viewport = float(r.bottom) / sc;
  form.scroll =
      std::clamp(form.scroll, 0.f, std::max(0.f, formHeight() - form.viewport));
  auto layout = [&](HWND field, float top, float bottom) {
    if (!field)
      return;
    int y = int((top - form.scroll) * sc), height = int((bottom - top) * sc),
        width = int(((field == form.name ? nameRight : editorWidth - 16) - 46) *
                    sc);
    SetWindowPos(field, nullptr, int(25 * sc), y, width, height,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    int clipTop = std::max(0, int(29 * sc) - y),
        clipBottom = std::min(height, int(r.bottom) - y);
    if (clipBottom <= clipTop) {
      ShowWindow(field, SW_HIDE);
      return;
    }
    HRGN region = CreateRectRgn(0, clipTop, width, clipBottom);
    if (!SetWindowRgn(field, region, TRUE))
      DeleteObject(region);
    ShowWindow(field, SW_SHOWNA);
  };
  layout(form.name, 79, 108);
  layout(form.description, 145 + descriptionShift(), 207 + descriptionShift());
}
void formResize(HWND w) {
  RECT r{};
  GetWindowRect(w, &r);
  MONITORINFO m{};m.cbSize=sizeof(m);
  GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &m);
  int h = std::min(int(formHeight() * formScale()),
                   int(m.rcWork.bottom - m.rcWork.top)),
      ww = int(editorWidth * formScale());
  int y = std::min(int(r.top),
                   std::max(int(m.rcWork.top), int(m.rcWork.bottom) - h));
  SetWindowPos(w, nullptr, r.left, y, ww, h, SWP_NOZORDER | SWP_NOACTIVATE);
  formLayoutFields(w);
  InvalidateRect(w, nullptr, FALSE);
}
void formSave(HWND w) {
  if(form.manualDateActive){
    try{form.date=parse_display_date(utf8(form.manualDate));}
    catch(...){form.error=tr(L"Invalid date (DD.MM.YYYY).",L"Некорректная дата (ДД.ММ.ГГГГ).");formResize(w);return;}
  }
  auto title = wide(sourceText(form.name));
  auto first = title.find_first_not_of(L" \t\r\n"),
       last = title.find_last_not_of(L" \t\r\n");
  if (first == std::wstring::npos ||
      (form.repeat == Repeat::weekly && !form.weekdays)) {
    form.error = tr(L"Enter a name and a valid recurrence.",
                    L"Введите название и корректное повторение.");
    formResize(w);
    return;
  }
  Event e{editing ? editing->id : 0,
          utf8(title.substr(first, last - first + 1)),
          form.date,
          form.repeat,
          form.repeat == Repeat::rule ? form.rule.pack() : form.repeat == Repeat::weekly ? form.weekdays : 0,
          sourceText(form.description),
          form.icon};
  {
    Store db(database);
    if (editing)
      db.edit(e, std::max(today(), editorDate));
    else
      db.add(e);
  }
  DestroyWindow(w);
  refresh();
}
const wchar_t *repeatLabel(Repeat r) {
  switch (r) {
  case Repeat::rule: return tr(L"Customizable",L"Настраиваемое");
  case Repeat::once:
    return tr(L"One-time (existing)", L"Однократно (ранее)");
  case Repeat::daily:
    return tr(L"Daily", L"Ежедневно");
  case Repeat::weekly:
    return tr(L"Weekly", L"Еженедельно");
  case Repeat::monthly:
    return tr(L"Monthly", L"Ежемесячно");
  case Repeat::yearly:
    return tr(L"Yearly", L"Ежегодно");
  case Repeat::until_done:
    return tr(L"Until completed", L"До выполнения");
  }
  return L"";
}
struct FieldScroll {
  int first{}, limit{};
  D2D1_RECT_F track{}, thumb{};
};
FieldScroll fieldScroll(HWND field, float top, float bottom) {
  FieldScroll result;
  if (!field)
    return result;
  HDC dc = GetDC(field);
  if (!dc)
    return result;
  auto font = SendMessageW(field, WM_GETFONT, 0, 0);
  HGDIOBJ old =
      font ? SelectObject(dc, reinterpret_cast<HGDIOBJ>(font)) : nullptr;
  TEXTMETRICW tm{};
  GetTextMetricsW(dc, &tm);
  if (old)
    SelectObject(dc, old);
  ReleaseDC(field, dc);
  RECT client{};
  GetClientRect(field, &client);
  int lines = int(SendMessageW(field, EM_GETLINECOUNT, 0, 0)),
      shown =
          std::max(1, int(client.bottom) /
                          std::max(1, int(tm.tmHeight + tm.tmExternalLeading)));
  result.limit = std::max(0, lines - shown);
  result.first = std::clamp(
      int(SendMessageW(field, EM_GETFIRSTVISIBLELINE, 0, 0)), 0, result.limit);
  float right = field == form.name ? nameRight : editorWidth - 16;
  result.track = D2D1::RectF(right - 16, top + 2, right - 5, bottom - 2);
  float span = result.track.bottom - result.track.top;
  float height =
      std::min(span, std::max(9.f, span * shown / std::max(1, lines)));
  float y = result.track.top +
            (result.limit ? (span - height) * result.first / result.limit : 0);
  result.thumb =
      D2D1::RectF(result.track.left + 3, y, result.track.right - 3, y + height);
  return result;
}
void drawFieldScroll(Paint &p, HWND field, float top, float bottom) {
  auto s = fieldScroll(field, top, bottom);
  if (!s.limit)
    return;
  p.fill(s.track,
         light ? D2D1::ColorF(0, 0, 0, .07f) : D2D1::ColorF(1, 1, 1, .07f), 4);
  p.fill(s.thumb, muted(), 3);
}
void moveFieldScroll(HWND w, HWND field, float y) {
  auto s = field == form.name ? fieldScroll(field, 79, 108)
                              : fieldScroll(field, 145 + descriptionShift(),
                                            207 + descriptionShift());
  if (!s.limit)
    return;
  float height = s.thumb.bottom - s.thumb.top;
  float pos =
      std::clamp((y + form.scroll - s.track.top - height / 2) /
                     std::max(1.f, s.track.bottom - s.track.top - height),
                 0.f, 1.f);
  int target = int(std::round(pos * s.limit));
  SendMessageW(field, EM_LINESCROLL, 0, target - s.first);
  InvalidateRect(w, nullptr, FALSE);
}
void drawEditor(HWND w) {
  if (!form.target) {
    graphics();
    RECT r{};
    GetClientRect(w, &r);
    if (r.right <= 0 || r.bottom <= 0)
      return;
    require(factory->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                     D2D1::PixelFormat(), float(form.dpi),
                                     float(form.dpi)),
        D2D1::HwndRenderTargetProperties(
            w, D2D1::SizeU(UINT(r.right), UINT(r.bottom))),
        form.target.GetAddressOf()));
  }
  auto rt = form.target.Get();
  rt->BeginDraw();
  rt->Clear(color(0x1f1f1f, 0xf4f4f4));
  Paint p(rt);
  form.actions.clear();
  float right = editorWidth - 16;
  auto hit = [&](D2D1_RECT_F r, std::function<void()> action) {
    form.actions.push_back({r, std::move(action)});
  };
  auto control = [&](D2D1_RECT_F r, const std::wstring &label,
                     std::function<void()> action, bool solid = false,
                     bool selected = false, bool center = true, float font=16.f) {
    bool hovered = inside(form.hoverX, form.hoverY + form.scroll, r);
    if (hovered || solid || selected)
      p.fill(r,
             selected  ? accent()
             : hovered ? hoverColor()
                       : color(0x1f1f1f, 0xf4f4f4),
             5);
    if (solid && !selected)
      p.border(r, lineColor(), 5);
    auto text = r;
    if (!center)
      text.left += 9;
    p.text(label, text, font, selected?D2D1::ColorF(palette().background):fg(), false, center);
    hit(r, std::move(action));
  };
  p.fill(D2D1::RectF(0, 0, editorWidth, 28),
         light ? D2D1::ColorF(1, 1, 1, .26f) : D2D1::ColorF(0, 0, 0, .22f));
  p.text(editing ? tr(L"Edit event", L"Редактировать событие")
                 : tr(L"Create event", L"Создать событие"),
         D2D1::RectF(10, 0, right - 32, 28), 15, fg());
  auto close = D2D1::RectF(editorWidth - 44, 0, editorWidth, 28);
  if (inside(form.hoverX, form.hoverY, close))
    p.fill(close, D2D1::ColorF(0xb73535));
  auto cross =
      inside(form.hoverX, form.hoverY, close) ? D2D1::ColorF(0xffffff) : fg();
  p.line(editorWidth - 27, 9, editorWidth - 17, 19, cross, 1.3f);
  p.line(editorWidth - 17, 9, editorWidth - 27, 19, cross, 1.3f);
  hit(close, [w] { DestroyWindow(w); });
  rt->PushAxisAlignedClip(D2D1::RectF(0, 28, editorWidth, form.viewport),
                          D2D1_ANTIALIAS_MODE_ALIASED);
  rt->SetTransform(D2D1::Matrix3x2F::Translation(0, -form.scroll));
  p.text(tr(L"Name", L"Название"), D2D1::RectF(16, 43, right, 65), 14, muted());
  p.fill(D2D1::RectF(16, 71, nameRight, 113), color(0x202428, 0xf4f5f5), 5);
  p.border(D2D1::RectF(16, 71, nameRight, 113), glassEdge(), 5);
  float shift = descriptionShift();
  p.text(tr(L"Description (optional)", L"Описание (необязательно)"),
         D2D1::RectF(16, 117 + shift, right, 139 + shift), 14, muted());
  p.fill(D2D1::RectF(16, 140 + shift, right, 213 + shift),
         color(0x202428, 0xf4f5f5), 5);
  p.border(D2D1::RectF(16, 140 + shift, right, 213 + shift), glassEdge(), 5);
  drawFieldScroll(p, form.name, 79, 108);
  drawFieldScroll(p, form.description, 145 + shift, 207 + shift);
  float y = 220 + shift;
  bool byRule=form.repeat==Repeat::rule;
  std::array<std::wstring,3> preview{};
  if(byRule){
    Event probe{0,"",form.date,Repeat::rule,form.rule.pack()};
    auto day=std::max(form.date,today());
    for(auto &entry:preview){
      while(day<=make_date(9999,12,31)&&!occurs(probe,day))day+=std::chrono::days{1};
      if(day>make_date(9999,12,31))break;
      auto iso=wide(date_string(day));
      entry=iso.substr(8)+L"."+iso.substr(5,2)+L"."+iso.substr(0,4);
      day+=std::chrono::days{1};
    }
  }
  p.text(byRule?tr(L"Next date",L"Ближайшая дата"):tr(L"Date", L"Дата"), D2D1::RectF(16, y, right, y + 24), 14, muted());
  y += 27;
  auto label = wide(date_string(form.date));
  label = label.substr(8, 2) + L"." + label.substr(5, 2) + L"." +
            label.substr(0, 4);
  float mid=(16+right)/2;
  auto dateButton = D2D1::RectF(16, y, mid-4, y + 32);
  if(byRule){
    p.fill(dateButton,surface(),5);
    p.text(preview[0],dateButton,16,accent(),true,true);
  }else{
  form.dateRect=dateButton; form.dateRect.top-=form.scroll;form.dateRect.bottom-=form.scroll;
  if(form.manualDateActive)label=form.manualDate;
  control(
      dateButton, label,
      [w] {
        form.panel = form.panel == 1 ? 0 : 1;
        if(form.manualDateActive){
          try{form.date=parse_display_date(utf8(form.manualDate));}
          catch(const std::invalid_argument&){} // Keep invalid draft until a date is chosen.
          SetFocus(w);
        }
        form.error.clear();
        form.browse = monthStart(form.date);
        formResize(w);
      },
      true, false, false);
  float cx = mid - 21, cy = y + 16;
  chevron(p,cx,cy,form.panel==1,muted());
  if(form.manualDateActive){
    bool ok=true;try{parse_display_date(utf8(form.manualDate));}catch(...){ok=false;}
    p.border(dateButton,(ok||form.manualDate.empty())?accent():D2D1::ColorF(0xd65c5c),5,1.5f);
    if(GetFocus()==w){
      float cursor=dateButton.left+9+p.textWidth(form.manualDate.substr(0,form.dateCursor),16);
      p.line(cursor,y+7,cursor,y+25,accent(),1.3f);
    }
  }
  }
  p.text(tr(L"Repeat", L"Повторение"), D2D1::RectF(mid+4, y-27, right, y-3), 14,
         muted());
  control(
      D2D1::RectF(mid+4, y, right, y + 32), repeatLabel(form.repeat),
      [w] {
        form.panel = form.panel == 2 ? 0 : 2;
        formResize(w);
      },
      true, false, false);
  chevron(p, right - 17, y + 16, form.panel == 2, muted());
  y += 39;
  if (form.panel == 1) {
    float topY = y;
    auto yr = std::chrono::year_month_day{form.browse}.year();
    p.fill(D2D1::RectF(16, y, right, y + 251), color(0x1f1f1f, 0xf4f4f4), 5);
    p.border(D2D1::RectF(16, y, right, y + 251), lineColor(), 5);
    control(D2D1::RectF(20, y + 4, 48, y + 34), L"‹", [w] {
      form.browse = shiftMonth(form.browse, -1);
      InvalidateRect(w, nullptr, FALSE);
    });
    control(D2D1::RectF(49,y+4,195,y+34),monthLabel(form.browse,false),[w]{form.browse=chooseCalendarPart(w,form.browse,false);InvalidateRect(w,nullptr,FALSE);},false,false,true,18.f);
    control(D2D1::RectF(196, y + 4, 224, y + 34), L"›", [w] {
      form.browse = shiftMonth(form.browse, 1);
      InvalidateRect(w, nullptr, FALSE);
    });
    control(D2D1::RectF(231, y + 4, 257, y + 34), L"‹", [w] {
      form.browse = shiftMonth(form.browse, -12);
      InvalidateRect(w, nullptr, FALSE);
    });
    control(D2D1::RectF(257,y+4,right-31,y+34),std::to_wstring(int(yr)),[w]{form.browse=chooseCalendarPart(w,form.browse,true);InvalidateRect(w,nullptr,FALSE);},false,false,true,18.f);
    control(D2D1::RectF(right - 30, y + 4, right - 3, y + 34), L"›", [w] {
      form.browse = shiftMonth(form.browse, 12);
      InvalidateRect(w, nullptr, FALSE);
    });
    float cw = (right - 24) / 7;
    auto first = weekStart(form.browse);
    for (int i = 0; i < 7; ++i)
      p.text(dayShort(firstWeekday + i),
             D2D1::RectF(20 + i * cw, y + 38, 20 + (i + 1) * cw, y + 60), 13,
             muted(), false, true);
    for (int i = 0; i < 42; ++i) {
      auto d = first + std::chrono::days{i};
      float x = 20 + (i % 7) * cw, yy = y + 62 + (i / 7) * 30;
      auto r = D2D1::RectF(x, yy, x + cw - 2, yy + 28);
      bool current = std::chrono::year_month_day{d}.month() ==
                     std::chrono::year_month_day{form.browse}.month();
      if (d == form.date || inside(form.hoverX, form.hoverY + form.scroll, r))
        p.fill(r, d==form.date?selectedColor():hoverColor(), 4);
      p.text(std::to_wstring(unsigned(std::chrono::year_month_day{d}.day())), r,
             15, current ? fg() : muted(), false, true);
      hit(r, [w, d] {
        form.date = d; form.manualDateActive=false; form.manualDate.clear(); form.error.clear();
        form.panel = 0;
        if (form.repeat != Repeat::weekly)
          form.weekdays = weekday_bit(d);
        formResize(w);
      });
    }
    y = topY + 260;
  }
  if (form.panel == 2) {
    auto panel = D2D1::RectF(16, y - 3, right, y + 187);
    p.fill(panel, color(0x1f1f1f, 0xf4f4f4), 5);
    p.border(panel, lineColor(), 5);
    for (auto r : repeatChoices) {
      control(
          D2D1::RectF(20, y, right - 4, y + 29), repeatLabel(r),
          [w, r] {
            if(r==Repeat::rule){
              form.manualDateActive=false;
              form.error.clear();
            }
            form.repeat = r;
            form.panel = 0;
            formResize(w);
          },
          false, form.repeat == r, false);
      y += 30;
    }
    y += 10;
  }
  if(byRule){
    auto &rule=form.rule;
    auto option=[&](float x,float end,const std::wstring& name,std::function<void()> change){
      control(D2D1::RectF(x,y,end,y+30),name+L"  ›",[w,change]{
        change();
        InvalidateRect(w,nullptr,FALSE);
      },true,false,true,14);
    };
    option(16,mid-4,rule.month?tr(L"Every year",L"Каждый год"):tr(L"Every month",L"Каждый месяц"),[]{
      form.rule.month=form.rule.month?0:unsigned(std::chrono::year_month_day{form.date}.month());
    });
    if(rule.month)option(mid+4,right,monthLabel(make_date(2000,rule.month,1),false),[]{
      form.rule.month=form.rule.month%12+1;
    });
    y+=35;
    const wchar_t* ranks[]={L"1",L"2",L"3",L"4",tr(L"Last",L"Последний")};
    const wchar_t* daysEn[]={L"Monday",L"Tuesday",L"Wednesday",L"Thursday",L"Friday",L"Saturday",L"Sunday"};
    const wchar_t* daysRu[]={L"Понедельник",L"Вторник",L"Среда",L"Четверг",L"Пятница",L"Суббота",L"Воскресенье"};
    auto day=rule.mondayBasedDay;
    auto rank=ranks[rule.order];
    if(ru&&rule.order==4){
      if(day==6)rank=L"Последнее";
      if(day==2||day==4||day==5)rank=L"Последняя";
    }
    option(16,mid-4,rank,[]{form.rule.order=(form.rule.order+1)%5;});
    option(mid+4,right,(ru?daysRu:daysEn)[day],[]{form.rule.mondayBasedDay=(form.rule.mondayBasedDay+1)%7;});
    y+=34;
    for(int i=0;i<3;++i){
      float dx=(right-16)/3;
      p.text(preview[i],D2D1::RectF(16+i*dx,y,16+(i+1)*dx,y+24),14,i?muted():accent(),false,true);
    }
    y+=33;
  }
  if (form.repeat == Repeat::weekly) {
    for (int i = 0; i < 7; ++i) {
      float x = 16 + i * 50.f;
      auto mark = D2D1::RectF(x, y, x + 21, y + 21);
      if (inside(form.hoverX, form.hoverY + form.scroll, mark))
        p.fill(mark, hoverColor(), 4);
      p.border(mark, accent(), 3);
      if (form.weekdays & (1u << i)) {
        p.line(x + 5, y + 5, x + 16, y + 16, fg(), 1.5f);
        p.line(x + 16, y + 5, x + 5, y + 16, fg(), 1.5f);
      }
      p.text(dayShort(i), D2D1::RectF(x + 24, y, x + 49, y + 21), 13, fg());
      hit(D2D1::RectF(x, y, x + 49, y + 21), [w, i] {
        form.weekdays ^= 1u << i;
        InvalidateRect(w, nullptr, FALSE);
      });
    }
    y += 42;
  }
  p.text(tr(L"Symbol",L"Символ"),D2D1::RectF(16,y,right,y+24),14,muted());y+=27;
  float step=(right-16)/6;
  for(int i=0;i<eventIconCount;++i){
    auto icon=static_cast<EventIcon>(i);float xx=16+(i%6)*step, yy=y+(i/6)*34;
    auto r=D2D1::RectF(xx,yy,xx+step-4,yy+30);
    p.fill(r,form.icon==icon?selectedColor():inside(form.hoverX,form.hoverY+form.scroll,r)?hoverColor():surface(),5);
    if(form.icon==icon)p.border(r,accent(),5);
    float x=(r.left+r.right)/2-8;
    if(i==0){p.brush->SetColor(accent());p.rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x+8,yy+15),7,7),p.brush.Get(),1.4f);p.line(x+3,yy+10,x+13,yy+20,accent(),1.4f);}
    else drawEventIcon(p,icon,x,yy+7,16,accent());
    hit(r,[w,icon]{form.icon=icon;InvalidateRect(w,nullptr,FALSE);});
  }
  y+=110;
  if (!form.error.empty()) {
    p.text(form.error, D2D1::RectF(16, y, right, y + 25), 13, fg());
    y += 30;
  }
  auto apply = tr(L"Save",L"Сохранить");
  auto cancel = tr(L"Cancel", L"Отмена");
  float applyWidth = std::max(92.f, p.textWidth(apply, 16) + 26),
        cancelWidth = std::max(82.f, p.textWidth(cancel, 16) + 26);
  control(D2D1::RectF(right - applyWidth - 6 - cancelWidth, y,
                      right - applyWidth - 6, y + 32),
          cancel, [w] { DestroyWindow(w); });
  control(
      D2D1::RectF(right - applyWidth, y, right, y + 32), apply,
      [w] { formSave(w); }, false, true);
  rt->SetTransform(D2D1::Matrix3x2F::Identity());
  rt->PopAxisAlignedClip();
  for (auto &action : form.actions) {
    if (action.rect.top >= 28) {
      action.rect.top = std::max(28.f, action.rect.top - form.scroll);
      action.rect.bottom =
          std::min(form.viewport, action.rect.bottom - form.scroll);
    }
  }
  auto hr = rt->EndDraw();
  if (hr == D2DERR_RECREATE_TARGET) {
    form.target.Reset();
  } else
    require(hr);
}
LRESULT CALLBACK editorProc(HWND w, UINT message, WPARAM wp, LPARAM lp) {
  try {
    switch (message) {
    case WM_CREATE: {
      form.dpi = GetDpiForWindow(w);
      if (!form.dpi)
        form.dpi = 96;
      auto sc = formScale();
      form.font =
          CreateFontW(-int(16 * sc), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                      CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
      form.name = CreateWindowExW(
          0, L"EDIT", editing ? windowsLines(wide(editing->name)).c_str() : L"",
          WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL |
              ES_WANTRETURN,
          int(25 * sc), int(76 * sc), int((editorWidth - 50) * sc),
          int(32 * sc), w, nullptr, instance, nullptr);
      form.description = CreateWindowExW(
          0, L"EDIT",
          editing ? windowsLines(wide(editing->description)).c_str() : L"",
          WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL |
              ES_WANTRETURN,
          int(25 * sc), int(145 * sc), int((editorWidth - 50) * sc),
          int(62 * sc), w, nullptr, instance, nullptr);
      if (!form.name || !form.description)
        return -1;
      for (HWND field : {form.name, form.description}) {
        installEditShortcuts(field);
        SendMessageW(field, WM_SETFONT, reinterpret_cast<WPARAM>(form.font),
                     TRUE);
        SendMessageW(field, EM_SETLIMITTEXT, 0x7ffffffe, 0);
        auto n = GetWindowTextLengthW(field);
        SendMessageW(field, EM_SETSEL, n, n);
      }
      formLayoutFields(w);
      SetFocus(form.name);
      return 0;
    }
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      BeginPaint(w, &ps);
      try {
        drawEditor(w);
      } catch (...) {
        ++renderFailures;
        form.target.Reset();
      }
      EndPaint(w, &ps);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_MOVE:
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    case WM_DPICHANGED: {
      form.dpi = HIWORD(wp);
      form.target.Reset();
      auto old = form.font;
      auto sc = formScale();
      form.font =
          CreateFontW(-int(16 * sc), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                      CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
      for (HWND field : {form.name, form.description})
        if (field)
          SendMessageW(field, WM_SETFONT, reinterpret_cast<WPARAM>(form.font),
                       TRUE);
      if (old)
        DeleteObject(old);
      auto r = reinterpret_cast<RECT *>(lp);
      SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left,
                   r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      formResize(w);
      return 0;
    }
    case WM_SIZE:
      if (form.target && LOWORD(lp) && HIWORD(lp) &&
          FAILED(form.target->Resize(D2D1::SizeU(LOWORD(lp), HIWORD(lp))))) {
        form.target.Reset();
      }
      formLayoutFields(w);
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    case WM_MOUSEWHEEL:
      form.scroll = std::clamp(
          form.scroll - float(GET_WHEEL_DELTA_WPARAM(wp)) / WHEEL_DELTA * 55.f,
          0.f, std::max(0.f, formHeight() - form.viewport));
      formLayoutFields(w);
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    case WM_MOUSEMOVE: {
      if (form.draggingField) {
        moveFieldScroll(w, form.draggingField, GET_Y_LPARAM(lp) / formScale());
        return 0;
      }
      form.hoverX = GET_X_LPARAM(lp) / formScale();
      form.hoverY = GET_Y_LPARAM(lp) / formScale();
      TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, w, 0};
      TrackMouseEvent(&t);
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    }
    case WM_MOUSELEAVE:
      form.hoverX = form.hoverY = -1;
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    case WM_LBUTTONDBLCLK:
      if(form.repeat!=Repeat::rule && GET_Y_LPARAM(lp)/formScale()>=28 && GET_Y_LPARAM(lp)/formScale()<form.viewport &&
         inside(GET_X_LPARAM(lp)/formScale(),GET_Y_LPARAM(lp)/formScale(),form.dateRect)){
        form.manualDateActive=true;form.manualDate.clear();form.dateCursor=0;
        form.panel=0;form.pressed=false;form.error.clear();SetFocus(w);formResize(w);return 0;
      }
      [[fallthrough]];
    case WM_LBUTTONDOWN: {
      form.pressed = false;
      POINT pos{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      if (guardedDown(w, pos))
        return 0;
      float x = pos.x / formScale(), y = pos.y / formScale();
      if (y >= 28)
        for (HWND field : {form.name, form.description}) {
          auto s = field == form.name
                       ? fieldScroll(field, 79, 108)
                       : fieldScroll(field, 145 + descriptionShift(),
                                     207 + descriptionShift());
          if (s.limit && inside(x, y + form.scroll, s.track)) {
            form.draggingField = field;
            SetCapture(w);
            moveFieldScroll(w, field, y);
            return 0;
          }
        }
      for (auto i = form.actions.rbegin(); i != form.actions.rend(); ++i)
        if (inside(x, y, i->rect)) {
          form.pressed = true;
          form.pressedRect = i->rect;
          break;
        }
      return 0;
    }
    case WM_CAPTURECHANGED:
      form.draggingField = nullptr;
      form.pressed = false;
      return 0;
    case WM_LBUTTONUP: {
      if (form.draggingField) {
        form.draggingField = nullptr;
        ReleaseCapture();
        return 0;
      }
      if (!form.pressed)
        return 0;
      form.pressed = false;
      float x = GET_X_LPARAM(lp) / formScale(),
            y = GET_Y_LPARAM(lp) / formScale();
      if (!inside(x, y, form.pressedRect))
        return 0;
      for (auto i = form.actions.rbegin(); i != form.actions.rend(); ++i)
        if (inside(x, y, i->rect) && i->rect.left == form.pressedRect.left &&
            i->rect.top == form.pressedRect.top &&
            i->rect.right == form.pressedRect.right &&
            i->rect.bottom == form.pressedRect.bottom) {
          auto action = i->run;
          int oldPanel = form.panel;
          action();
          if (IsWindow(w) && oldPanel != form.panel)
            guardAfterPopup(w);
          break;
        }
      if (IsWindow(w))
        InvalidateRect(w, nullptr, FALSE);
      return 0;
    }
    case WM_NCHITTEST: {
      POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      ScreenToClient(w, &p);
      if (p.y < 28 * formScale() && p.x < (editorWidth - 44) * formScale())
        return HTCAPTION;
      return HTCLIENT;
    }
    case WM_COMMAND:
      if (HIWORD(wp) == EN_CHANGE || HIWORD(wp) == EN_VSCROLL)
        InvalidateRect(w, nullptr, FALSE);
      break;
    case WM_CTLCOLOREDIT: {
      auto dc = reinterpret_cast<HDC>(wp);
      auto bg = gdiColor(palette().card);
      SetTextColor(dc, gdiColor(palette().text));
      SetBkColor(dc, bg);
      SetDCBrushColor(dc, bg);
      return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
    }
    case WM_KEYDOWN:
      if(form.manualDateActive){
        if(wp==VK_LEFT){if(form.dateCursor)--form.dateCursor;}
        else if(wp==VK_RIGHT)form.dateCursor=std::min(form.manualDate.size(),form.dateCursor+1);
        else if(wp==VK_HOME)form.dateCursor=0;
        else if(wp==VK_END)form.dateCursor=form.manualDate.size();
        else if(wp==VK_DELETE){if(form.dateCursor<form.manualDate.size())form.manualDate.erase(form.dateCursor,1);}
        else break;
        InvalidateRect(w,nullptr,FALSE);return 0;
      }break;
    case WM_UNICHAR:
      if(wp==UNICODE_NOCHAR)return TRUE;
      [[fallthrough]];
    case WM_CHAR:
      if(form.manualDateActive){
        auto &value=form.manualDate;
        auto &cursor=form.dateCursor;
        bool changed=false;
        if(wp==VK_BACK&&cursor>0){value.erase(--cursor,1);changed=true;}
        else if(wp==22){ // Ctrl+V: ignore unsupported characters in clipboard text.
          if(OpenClipboard(w)){
            if(auto data=GetClipboardData(CF_UNICODETEXT)){
              if(auto raw=static_cast<const wchar_t*>(GlobalLock(data))){
                auto limit=GlobalSize(data)/sizeof(wchar_t);
                auto end=std::find(raw,raw+limit,L'\0');
                if(auto pasted=filteredDatePaste(std::wstring_view(raw,std::size_t(end-raw)))){
                  value=std::move(*pasted);cursor=value.size();changed=true;
                }
                GlobalUnlock(data);
              }
            }
            CloseClipboard();
          }
        }
        else if(wp<=0x7f)changed=insertDateChar(value,cursor,wchar_t(wp));
        // Ignore letters, unsupported punctuation, and non-ASCII input
        // without changing the current date or moving the caret.
        if(changed)InvalidateRect(w,nullptr,FALSE);
        return 0;
      }break;
    case WM_CLOSE:
      DestroyWindow(w);
      return 0;
    case WM_DESTROY: {
      HWND owner = form.owner;
      form.target.Reset();
      if (form.font)
        DeleteObject(form.font);
      form = EditorState{};
      editor = nullptr;
      editing.reset();
      if (owner && IsWindow(owner)) {
        guardAfterPopup(owner);

        SetForegroundWindow(owner);
      }
      releaseGraphics();
      return 0;
    }
    }
  } catch (...) {
    if (message == WM_CREATE)
      return -1;
    form.error = tr(L"Could not save event.", L"Не удалось сохранить событие.");
    formResize(w);
    return 0;
  }
  return DefWindowProcW(w, message, wp, lp);
}
void createEvent(View &v, Date date, std::optional<Event> event,
                 std::optional<D2D1_RECT_F> location) {
  if (editor) {
    SetForegroundWindow(editor);
    return;
  }
  editing = std::move(event);
  editorDate = date;
  form = EditorState{};
  form.owner = v.window;
  form.date = editing ? editing->start : date;
  form.repeat = editing ? editing->repeat : Repeat::until_done;
  form.rule = editing && editing->repeat==Repeat::rule
    ? CalendarRule::unpack(editing->weekdays)
    : CalendarRule{unsigned(std::chrono::year_month_day{form.date}.month()),4,6};
  form.icon = editing ? editing->icon : EventIcon::none;
  form.weekdays = editing && editing->repeat == Repeat::weekly
                      ? editing->weekdays
                      : weekday_bit(form.date);
  form.dpi = v.dpi;
  auto anchor = location.value_or(addRect(v));
  POINT pos{LONG(anchor.right * scale(v)),
            LONG((anchor.bottom + 28) * scale(v) + 5)};
  ClientToScreen(v.window, &pos);
  int ww = int(editorWidth * formScale()), h = int(formHeight() * formScale());
  MONITORINFO m{};m.cbSize=sizeof(m);
  GetMonitorInfoW(MonitorFromWindow(v.window, MONITOR_DEFAULTTONEAREST), &m);
  h = std::min(h, int(m.rcWork.bottom - m.rcWork.top));
  int x = std::clamp(int(pos.x) - ww, int(m.rcWork.left),
                     std::max(int(m.rcWork.left), int(m.rcWork.right) - ww));
  int y = std::clamp(int(pos.y), int(m.rcWork.top),
                     std::max(int(m.rcWork.top), int(m.rcWork.bottom) - h));
  editor = CreateWindowExW(WS_EX_TOOLWINDOW, editorClass, L"顺序 Tasks",
                           WS_POPUP | WS_CLIPCHILDREN, x, y, ww, h, v.window,
                           nullptr, instance, nullptr);
  if (editor) {
    DWORD corner = 2;
    DwmSetWindowAttribute(editor, 33, &corner, sizeof(corner));
    applyWindowBrand(editor);

    ShowWindow(editor, SW_SHOW);
    SetFocus(form.name);
    auto n = GetWindowTextLengthW(form.name);
    SendMessageW(form.name, EM_SETSEL, n, n);
  } else
    error(v.window);
}

bool handleEditorKey(const MSG &msg, bool shift, bool control) {
  if (!editor || (msg.hwnd != editor && !IsChild(editor, msg.hwnd)) ||
      msg.message != WM_KEYDOWN)
    return false;
  if (msg.wParam == VK_ESCAPE) {
    DestroyWindow(editor);
    return true;
  }
  if (msg.wParam != VK_RETURN)
    return false;
  if ((msg.hwnd == form.name || msg.hwnd == form.description) &&
      (shift || (msg.hwnd == form.description && !control))) {
    SendMessageW(msg.hwnd, EM_REPLACESEL, TRUE,
                 reinterpret_cast<LPARAM>(L"\r\n"));
    return true;
  }
  try {
    formSave(editor);
  } catch (...) {
    error(editor);
  }
  return true;
}
