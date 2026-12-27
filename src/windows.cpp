// Apache-2.0 — native Windows presentation, initial milestone.
#include <windows.h>
#include "markdown.hpp"
#include "store.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <commctrl.h>
#include <commdlg.h>
#include <cstdio>
#include <cwchar>
#include <cwctype>
#include <d2d1.h>
#include <dwmapi.h>
#include <dwrite.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <propkey.h>
#include <propsys.h>
#include <propvarutil.h>
#include <shellapi.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <uxtheme.h>
#include <vector>
#include <windowsx.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;
using namespace shunxu;
namespace {
constexpr UINT trayMessage = WM_APP + 10, activateMessage = WM_APP + 11;
constexpr wchar_t hostClass[] = L"ShunxuNativeHost",
                  viewClass[] = L"ShunxuNativeView",
                  editorClass[] = L"ShunxuNativeEditor";
HINSTANCE instance;
HWND host = nullptr, editor = nullptr;
HANDLE lockFile = INVALID_HANDLE_VALUE;
std::filesystem::path home, database;
std::wstring executablePath, taskbarId;
NOTIFYICONDATAW tray{};
bool trayReady = false, light = false, ru = false, closeToTray = true;
bool popupActive = false;
enum class Theme { light, winter, forest, slate, black, plugsuit, phantom };
struct Palette { unsigned background, sidebar, card, border, accent, text, muted; };
constexpr Palette palettes[] = {
    {0xE9EDF2,0xD3DAE3,0xFFFFFF,0xC2CAD5,0x24569C,0x10151D,0x4B5565},
    {0x0B1926,0x101F30,0x1A3045,0x243E54,0x85D9F5,0xF0F7FF,0xA6C1D5},
    {0x141B15,0x1B251C,0x263529,0x304333,0xB4D48C,0xEDF3E7,0xA6B59E},
    {0x101319,0x191F28,0x2B3543,0x3D4B5D,0xA9D0FA,0xF8FAFF,0xB5C2D3},
    {0x09090B,0x111115,0x1C1C23,0x2D2D36,0xD9BF35,0xE2E0E5,0x96949F},
    {0xE5E5EC,0x222432,0xF9F9FC,0xBEC1CD,0xB83C43,0x252735,0x656878},
    {0x0B0B11,0x14141D,0x1C1D29,0x303342,0x83B39B,0xD9DBE6,0x818497}
};
constexpr const char* themeKeys[] = {"LIGHT","WINTER","FOREST","SLATE","BLACK","PLUGSUIT","PHANTOM"};
Theme theme = Theme::slate;
const Palette &palette(){return palettes[int(theme)];}
COLORREF gdiColor(unsigned c){return RGB((c>>16)&255,(c>>8)&255,c&255);}

int renderFailures = 0;
UINT taskbarCreated{};
HICON trayGlyph{}, brandLarge{}, brandSmall{};
int firstWeekday = 0;
bool autostart = false;
std::optional<Event> editing;
Date editorDate{};
ComPtr<ID2D1Factory> factory;
std::array<ComPtr<ID2D1PathGeometry>, eventIconCount> symbolPaths;
ComPtr<ID2D1StrokeStyle> symbolStroke;
ComPtr<IDWriteFactory> writing;
struct CachedFormat {
  float size;
  bool bold, center, cjk, russian, trim;
  ComPtr<IDWriteTextFormat> format;
};
std::vector<CachedFormat> textFormats;
enum class Page { today, calendar, search, settings };
enum class Mode { day, week, month, year };
struct Hit {
  D2D1_RECT_F rect;
  std::function<void()> run;
};
// Cache only row offsets, not DirectWrite layouts. Rebuild on data/width
// changes.
struct WrapCache {
  float width{}, font{}, minimum{};
  bool bold{}, russian{}, descriptions{};
  float iconReserve{};
  std::vector<float> starts;
};
struct View {
  HWND window{};
  Date date{};
  std::vector<Occurrence> rows;
  ComPtr<ID2D1HwndRenderTarget> target;
  float offset{}, hoverX{-1}, hoverY{-1};
  float scrollGoal{}, gridGoal{};
  bool scrolling{};
  int chromeHover = -1;
  struct ScrollTrack {
    float top{}, bottom{}, thumb{}, length{};
    bool grid{};
  };
  std::vector<ScrollTrack> scrollTracks;
  bool draggingScroll{}, dragGrid{};
  float dragStartY{}, dragStartOffset{}, dragTravel{}, dragLimit{};
  HFONT searchFont{};
  std::vector<std::pair<std::size_t, D2D1_RECT_F>> taskRects;
  std::optional<std::size_t> dragTask, dropTask;
  float listTop{}, listBottom{}, grabY{};
  ULONGLONG dragTick{};
  bool dragMoved{}, dragDirty{};
  float dragPressX{}, dragPressY{}, dragPointerX{}, dragPointerY{};
  bool leftPressed{};
  POINT pressPoint{};
  D2D1_RECT_F pressedRect{};
  bool pressedAction{};
  UINT dpi = 96;
  Page page = Page::today;
  Mode mode = Mode::month;
  Date anchor{}, first{};
  std::optional<Date> selected;
  std::vector<std::vector<Occurrence>> calendar;
  std::vector<std::size_t> calendarCounts;
  std::vector<Occurrence> hits;
  WrapCache rowWrap, searchWrap;
  std::vector<WrapCache> gridWrap;
  std::vector<Hit> actions;
  std::map<std::tuple<std::int64_t, Date, std::size_t>, float> tableOffsets;
  HWND searchBox{};
  bool draftAuto{};
  float gridOffset{}, gridLimit{}, detailTop{}, scrollLimit{};
  std::wstring query;
  std::wstring draftTimeZone;
  Theme draftTheme{Theme::slate};
  bool draftRu{}, draftTray{true};
  int draftWeek{}, expanded{-1};
};
View mainView{};
std::wstring timeZoneKey;
std::vector<DYNAMIC_TIME_ZONE_INFORMATION> timeZones;
void loadTimeZones() {
  timeZones.clear();
  for (DWORD i = 0;; ++i) {
    DYNAMIC_TIME_ZONE_INFORMATION zone{};
    if (EnumDynamicTimeZoneInformation(i, &zone) != ERROR_SUCCESS)
      break;
    timeZones.push_back(zone);
  }
}
std::wstring wide(const std::string &value) {
  if (value.empty())
    return {};
  int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                              int(value.size()), nullptr, 0);
  if (!n)
    throw std::runtime_error("Invalid UTF-8");
  std::wstring result(n, L'\0');
  MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                      int(value.size()), result.data(), n);
  return result;
}
std::string utf8(const std::wstring &value) {
  if (value.empty())
    return {};
  int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
                              int(value.size()), nullptr, 0, nullptr, nullptr);
  if (!n)
    throw std::runtime_error("Invalid UTF-16");
  std::string result(n, '\0');
  WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(),
                      int(value.size()), result.data(), n, nullptr, nullptr);
  return result;
}
const wchar_t *tr(const wchar_t *en, const wchar_t *russian) {
  return ru ? russian : en;
}
void require(HRESULT hr) {
  if (FAILED(hr))
    throw std::runtime_error("Windows graphics operation failed");
}
std::optional<int> fixedOffset(const std::wstring &key){
  if(key.rfind(L"UTC:",0)!=0)return {};
  try{std::size_t n=0;auto value=std::stoi(key.substr(4),&n);if(n==key.size()-4&&value>=-720&&value<=840&&value%15==0)return value;}catch(...){}
  return {};
}
std::wstring offsetLabel(int mins){
  wchar_t b[24]{};swprintf(b,24,L"UTC%c%02d:%02d",mins<0?L'-':L'+',std::abs(mins)/60,std::abs(mins)%60);return b;
}
std::wstring migrateZone(const std::wstring &key){
  if(key.empty()||fixedOffset(key))return key;
  for(auto &zone:timeZones)if(key==zone.TimeZoneKeyName){
    SYSTEMTIME utc{},local{}; FILETIME a{},b{};GetSystemTime(&utc);
    if(SystemTimeToTzSpecificLocalTimeEx(&zone,&utc,&local)&&SystemTimeToFileTime(&utc,&a)&&SystemTimeToFileTime(&local,&b)){
      ULARGE_INTEGER x{},y{};x.LowPart=a.dwLowDateTime;x.HighPart=a.dwHighDateTime;y.LowPart=b.dwLowDateTime;y.HighPart=b.dwHighDateTime;
      int mins=int((static_cast<long long>(y.QuadPart)-static_cast<long long>(x.QuadPart))/600000000LL);
      if(mins>=-720&&mins<=840&&mins%15==0)return L"UTC:"+std::to_wstring(mins);
    }
  }
  return {};
}
Date today() {
  SYSTEMTIME time{};GetLocalTime(&time);
  if(auto offset=fixedOffset(timeZoneKey)){
    SYSTEMTIME utc{};FILETIME file{};GetSystemTime(&utc);
    if(SystemTimeToFileTime(&utc,&file)){
      ULARGE_INTEGER ticks{};ticks.LowPart=file.dwLowDateTime;ticks.HighPart=file.dwHighDateTime;
      ticks.QuadPart=static_cast<ULONGLONG>(static_cast<long long>(ticks.QuadPart)+static_cast<long long>(*offset)*600000000LL);
      file.dwLowDateTime=ticks.LowPart;file.dwHighDateTime=ticks.HighPart;FileTimeToSystemTime(&file,&time);
    }
  }
  return make_date(time.wYear,time.wMonth,time.wDay);
}
std::wstring dateLabel(Date date) {
  auto d = std::chrono::year_month_day{date};
  SYSTEMTIME s{};
  s.wYear = WORD(int(d.year()));
  s.wMonth = WORD(unsigned(d.month()));
  s.wDay = WORD(unsigned(d.day()));
  wchar_t result[128]{};
  if (GetDateFormatEx(ru ? L"ru-RU" : L"en-US", DATE_LONGDATE, &s, nullptr,
                      result, 128, nullptr))
    return result;
  return wide(date_string(date));
}
void info(HWND owner, const std::wstring &message);
bool confirm(HWND owner, const std::wstring &message);
int themedMenu(HWND owner, POINT point,
               const std::vector<std::pair<int, std::wstring>> &entries,
               bool alignRight = false);
int chooseNumber(HWND owner,int first,int last,int current,const std::function<std::wstring(int)> &label);
struct ClickGuard {
  HWND owner{};
  ULONGLONG until{};
  POINT point{};
} clickGuard;
void guardAfterPopup(HWND owner) {
  if (!owner)
    return;
  POINT point{};
  GetCursorPos(&point);
  clickGuard = {owner, GetTickCount64() + 200, point};
}
bool guardedDown(HWND owner, POINT client) {
  if (clickGuard.owner != owner || GetTickCount64() > clickGuard.until)
    return false;
  ClientToScreen(owner, &client);
  return std::abs(client.x - clickGuard.point.x) <=
             std::max(4, GetSystemMetrics(SM_CXDOUBLECLK)) &&
         std::abs(client.y - clickGuard.point.y) <=
             std::max(4, GetSystemMetrics(SM_CYDOUBLECLK));
}
void error(HWND owner) {
  info(owner, tr(L"The operation could not be completed.",
                 L"Не удалось выполнить операцию."));
}
void graphics() {
  if (!factory)
    require(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                              factory.GetAddressOf()));
  if (!writing)
    require(DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown **>(writing.GetAddressOf())));
}
void releaseGraphics() {
  if (mainView.window || editor)
    return;
  mainView.target.Reset();
  std::vector<CachedFormat>().swap(textFormats);
  writing.Reset();
  for (auto &path : symbolPaths) path.Reset();
  symbolStroke.Reset();
  factory.Reset();
}
Date weekStart(Date d) {
  return d - std::chrono::days{(int(std::chrono::weekday{d}.iso_encoding()) -
                                1 - firstWeekday + 7) %
                               7};
}
Date monthStart(Date d) {
  auto x = std::chrono::year_month_day{d};
  return Date{x.year() / x.month() / 1};
}
Date shiftMonth(Date d, int n) {
  auto x = std::chrono::year_month_day{monthStart(d)} + std::chrono::months{n};
  return Date{x};
}
void load(View &v) {
  if (v.dragTask) {
    if(v.window)KillTimer(v.window,5);
    v.dragTask.reset();
    v.dropTask.reset();
    if (GetCapture() == v.window)
      ReleaseCapture();
  }
  Store db(database);
  v.date = today();
  v.rowWrap = {};
  v.gridWrap.clear();
  v.tableOffsets.clear();
  if (v.page == Page::today) {
    v.rows = db.day(v.date, true, v.date);
  } else if (v.page != Page::calendar) {
    std::vector<Occurrence>().swap(v.rows);
  }
  if (v.page == Page::calendar) {
    auto first = v.anchor, last = v.anchor;
    if (v.mode == Mode::week) {
      first = weekStart(first);
      last = first + std::chrono::days{6};
    }
    if (v.mode == Mode::month) {
      first = weekStart(monthStart(v.anchor));
      last = weekStart(shiftMonth(v.anchor, 1) - std::chrono::days{1}) +
             std::chrono::days{6};
    }
    if (v.mode == Mode::year) {
      auto y = std::chrono::year_month_day{v.anchor}.year();
      first = Date{y / 1 / 1};
      last = Date{y / 12 / 31};
    }
    v.first = first;
    if (v.mode == Mode::month || v.mode == Mode::year) {
      v.calendarCounts = db.occurrenceCounts(first, last, v.date);
      v.calendar.clear();
    } else {
      v.calendar = db.range(first, last, false, v.date);
      v.calendarCounts.clear();
    }
    v.rows = v.selected ? db.day(*v.selected, true, v.date)
                        : std::vector<Occurrence>{};
  }
  if (v.window)
    InvalidateRect(v.window, nullptr, FALSE);
}
void search(View &v);
void refresh() {
  if (mainView.window) {
    load(mainView);
    if (mainView.page == Page::search && mainView.searchBox)
      search(mainView);
  }
}
D2D1_COLOR_F color(unsigned dark, unsigned bright) {
  (void)bright;
  auto &p = palette();
  switch(dark){
  case 0xeeeeee: return D2D1::ColorF(p.text);
  case 0x222222: return D2D1::ColorF(p.background);
  case 0x171717: return D2D1::ColorF(p.sidebar);
  case 0x414141: return D2D1::ColorF(p.border);
  case 0x383838: return D2D1::ColorF(p.border);
  default: return D2D1::ColorF(p.card);
  }
}
struct Paint {
  ID2D1RenderTarget *rt;
  ComPtr<ID2D1SolidColorBrush> brush;
  explicit Paint(ID2D1RenderTarget *target) : rt(target) {
    require(rt->CreateSolidColorBrush(color(0xeeeeee, 0x252525),
                                      brush.GetAddressOf()));
  }
  void fill(D2D1_RECT_F r, D2D1_COLOR_F c, float radius = 0) {
    brush->SetColor(c);
    if (radius)
      rt->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius),
                               brush.Get());
    else
      rt->FillRectangle(r, brush.Get());
  }
  void border(D2D1_RECT_F r, D2D1_COLOR_F c, float radius = 4,
              float width = 1) {
    brush->SetColor(c);
    if (radius > 0)
      rt->DrawRoundedRectangle(D2D1::RoundedRect(r, radius, radius),
                               brush.Get(), width);
    else
      rt->DrawRectangle(r, brush.Get(), width);
  }
  void line(float x, float y, float a, float b, D2D1_COLOR_F c,
            float width = 1) {
    brush->SetColor(c);
    rt->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(a, b), brush.Get(), width);
  }
  void wrapped(IDWriteTextLayout *layout, float x, float y, D2D1_COLOR_F c) {

    brush->SetColor(c);
    rt->DrawTextLayout(D2D1::Point2F(x, y), layout, brush.Get(),
                       D2D1_DRAW_TEXT_OPTIONS_CLIP);
  }
  float textWidth(const std::wstring &s, float size) {
    ComPtr<IDWriteTextFormat> fmt;
    ComPtr<IDWriteTextLayout> layout;
    require(writing->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size,
        ru ? L"ru-RU" : L"en-US", fmt.GetAddressOf()));
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    require(writing->CreateTextLayout(s.data(), UINT32(s.size()), fmt.Get(),
                                      100000.f, 1000.f, layout.GetAddressOf()));
    DWRITE_TEXT_METRICS m{};
    require(layout->GetMetrics(&m));
    return m.widthIncludingTrailingWhitespace;
  }
  void text(const std::wstring &s, D2D1_RECT_F r, float size, D2D1_COLOR_F c,
            bool bold = false, bool center = false, bool trim = false) {

    if (r.right <= r.left || r.bottom <= r.top || s.empty())
      return;
    bool cjk = s == L"顺序 Tasks";
    auto found = std::find_if(
        textFormats.begin(), textFormats.end(), [&](const auto &a) {
          return a.size == size && a.bold == bold && a.center == center &&
                 a.cjk == cjk && a.russian == ru && a.trim == trim;
        });
    if (found == textFormats.end()) {
      CachedFormat cached{size, bold, center, cjk, ru, trim, {}};
      require(writing->CreateTextFormat(
          cjk ? L"Microsoft YaHei UI" : L"Segoe UI", nullptr,
          bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
          DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size,
          ru ? L"ru-RU" : L"en-US", cached.format.GetAddressOf()));
      require(cached.format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
      require(cached.format->SetParagraphAlignment(
          DWRITE_PARAGRAPH_ALIGNMENT_CENTER));
      if (center)
        require(cached.format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER));
      if (trim) {
        DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        ComPtr<IDWriteInlineObject> sign;
        require(writing->CreateEllipsisTrimmingSign(cached.format.Get(),
                                                    sign.GetAddressOf()));
        require(cached.format->SetTrimming(&trimming, sign.Get()));
      }
      if (textFormats.size() >= 64)
        textFormats.clear();
      textFormats.push_back(std::move(cached));
      found = std::prev(textFormats.end());
    }

    brush->SetColor(c);
    rt->DrawText(s.data(), UINT32(s.size()), found->format.Get(), r,
                 brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
  }
};
// Standard Win32 EDIT has legacy Ctrl+Backspace and Ctrl+A behavior.
// Handle their translated characters exactly once and keep native undo/IME.
bool editShortcut(HWND w, WPARAM ch) {
  if (ch == 1) {
    SendMessageW(w, EM_SETSEL, 0, -1);
    return true;
  }
  if (ch != 127)
    return false;
  DWORD start = 0, end = 0;
  SendMessageW(w, EM_GETSEL, reinterpret_cast<WPARAM>(&start),
               reinterpret_cast<LPARAM>(&end));
  int n = GetWindowTextLengthW(w);
  std::wstring value(std::size_t(n) + 1, L'\0');
  GetWindowTextW(w, value.data(), n + 1);
  value.resize(std::size_t(n));
  auto previous = [&](std::size_t i) {
    if (i == 0)
      return i;
    --i;
    if (i > 0 && value[i] >= 0xDC00 && value[i] <= 0xDFFF &&
        value[i - 1] >= 0xD800 && value[i - 1] <= 0xDBFF)
      --i;
    return i;
  };
  auto kind = [&](std::size_t i) {
    wchar_t c = value[i];
    if (std::iswspace(c))
      return 0;
    if (std::iswpunct(c))
      return 1;
    return 2;
  };
  if (start == end && start > 0) {
    std::size_t i = std::min<std::size_t>(start, value.size());
    while (i > 0 && kind(previous(i)) == 0)
      i = previous(i);
    if (i > 0) {
      int k = kind(previous(i));
      while (i > 0 && kind(previous(i)) == k)
        i = previous(i);
    }
    start = DWORD(i);
  }
  if (start != end) {
    SendMessageW(w, EM_SETSEL, start, end);
    SendMessageW(w, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
  }
  return true;
}
LRESULT CALLBACK editSubclass(HWND w, UINT msg, WPARAM wp, LPARAM lp,
                              UINT_PTR id, DWORD_PTR) {
  if (msg == WM_CHAR && editShortcut(w, wp))
    return 0;
  // Native multiline EDIT accepts CR/LF, including Shift+Enter; no submit on
  // typing.
  if (msg == WM_CHAR && wp == VK_RETURN &&
      (GetWindowLongPtrW(w, GWL_STYLE) & ES_MULTILINE)) {
    SendMessageW(w, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"\r\n"));
    return 0;
  }
  bool multiline = (GetWindowLongPtrW(w, GWL_STYLE) & ES_MULTILINE) != 0;
  if (multiline && msg == WM_MOUSEWHEEL) {
    int delta = GET_WHEEL_DELTA_WPARAM(wp);
    SendMessageW(w, EM_LINESCROLL, 0, -delta * 3 / WHEEL_DELTA);
    InvalidateRect(GetParent(w), nullptr, FALSE);
    return 0;
  }
  if (msg == WM_NCDESTROY)
    RemoveWindowSubclass(w, editSubclass, id);
  auto result = DefSubclassProc(w, msg, wp, lp);
  if (multiline &&
      (msg == WM_KEYDOWN || msg == WM_CHAR || msg == EM_LINESCROLL ||
       msg == WM_LBUTTONUP || msg == EM_REPLACESEL))
    InvalidateRect(GetParent(w), nullptr, FALSE);
  return result;
}
void installEditShortcuts(HWND w) {
  if (!SetWindowSubclass(w, editSubclass, 1, 0))
    throw std::runtime_error("Text shortcut initialization failed");
}
constexpr float rowHeight = 35;
float scale(const View &v) { return float(v.dpi) / 96.0f; }
D2D1_SIZE_F logical(const View &v) {
  RECT r{};
  GetClientRect(v.window, &r);
  return D2D1::SizeF(float(r.right) / scale(v),
                     std::max(0.f, float(r.bottom) / scale(v) - 28.f));
}
float contentBottom(const View &v) {
  return logical(v).height - 12.f;
}
float maxScroll(const View &v) { return v.scrollLimit; }
void clamp(View &v) { v.offset = std::clamp(v.offset, 0.f, maxScroll(v)); }
void stopScroll(View &v) {
  if (v.window)
    KillTimer(v.window, 3);
  v.scrolling = false;
  v.scrollGoal = v.offset;
  v.gridGoal = v.gridOffset;
}
bool inside(float x, float y, D2D1_RECT_F r) {
  return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}
D2D1_RECT_F addRect(const View &v) {
  float w = logical(v).width;
  return D2D1::RectF(w - 56, 16, w - 22, 48);
}
void createEvent(View &v, Date date, std::optional<Event> event = {},
                 std::optional<D2D1_RECT_F> anchor = {});
void rowMenu(View &v, std::size_t i, int x, int y);
void showMain();
void navigate(View &v, Page page);
#include "services.inc"
#include "workspace.inc"

void paint(View &v) {
  if (!v.target) {
    graphics();
    RECT r{};
    GetClientRect(v.window, &r);
    if (r.right <= 0 || r.bottom <= 0)
      return;
    require(factory->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                     D2D1::PixelFormat(), float(v.dpi),
                                     float(v.dpi)),
        D2D1::HwndRenderTargetProperties(
            v.window, D2D1::SizeU(UINT(r.right), UINT(r.bottom))),
        v.target.GetAddressOf()));
  }
  auto size = logical(v);
  auto rt = v.target.Get();
  rt->BeginDraw();
  rt->Clear(color(0x222222, 0xfafafa));
  v.actions.clear();
  v.scrollTracks.clear();
  Paint p(rt);
  p.fill(D2D1::RectF(0, 0, size.width, 28), color(0x171717, 0xe8e8e8));
  // The Plugsuit title bar shares the dark navigation background.
  const auto c = theme == Theme::plugsuit ? D2D1::ColorF(0xDDDFE9)
                                          : color(0xeeeeee, 0x252525);
  const auto hover = theme == Theme::plugsuit ? D2D1::ColorF(0x393B4C)
                                              : color(0x383838, 0xdddddd);
  p.text(L"顺序 Tasks", D2D1::RectF(10, 0, size.width - 140, 28), 15, c);
  for (int i = 0; i < 3; ++i) {
    float x = size.width - 44.f * (i + 1), cx = x + 22;
    if (v.chromeHover == i)
      p.fill(D2D1::RectF(x, 0, x + 44, 28),
             i == 0 ? D2D1::ColorF(0xb73535) : hover);
    if (i == 0) {
      auto stroke = v.chromeHover == 0 ? D2D1::ColorF(0xffffff) : c;
      p.line(cx - 5, 9, cx + 5, 19, stroke, 1.3f);
      p.line(cx + 5, 9, cx - 5, 19, stroke, 1.3f);
    }
    if (i == 1) {
      if (IsZoomed(v.window)) {
        p.border(D2D1::RectF(cx - 6, 10, cx + 3, 19), c, 0);
        p.line(cx - 3, 7, cx + 6, 7, c);
        p.line(cx + 6, 7, cx + 6, 16, c);
      } else
        p.border(D2D1::RectF(cx - 5, 9, cx + 5, 19), c, 0);
    }
    if (i == 2)
      p.line(cx - 6, 14, cx + 6, 14, c, 1.3f);
  }
  rt->SetTransform(D2D1::Matrix3x2F::Translation(0, 28));
  drawNavigation(v, p);
  if (v.page == Page::today)
    drawToday(v, p);
  else if (v.page == Page::calendar)
    drawCalendar(v, p);
  else if (v.page == Page::search)
    drawSearch(v, p);
  else
    drawSettings(v, p);
  rt->SetTransform(D2D1::Matrix3x2F::Identity());
  rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_DEFAULT);
  HRESULT hr = rt->EndDraw();
  if (hr == D2DERR_RECREATE_TARGET) {
    v.target.Reset();
  } else
    require(hr);
}
void showView(View &v);
void showMain() {
  showView(mainView);
  SetForegroundWindow(mainView.window);
}
void shutdown() {
  if (!allowLeavingSettings(mainView))
    return;
  if (editor)
    DestroyWindow(editor);
  if (mainView.window) {
    saveGeometry(mainView);
    DestroyWindow(mainView.window);
  }
  DestroyWindow(host);
}
#include "editor.inc"
#include "popups.inc"
void rowMenu(View &v, std::size_t i, int x, int y) {
  if (i >= v.rows.size())
    return;
  auto chosen = v.rows[i];
  POINT p{x, y};
  ClientToScreen(v.window, &p);
  int cmd = themedMenu(
      v.window, p,
      {{2, tr(L"Edit", L"Редактировать")}, {1, tr(L"Delete", L"Удалить")}},
      true);
  if (!v.window)
    return;
  if (cmd == 2) {
    auto row = chosen;
    if (row.date < today()) {
      Store db(database);
      auto all = db.events();
      auto it = std::find_if(all.begin(), all.end(), [&](const Event &e) {
        return e.id == row.event.id;
      });
      if (it != all.end())
        row.event = *it;
    }
    createEvent(v, row.date, row.event);
    return;
  }
  if (cmd == 1 &&
      confirm(v.window, tr(L"Delete this event and all its occurrences?",
                           L"Удалить событие и все его повторения?"))) {
    {
      Store db(database);
      db.erase(chosen.event.id);
    }
    refresh();
    clamp(v);
  }
}
LRESULT CALLBACK viewProc(HWND w, UINT message, WPARAM wp, LPARAM lp) {
  if (message == WM_NCCREATE) {
    auto v = static_cast<View *>(
        reinterpret_cast<CREATESTRUCTW *>(lp)->lpCreateParams);
    SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(v));
    v->window = w;
    v->dpi = GetDpiForWindow(w);
    if (!v->dpi)
      v->dpi = 96;
    return TRUE;
  }
  auto v = reinterpret_cast<View *>(GetWindowLongPtrW(w, GWLP_USERDATA));
  if (!v)
    return DefWindowProcW(w, message, wp, lp);
  try {
    switch (message) {
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      BeginPaint(w, &ps);
      try {
        paint(*v);
      } catch (...) {
        ++renderFailures;
        v->target.Reset();
        EndPaint(w, &ps);
        throw;
      }
      EndPaint(w, &ps);
      return 0;
    }
    case WM_NCCALCSIZE: {
      if (wp && IsZoomed(w)) {
        MONITORINFO info{}; info.cbSize=sizeof(info);
        if (GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST),
                            &info))
          reinterpret_cast<NCCALCSIZE_PARAMS *>(lp)->rgrc[0] = info.rcWork;
      }
      return 0;
    }
    case WM_NCHITTEST: {
      POINT pos{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      ScreenToClient(w, &pos);
      RECT r{};
      GetClientRect(w, &r);
      int edge = MulDiv(5, int(v->dpi), 96);
      if (!IsZoomed(w)) {
        bool l = pos.x < edge, rr = pos.x >= r.right - edge, t = pos.y < edge,
             b = pos.y >= r.bottom - edge;
        if (t && l)
          return HTTOPLEFT;
        if (t && rr)
          return HTTOPRIGHT;
        if (b && l)
          return HTBOTTOMLEFT;
        if (b && rr)
          return HTBOTTOMRIGHT;
        if (l)
          return HTLEFT;
        if (rr)
          return HTRIGHT;
        if (t)
          return HTTOP;
        if (b)
          return HTBOTTOM;
      }
      if (pos.y < MulDiv(28, int(v->dpi), 96) &&
          pos.x < r.right - MulDiv(132, int(v->dpi), 96))
        return HTCAPTION;
      return HTCLIENT;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_SIZE:
      if (v->target) {
        auto a = LOWORD(lp), b = HIWORD(lp);
        if (a && b && FAILED(v->target->Resize(D2D1::SizeU(a, b)))) {
          v->target.Reset();
        }
      }
      layoutSearch(*v);
      clamp(*v);
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    case WM_DPICHANGED: {
      v->dpi = HIWORD(wp);
      stopScroll(*v);
      if (v->searchBox) {
        auto old = v->searchFont;
        v->searchFont = CreateFontW(
            -MulDiv(16, int(v->dpi), 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE,
            FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        SendMessageW(v->searchBox, WM_SETFONT,
                     reinterpret_cast<WPARAM>(v->searchFont), TRUE);
        if (old)
          DeleteObject(old);
      }
      v->target.Reset();
      auto r = reinterpret_cast<RECT *>(lp);
      SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left,
                   r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      layoutSearch(*v);
      return 0;
    }
    case WM_GETMINMAXINFO: {
      auto m = reinterpret_cast<MINMAXINFO *>(lp);
      m->ptMinTrackSize = {MulDiv(760, int(v->dpi), 96),
                           MulDiv(560, int(v->dpi), 96)};
      return 0;
    }
    case WM_MOUSEMOVE: {
      v->hoverX = GET_X_LPARAM(lp) / scale(*v);
      v->hoverY = GET_Y_LPARAM(lp) / scale(*v) - 28;
      v->chromeHover = -1;
      if (v->dragTask) {
        v->dragPointerX = v->hoverX;
        v->dragPointerY = v->hoverY;
        if (!v->dragMoved && (std::abs(v->hoverY-v->dragPressY)>=3 ||
                              std::abs(v->hoverX-v->dragPressX)>=3)) {
          v->dragMoved=true;
          v->dragTick=GetTickCount64();
          SetTimer(w,5,16,nullptr);
        }
        v->dragDirty=true;
        return 0;
      }

      if (v->draggingScroll) {
        auto &offset = v->dragGrid ? v->gridOffset : v->offset;
        offset = std::clamp(v->dragStartOffset +
                                (v->hoverY - v->dragStartY) * v->dragLimit /
                                    std::max(1.f, v->dragTravel),
                            0.f, v->dragLimit);
      }
      if (v->hoverY < 0) {
        int index = int((logical(*v).width - v->hoverX - .01f) / 44);
        if (index >= 0 && index < 3)
          v->chromeHover = index;
      }
      TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, w, 0};
      TrackMouseEvent(&t);
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    }
    case WM_MOUSELEAVE:
      v->hoverX = v->hoverY = -1;
      v->chromeHover = -1;
      InvalidateRect(w, nullptr, FALSE);
      return 0;
    case WM_MOUSEWHEEL: {
      if (v->dragTask)
        return 0;
      POINT pos{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      ScreenToClient(w, &pos);
      float delta =
          float(GET_WHEEL_DELTA_WPARAM(wp)) / WHEEL_DELTA * rowHeight * 3;
      if (!v->scrolling) {
        v->scrollGoal = v->offset;
        v->gridGoal = v->gridOffset;
      }
      if (v->page == Page::calendar &&
          float(pos.y) / scale(*v) - 28 < v->detailTop) {
        v->gridGoal = std::clamp(v->gridGoal - delta, 0.f, v->gridLimit);
      } else {
        v->scrollGoal = std::clamp(v->scrollGoal - delta, 0.f, v->scrollLimit);
      }
      if (std::abs(v->scrollGoal - v->offset) > .1f ||
          std::abs(v->gridGoal - v->gridOffset) > .1f) {
        v->scrolling = true;
        SetTimer(w, 3, 15, nullptr);
      }
      return 0;
    }
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONDOWN: {
      if(editor){SetForegroundWindow(editor);return 0;}
      v->leftPressed = false;
      v->pressedAction = false;
      POINT pos{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      if (guardedDown(w, pos))
        return 0;
      float x = pos.x / scale(*v), y = pos.y / scale(*v) - 28;
      v->leftPressed = true;
      v->pressPoint = pos;

      for (auto it = v->actions.rbegin(); it != v->actions.rend(); ++it)
        if (inside(x, y, it->rect)) {
          v->pressedRect = it->rect;
          v->pressedAction = true;
          break;
        }
      if (!v->pressedAction && v->page == Page::today) {
        for (auto &[i, r] : v->taskRects)
          if (inside(x, y, r)) {
            stopScroll(*v);
            v->dragTask = i;
            v->dragMoved = v->dragDirty = false;
            v->grabY = y - v->listTop + v->offset - v->rowWrap.starts.at(i);
            v->dropTask = i;
            v->dragPressX = v->dragPointerX = x;
            v->dragPressY = v->dragPointerY = y;
            SetCapture(w);
            InvalidateRect(w, nullptr, FALSE);
            return 0;
          }
      }
      if (x >= logical(*v).width - 15) {
        stopScroll(*v);
        for (auto &bar : v->scrollTracks)
          if (y >= bar.top && y <= bar.bottom) {
            auto &offset = bar.grid ? v->gridOffset : v->offset;
            float limit = bar.grid ? v->gridLimit : v->scrollLimit;
            float travel = bar.bottom - bar.top - bar.length;
            if (y < bar.thumb || y > bar.thumb + bar.length)
              offset = std::clamp((y - bar.top - bar.length / 2) * limit /
                                      std::max(1.f, travel),
                                  0.f, limit);
            v->draggingScroll = true;
            v->dragGrid = bar.grid;
            v->dragStartY = y;
            v->dragStartOffset = offset;
            v->dragTravel = travel;
            v->dragLimit = limit;
            SetCapture(w);
            InvalidateRect(w, nullptr, FALSE);
            return 0;
          }
      }
      return 0;
    }
    case WM_CAPTURECHANGED:
      if (v->dragTask)
        InvalidateRect(w, nullptr, FALSE);
      v->dragTask.reset();
      v->dropTask.reset();
      KillTimer(w,5);
      v->draggingScroll = false;
      v->leftPressed = false;
      return 0;
    case WM_CANCELMODE:
      v->leftPressed = v->pressedAction = false;
      if (GetCapture() == w)
        ReleaseCapture();
      return 0;
    case WM_LBUTTONUP: {
      if (v->dragTask) {
        auto from = *v->dragTask;
        v->dragPointerX = GET_X_LPARAM(lp) / scale(*v);
        v->dragPointerY = GET_Y_LPARAM(lp) / scale(*v) - 28;
        auto to = v->dragMoved ? taskDropIndex(*v) : v->dragTask;
        v->dragTask.reset();
        v->dropTask.reset();
        KillTimer(w,5);
        v->leftPressed = false;
        ReleaseCapture();
        if (to && from != *to && from < v->rows.size() &&
            *to < v->rows.size()) {
          Store db(database);
          auto order = db.taskOrder();
          auto all = db.events();
          std::unordered_set<std::int64_t> known(order.begin(), order.end());
          known.reserve(order.size() + all.size());
          for (const auto &e : all)
            if (known.insert(e.id).second)
              order.push_back(e.id);
          auto id = v->rows[from].event.id, target = v->rows[*to].event.id;
          order.erase(std::remove(order.begin(), order.end(), id), order.end());
          auto at = std::find(order.begin(), order.end(), target);
          if (at != order.end() && from < *to)
            ++at;
          order.insert(at, id);
          db.taskOrder(order);
          // Preserve measured heights and scroll position after a successful write.
          auto &starts=v->rowWrap.starts;
          float span=starts[from+1]-starts[from];
          auto begin=v->rows.begin();
          if(from<*to){
            std::rotate(begin+from,begin+from+1,begin+*to+1);
            for(auto i=from+1;i<=*to;++i)starts[i]=starts[i+1]-span;
          }else{
            std::rotate(begin+*to,begin+from,begin+from+1);
            for(auto i=from;i>*to;--i)starts[i]=starts[i-1]+span;
          }
          v->taskRects.clear();
          v->actions.clear();
        }
        InvalidateRect(w, nullptr, FALSE);
        return 0;
      }

      if (!v->leftPressed)
        return 0;
      v->leftPressed = false;
      if (v->draggingScroll) {
        v->draggingScroll = false;
        ReleaseCapture();
        return 0;
      }
      float x = GET_X_LPARAM(lp) / scale(*v),
            y = GET_Y_LPARAM(lp) / scale(*v) - 28;
      if (y < 0) {
        if (v->pressPoint.y >= 28 * scale(*v))
          return 0;
        int index = int((logical(*v).width - x - .01f) / 44);
        if (index == 0)
          SendMessageW(w, WM_CLOSE, 0, 0);
        else if (index == 1)
          ShowWindow(w, IsZoomed(w) ? SW_RESTORE : SW_MAXIMIZE);
        else if (index == 2)
          ShowWindow(w, SW_MINIMIZE);
        return 0;
      }
      stopScroll(*v);
      if (!v->pressedAction || !inside(x, y, v->pressedRect))
        return 0;
      for (auto it = v->actions.rbegin(); it != v->actions.rend(); ++it)
        if (inside(x, y, it->rect) && it->rect.left == v->pressedRect.left &&
            it->rect.top == v->pressedRect.top &&
            it->rect.right == v->pressedRect.right &&
            it->rect.bottom == v->pressedRect.bottom) {
          auto action = it->run;
          int expanded = v->expanded;
          action();
          if (IsWindow(w)) {
            if (v->expanded != expanded)
              guardAfterPopup(w);
            InvalidateRect(w, nullptr, FALSE);
          }
          break;
        }
      return 0;
    }
    case WM_RBUTTONUP: {
      if(editor)return 0;
      if (v->page == Page::calendar) {
        auto date = calendarDateAt(*v, GET_X_LPARAM(lp) / scale(*v),
                                   GET_Y_LPARAM(lp) / scale(*v) - 28);
        if (date) {
          POINT pos{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
          ClientToScreen(w, &pos);
          auto result = themedMenu(
              w, pos, {{1, tr(L"Create event", L"Создать событие")}});
          if (result == 1)
            createEvent(*v, *date);
        }
      }
      return 0;
    }
    case WM_COMMAND:
      if (reinterpret_cast<HWND>(lp) == v->searchBox &&
          HIWORD(wp) == EN_CHANGE) {
        SetTimer(w, 2, 180, nullptr);
        return 0;
      }
      break;
    case WM_TIMECHANGE:
      if (v->date != today())
        refresh();
      return 0;
    case WM_ACTIVATE:
      if (LOWORD(wp) != WA_INACTIVE && v->date != today())
        refresh();
      break;
    case WM_TIMER:
      if (wp == 5) {
        if (!v->dragTask || !v->dragMoved) { KillTimer(w,5); return 0; }
        auto now=GetTickCount64();
        float seconds=std::min(.05f,float(now-v->dragTick)*.001f);
        v->dragTick=now;
        if (advanceTaskDrag(*v,seconds)) InvalidateRect(w,nullptr,FALSE);
        return 0;
      }
      if (wp == 4) {
        if (v->date != today())
          refresh();
        return 0;
      }
      if (wp == 2) {
        KillTimer(w, 2);
        if (v->searchBox)
          search(*v);
        return 0;
      }
      if (wp == 3) {
        v->scrollGoal = std::clamp(v->scrollGoal, 0.f, v->scrollLimit);
        v->gridGoal = std::clamp(v->gridGoal, 0.f, v->gridLimit);
        v->offset += (v->scrollGoal - v->offset) * .34f;
        v->gridOffset += (v->gridGoal - v->gridOffset) * .34f;
        if (std::abs(v->offset - v->scrollGoal) < .6f &&
            std::abs(v->gridOffset - v->gridGoal) < .6f) {
          v->offset = v->scrollGoal;
          v->gridOffset = v->gridGoal;
          stopScroll(*v);
        }
        InvalidateRect(w, nullptr, FALSE);
        return 0;
      }
      break;
    case WM_CTLCOLOREDIT:
      if (reinterpret_cast<HWND>(lp) == v->searchBox) {
        HDC dc = reinterpret_cast<HDC>(wp);
        SetTextColor(dc, gdiColor(palette().text));
        SetBkColor(dc, gdiColor(palette().card));
        SetDCBrushColor(dc, gdiColor(palette().card));
        return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
      }
      break;
    case WM_CLOSE:
      if(editor) DestroyWindow(editor);
      if (!allowLeavingSettings(*v))
        return 0;
      saveGeometry(*v);
      if (!closeToTray || !trayReady) {
        shutdown();
        return 0;
      }
      DestroyWindow(w);
      return 0;
    case WM_DESTROY:
      clearTaskbarIdentity(w);
      break;
    case WM_NCDESTROY:
      if (v->page == Page::settings) {
        v->page = Page::today;
      }
      if (clickGuard.owner == w)
        clickGuard = {};
      v->leftPressed = false;
      KillTimer(w, 4);
      KillTimer(w, 2);
      stopScroll(*v);
      v->window = nullptr;
      v->searchBox = nullptr;
      if (v->searchFont) {
        DeleteObject(v->searchFont);
        v->searchFont = nullptr;
      }
      v->target.Reset();
      std::vector<Occurrence>().swap(v->rows);
      std::vector<Occurrence>().swap(v->hits);
      std::vector<std::vector<Occurrence>>().swap(v->calendar);
      v->calendarCounts.clear();
      std::vector<Hit>().swap(v->actions);
      std::vector<View::ScrollTrack>().swap(v->scrollTracks);
      v->draggingScroll = false;
      v->offset = 0;
      v->query.clear();
      v->rowWrap = {};
      v->searchWrap = {};
      v->tableOffsets.clear();
      std::vector<WrapCache>().swap(v->gridWrap);
      releaseGraphics();
      break;
    }
  } catch (...) {
    if (message != WM_PAINT)
      error(w);
    return 0;
  }
  return DefWindowProcW(w, message, wp, lp);
}
void showView(View &v) {
  if (v.window) {
    if (IsIconic(v.window))
      ShowWindow(v.window, SW_RESTORE);
    else
      ShowWindow(v.window, SW_SHOW);
    SetForegroundWindow(v.window);
    return;
  }
  v.page = Page::today;
  v.date = today();
  v.anchor = v.date;
  v.selected.reset();
  v.offset = v.gridOffset = 0;
  v.hoverX = v.hoverY = -1;
  v.chromeHover = -1;
  v.mode = Mode::month;
  {
    Store db(database);
    auto m = db.preference("calendar.mode");
    if (m && m->size() == 1 && (*m)[0] >= '1' && (*m)[0] <= '3')
      v.mode = static_cast<Mode>((*m)[0] - '0');
  }
  load(v);
  RECT work{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  // Default main-window dimensions at 96 DPI; saved geometry still takes
  // precedence.
  UINT dpi = GetDpiForSystem();
  int w = MulDiv(1180, int(dpi), 96),
      h = MulDiv(960, int(dpi), 96);
  w = std::min(w, int(work.right - work.left));
  h = std::min(h, int(work.bottom - work.top));
  int x = work.left + (work.right - work.left - w) / 2;
  int y = work.top + (work.bottom - work.top - h) / 2;
  restoreGeometry(x, y, w, h, work);
  auto style =
      WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
  auto window = CreateWindowExW(0,
                                viewClass, L"顺序 Tasks", style, x, y, w, h,
                                nullptr, nullptr, instance, &v);
  if (!window) {
    v.window = nullptr;
    throw std::runtime_error("Cannot create window");
  }
  applyWindowBrand(window);
  applyTaskbarIdentity(window);
  SetWindowPos(window, nullptr, 0, 0, 0, 0,
               SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
  DWORD corner = 2;
  DwmSetWindowAttribute(window, 33, &corner, sizeof(corner));
  ShowWindow(window, initialShow());
  SetTimer(window, 4, 15000, nullptr);
  UpdateWindow(window);
}
bool installTray() {
  tray = {};
  tray.cbSize = sizeof(tray);
  tray.hWnd = host;
  tray.uID = 1;
  tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
  tray.uCallbackMessage = trayMessage;
  if (!trayGlyph)
    trayGlyph = makeTrayGlyph();
  tray.hIcon = trayGlyph ? trayGlyph : LoadIconW(nullptr, IDI_APPLICATION);
  lstrcpynW(tray.szTip, L"Shunxu-Tasks", ARRAYSIZE(tray.szTip));
  return Shell_NotifyIconW(NIM_ADD, &tray) != FALSE;
}
LRESULT CALLBACK hostProc(HWND w, UINT message, WPARAM wp, LPARAM lp) {
  try {
    if (message == taskbarCreated && taskbarCreated) {
      trayReady = installTray();
      return 0;
    }
    if (message == activateMessage) {
      if (editor)
        SetForegroundWindow(editor);
      else if (!popupActive)
        showMain();
      return 0;
    }
    if (message == WM_SETTINGCHANGE && trayReady) {
      auto icon = makeTrayGlyph();
      if (icon) {
        auto old = trayGlyph;
        trayGlyph = icon;
        tray.hIcon = icon;
        Shell_NotifyIconW(NIM_MODIFY, &tray);
        if (old)
          DestroyIcon(old);
      }
      return 0;
    }
    if (message == trayMessage) {
      if (popupActive || editor) {
        if (lp == WM_LBUTTONUP && editor)
          SetForegroundWindow(editor);
        return 0;
      }
      if (lp == WM_LBUTTONUP) {
        showView(mainView);
      } else if (lp == WM_RBUTTONUP) {
        POINT p{};
        GetCursorPos(&p);
        SetForegroundWindow(w);
        int cmd=styledTrayMenu(w,p);
        if (cmd == 1)
          showView(mainView);
        else if (cmd == 2)
          shutdown();
      }
      return 0;
    }
    if (message == WM_DESTROY) {
      if (trayReady)
        Shell_NotifyIconW(NIM_DELETE, &tray);
      if (trayGlyph)
        DestroyIcon(trayGlyph);
      releaseBrand();
      PostQuitMessage(0);
      return 0;
    }
  } catch (...) {
    error(mainView.window);
    return 0;
  }
  return DefWindowProcW(w, message, wp, lp);
}
void registerClass(const wchar_t *name, WNDPROC procedure,
                   HBRUSH background = nullptr) {
  WNDCLASSEXW c{}; c.cbSize=sizeof(c);
  c.hInstance = instance;
  c.lpfnWndProc = procedure;
  c.style=CS_DBLCLKS;
  c.lpszClassName = name;
  c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  c.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
  if (!c.hIcon)
    c.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
  c.hbrBackground = background;
  if (!RegisterClassExW(&c))
    throw std::runtime_error("Cannot register window class");
}
struct LockGuard {
  ~LockGuard() {
    if (lockFile != INVALID_HANDLE_VALUE)
      CloseHandle(lockFile);
  }
};
void checkUi(bool value, const char *why) {
  if (!value)
    throw std::runtime_error(why);
}
void verifyEditShortcuts(HWND field) {
  SetWindowTextW(field, L"тест слово");
  auto length = GetWindowTextLengthW(field);
  SendMessageW(field, EM_SETSEL, length, length);
  SendMessageW(field, WM_CHAR, 127, 0);
  wchar_t result[80]{};
  GetWindowTextW(field, result, 80);
  checkUi(std::wstring(result) == L"тест ", "Ctrl+Backspace word deletion");
  SendMessageW(field, WM_CHAR, 1, 0);
  DWORD a = 0, b = 0;
  SendMessageW(field, EM_GETSEL, reinterpret_cast<WPARAM>(&a),
               reinterpret_cast<LPARAM>(&b));
  checkUi(a == 0 && b == 5, "Ctrl+A selection");
  SendMessageW(field, WM_CHAR, 127, 0);
  checkUi(GetWindowTextLengthW(field) == 0,
          "Ctrl+Backspace selection deletion");
}
int uiSmoke(const std::filesystem::path &directory) {
  home = directory;
  database = directory / L"ui-smoke.sqlite3";
  std::filesystem::create_directories(directory);
  executablePath = modulePath();
  taskbarId =
      portableTaskbarId(std::filesystem::weakly_canonical(directory).wstring());
  checkUi(portableTaskbarId(L"C:\\TEST\\Data") ==
                  portableTaskbarId(L"c:\\test\\data") &&
              portableTaskbarId(L"C:\\TEST\\Data") !=
                  portableTaskbarId(L"C:\\Other\\Data"),
          "Portable taskbar identity");
  if (std::filesystem::exists(database))
    throw std::runtime_error("UI test requires an isolated fresh database");
  auto d = today();
  std::int64_t first{};
  {
    Store db(database);
    for (int i = 0; i < 24; ++i) {
      auto name = "Reading " + std::to_string(i);
      if (i == 23)
        name += " — " +
                std::string("Long event title with multiple words and "
                            "одинаковым отступом строк. ") +
                std::string(220, 'W');
      auto id = db.add(
          {0, name, d, Repeat::daily, 0,
           i == 0 ? "**Description needle**\n| A | B |\n|---|---|\n| 1 | 2 |"
                  : "",
           static_cast<EventIcon>(i % eventIconCount)});
      if (i == 0) {
        first = id;
        db.mark(id, d, true);
      }
    }
  }
  registerClass(viewClass, viewProc);
  registerClass(editorClass, editorProc);
  auto redraw = [](View &v) {
    checkUi(v.window != nullptr, "Missing view");
    InvalidateRect(v.window, nullptr, FALSE);
    UpdateWindow(v.window);
    checkUi(v.target.Get() != nullptr, "Render target not created");
    checkUi(!v.actions.empty(), "No actionable controls");
    checkUi(renderFailures == 0, "Drawing exception");
  };
  for (int themeIndex=0;themeIndex<7;++themeIndex) {
    theme=static_cast<Theme>(themeIndex);
    bool bright=themeIndex==0 || theme==Theme::plugsuit; light=bright; ru=bright;
    showView(mainView);
    redraw(mainView);
    checkUi(mainView.rows.size() == 24, "Today records");
    checkUi(mainView.rowWrap.starts.size() == 25 &&
                mainView.rowWrap.starts.back() > 24 * 45,
            "Long Today title did not wrap");
    if (themeIndex == 0 && mainView.scrollLimit > 0) {
      auto &v=mainView;
      v.dragTask=1;
      v.dragPointerX=left(v)+60;
      v.dragPointerY=v.listBottom+5;
      for(int n=0;n<200;++n)advanceTaskDrag(v,.05f);
      checkUi(v.offset==v.scrollLimit && v.dropTask==v.rows.size()-1,"Auto-scroll down");
      redraw(v);
      v.dragPointerY=v.listTop-5;
      for(int n=0;n<200;++n)advanceTaskDrag(v,.05f);
      checkUi(v.offset==0 && v.dropTask==0,"Auto-scroll up");
      v.dragPointerY=(v.listTop+v.listBottom)*.5f;
      advanceTaskDrag(v,.05f);
      checkUi(v.offset==0,"No drag scrolling in center");
      v.dragTask.reset();
      v.dropTask.reset();
      redraw(v);
    }
    auto oldWidth = mainView.rowWrap.width;
    auto oldTotal = mainView.rowWrap.starts.back();
    RECT oldRect{};
    GetWindowRect(mainView.window, &oldRect);
    SetWindowPos(mainView.window, nullptr, 0, 0,
                 std::min(760, int(oldRect.right - oldRect.left)),
                 oldRect.bottom - oldRect.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    redraw(mainView);
    checkUi(mainView.rowWrap.width <= oldWidth &&
                mainView.rowWrap.starts.back() >= oldTotal,
            "Narrower list did not reflow");
    SetWindowPos(mainView.window, nullptr, 0, 0, oldRect.right - oldRect.left,
                 oldRect.bottom - oldRect.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    redraw(mainView);
    // An unmatched mouse release cannot trigger a control.
    auto count = mainView.rows.size();
    SendMessageW(
        mainView.window, WM_LBUTTONUP, 0,
        MAKELPARAM(int(925 * scale(mainView)), int(60 * scale(mainView))));
    checkUi(!editor && mainView.rows.size() == count,
            "Unpaired release ignored");
    // Verify that a completion action retains the visible list position.
    mainView.offset = 100;
    redraw(mainView);
    float before = mainView.offset;
    auto &actions = mainView.actions;
    auto mark = std::find_if(actions.begin(), actions.end(), [](auto &a) {
      return a.rect.left >= 79 && a.rect.left <= 81 &&
             a.rect.right - a.rect.left == 22 && a.rect.top >= 90 &&
             a.rect.bottom > a.rect.top;
    });
    checkUi(mark != actions.end(), "No visible completion mark");
    auto change = mark->run;
    change();
    redraw(mainView);
    checkUi(std::abs(before - mainView.offset) < 1,
            "Completion changed scroll position");
    navigate(mainView, Page::calendar);
    mainView.anchor = d;
    mainView.selected = d;
    for (auto mode : {Mode::week, Mode::month, Mode::year}) {
      mainView.mode = mode;
      mainView.offset = mainView.gridOffset = 0;
      load(mainView);
      redraw(mainView);
      checkUi(
          (!mainView.calendar.empty() || !mainView.calendarCounts.empty()) &&
              mainView.rows.size() == 24,
          "Calendar records");
      checkUi(mainView.rowWrap.starts.back() > 24 * 30,
              "Calendar detail title did not wrap");
      if(mode==Mode::month)
        checkUi(std::all_of(dayRects.begin(),dayRects.end(),[](const auto &cell){return cell.rect.bottom-cell.rect.top<=42.f;}),"Compact month cells");
      if (mode == Mode::day || mode == Mode::week)
        checkUi(std::any_of(mainView.gridWrap.begin(), mainView.gridWrap.end(),
                            [](const auto &cache) {
                              return cache.starts.size() == 25 &&
                                     cache.starts.back() > 24 * 34;
                            }),
                "Calendar grid title did not wrap");
    }
    {
      auto format=wrapFormat(14);
      for(const auto &name:std::array<std::string,2>{"Day","Grandfather birthday celebration"}){
        auto layout=wrapLayout(name,format.Get(),72);
        auto length=wide(name).size();
        DWRITE_HIT_TEST_METRICS metrics{};float x=0,y=0;
        checkUi(SUCCEEDED(layout->HitTestTextPosition(UINT32(length-1),TRUE,&x,&y,&metrics)),
                "Calendar title final line metrics");
        float titleY=100+(29-wrapLine(14))/2;
        auto icon=inlineIconBounds(layout.Get(),length,10,titleY,100,12);
        checkUi(icon&&std::abs((icon->top+icon->bottom)/2-(titleY+y+metrics.height/2))<.01f,
                "Calendar symbol vertically centered on last title line");
        DWRITE_TEXT_METRICS layoutMetrics{};
        checkUi(SUCCEEDED(layout->GetMetrics(&layoutMetrics)),
                "Calendar title layout metrics");
        DWRITE_HIT_TEST_METRICS firstMetrics{};float firstX=0,firstY=0;
        checkUi(SUCCEEDED(layout->HitTestTextPosition(0,FALSE,&firstX,&firstY,&firstMetrics)),
                "Calendar title first line metrics");
        checkUi(name=="Day"?
                    layoutMetrics.lineCount==1&&std::abs(y-firstY)<.01f:
                    layoutMetrics.lineCount>1&&y>firstY,
                "Single and wrapped calendar title fixtures");
      }
    }
    navigate(mainView, Page::search);
    checkUi(mainView.searchBox != nullptr, "Search edit absent");
    RECT searchRect{};
    GetWindowRect(mainView.searchBox,&searchRect);
    POINT searchTop{searchRect.left,searchRect.top};
    ScreenToClient(mainView.window,&searchTop);
    checkUi(std::abs(searchTop.y/scale(mainView)-101.f)<2.f,"Search field aligned to painted card");
    verifyEditShortcuts(mainView.searchBox);
    SetWindowTextW(mainView.searchBox, L"Reading");
    search(mainView);
    redraw(mainView);
    checkUi(mainView.hits.size()==24, "Search unique results");
    checkUi(mainView.searchWrap.starts.back() > mainView.hits.size() * 68.f,
            "Search title did not wrap");
    SetWindowTextW(mainView.searchBox, L"Description needle");
    search(mainView);
    redraw(mainView);
    checkUi(!mainView.hits.empty(), "Search description");
    auto resultDate=mainView.hits.front().date;
    auto cardAction=std::find_if(mainView.actions.begin(),mainView.actions.end(),[](const auto &a){return a.rect.top>=140&&a.rect.right-a.rect.left>300;});
    checkUi(cardAction!=mainView.actions.end(),"Entire search result is clickable");
    auto go=cardAction->run;go();
    checkUi(mainView.page==Page::calendar&&mainView.selected==resultDate,"Search card opens calendar date");
    navigate(mainView, Page::settings);
    redraw(mainView);
    mainView.expanded = 2;
    redraw(mainView);
    mainView.expanded = -1;
    navigate(mainView, Page::today);
    createEvent(mainView, d);
    checkUi(editor != nullptr, "Editor not created");
    checkUi(form.repeat == Repeat::until_done && form.icon == EventIcon::none,
            "Default recurrence and icon");
    verifyEditShortcuts(form.name);
    checkUi(form.description != nullptr, "Description editor missing");
    verifyEditShortcuts(form.description);
    checkUi(!(GetWindowLongPtrW(form.description, GWL_STYLE) & WS_VSCROLL),
            "Native white scrollbar disabled");
    SetWindowTextW(form.description,
                   L"1\r\n2\r\n3\r\n4\r\n5\r\n6\r\n7\r\n8\r\n9");
    checkUi(fieldScroll(form.description, 145, 207).limit > 0,
            "Themed scrollbar detects overflow");
    for (HWND field : {form.name, form.description}) {
      SetWindowTextW(field, L"First");
      SendMessageW(field, EM_SETSEL, 5, 5);
      MSG key{};
      key.hwnd = field;
      key.message = WM_KEYDOWN;
      key.wParam = VK_RETURN;
      checkUi(handleEditorKey(key, true, false) && editor != nullptr,
              "Shift+Enter must not save");
      SendMessageW(field, EM_REPLACESEL, TRUE,
                   reinterpret_cast<LPARAM>(L"Second"));
      checkUi(sourceText(field) == "First\nSecond",
              "Shift+Enter inserts newline through real key routing");
    }
    MSG enter{};
    enter.hwnd = form.description;
    enter.message = WM_KEYDOWN;
    enter.wParam = VK_RETURN;
    checkUi(handleEditorKey(enter, false, false) && editor != nullptr &&
                sourceText(form.description) == "First\nSecond\n",
            "Description Enter inserts newline");
    InvalidateRect(editor, nullptr, FALSE);
    UpdateWindow(editor);
    checkUi(form.target.Get() != nullptr && !form.actions.empty() &&
                renderFailures == 0,
            "Editor drawing");
    auto chooseAt = [&](float x, float y) {
      auto option =
          std::find_if(form.actions.begin(), form.actions.end(), [&](auto &a) {
            return inside(x, y - form.scroll, a.rect);
          });
      checkUi(option != form.actions.end(), "Editor option visible");
      auto action = option->run;
      action();
      UpdateWindow(editor);
    };
    chooseAt(100, 325);
    checkUi(form.icon == EventIcon::cake, "Cake icon selection");
    chooseAt(40, 325);
    checkUi(form.icon == EventIcon::none, "Icon clearing");
    chooseAt(220, 325);
    checkUi(form.icon == EventIcon::books, "Books icon selection");
    for(int i=12;i<eventIconCount;++i){
      chooseAt(16+(i%6)*(350.f/6)+25,393);
      checkUi(form.icon==static_cast<EventIcon>(i),"New icon selection");
    }
    auto doubleClickDate=[&]{
      auto r=form.dateRect;
      SendMessageW(editor,WM_LBUTTONDBLCLK,0,MAKELPARAM(int((r.left+15)*formScale()),int((r.top+15)*formScale())));
      checkUi(form.manualDateActive&&form.manualDate.empty(),"Double-click clears date");
    };
    doubleClickDate();
    formSave(editor);
    checkUi(editor!=nullptr&&!form.error.empty(),"Empty date cannot be saved");
    UpdateWindow(editor);
    doubleClickDate();
    for(wchar_t ch:std::wstring(L"abc\u0410\u044f!@#$%-+ =_"))SendMessageW(editor,WM_CHAR,ch,0);
    SendMessageW(editor,WM_UNICHAR,0x10031,0);
    checkUi(form.manualDate.empty()&&form.dateCursor==0,"Unsupported date characters ignored");
    for(wchar_t ch:std::wstring(L"2a9/0!2\\2\u04310-2+8"))SendMessageW(editor,WM_CHAR,ch,0);
    checkUi(form.manualDate==L"29.02.2028","Date separator normalization and filtering");
    checkUi(filteredDatePaste(L"2a9/0!2\\2\u04310-2+8")==L"29.02.2028"&&
            filteredDatePaste(L"29022028")==L"29.02.2028"&&
            !filteredDatePaste(L"letters only!")&&!filteredDatePaste(L"290220281"),
            "Clipboard date filtering and digit limit");
    doubleClickDate();
    auto iso=wide(date_string(d));
    for(wchar_t ch:iso.substr(8,2)+iso.substr(5,2)+iso.substr(0,4))SendMessageW(editor,WM_CHAR,ch,0);
    checkUi(parse_display_date(utf8(form.manualDate))==d,"Date digit entry");
    form.panel = 1;
    form.browse = monthStart(d);
    formResize(editor);
    UpdateWindow(editor);
    checkUi(form.actions.size() >= 42 && renderFailures == 0,
            "Date grid drawing");
    form.panel = 0;
    form.repeat = Repeat::weekly;
    formResize(editor);
    UpdateWindow(editor);
    checkUi(renderFailures == 0, "Weekly editor drawing");
    form.panel = 2;
    formResize(editor);
    UpdateWindow(editor);
    checkUi(form.actions.size() >= 9 && renderFailures == 0,
            "Five recurrence choices");
    form.scroll = std::max(0.f, formHeight() - form.viewport);
    formLayoutFields(editor);
    InvalidateRect(editor, nullptr, FALSE);
    UpdateWindow(editor);
    auto carryOption =
        std::find_if(form.actions.begin(), form.actions.end(), [](auto &a) {
          return inside(100, 301 - form.scroll, a.rect);
        });
    checkUi(carryOption != form.actions.end(), "Carry-forward choice visible");
    auto selectCarry = carryOption->run;
    selectCarry();
    UpdateWindow(editor);
    checkUi(form.repeat == Repeat::until_done && form.panel == 0 &&
                renderFailures == 0,
            "Carry-forward editor selection");
    // Save through the form, reopen, and remove the temporary event.
    SetWindowTextW(form.name, L"Temporary icon check");
    SetWindowTextW(form.description, L"");
    formSave(editor);
    std::int64_t createdId{};
    Event created;
    {
      Store db(database);
      auto all = db.events();
      auto item = std::find_if(all.begin(), all.end(), [](auto &e) {
        return e.name == "Temporary icon check";
      });
      checkUi(item != all.end() && item->icon == EventIcon::flag &&
                  item->repeat == Repeat::until_done,
              "Editor saves icon and recurrence");
      created = *item;
      createdId = item->id;
    }
    createEvent(mainView, d, created);
    checkUi(editor && form.icon == EventIcon::flag, "Editor loads saved icon");
    DestroyWindow(editor);
    {
      Store db(database);
      db.erase(createdId);
    }
    refresh();
    redraw(mainView);
    // Read back the live taskbar metadata, not just the icon handle.
    {
      ComPtr<IPropertyStore> store;
      checkUi(SUCCEEDED(SHGetPropertyStoreForWindow(
                  mainView.window, IID_PPV_ARGS(store.GetAddressOf()))),
              "Missing window property store");
      auto matches = [&](REFPROPERTYKEY key, const std::wstring &expected) {
        PROPVARIANT value{};
        auto hr = store->GetValue(key, &value);
        bool ok = SUCCEEDED(hr) && value.vt == VT_LPWSTR && value.pwszVal &&
                  expected == value.pwszVal;
        PropVariantClear(&value);
        return ok;
      };
      checkUi(matches(PKEY_AppUserModel_ID, taskbarId),
              "Missing taskbar identity");
      checkUi(matches(PKEY_AppUserModel_RelaunchIconResource,
                      executablePath + L",-1"),
              "Wrong taskbar icon resource");
      checkUi(matches(PKEY_AppUserModel_RelaunchCommand,
                      L"\"" + executablePath + L"\""),
              "Wrong taskbar relaunch command");
      checkUi(matches(PKEY_AppUserModel_RelaunchDisplayNameResource,
                      L"@" + executablePath + L",-106"),
              "Wrong taskbar display name resource");
    }
    // Both themes must use the same icon resource and the same live icon
    // handles.
    checkUi(FindResourceW(instance, MAKEINTRESOURCEW(1), RT_GROUP_ICON) !=
                nullptr,
            "Missing embedded application icon");
    applyWindowBrand(mainView.window);
    auto big = SendMessageW(mainView.window, WM_GETICON, ICON_BIG, 0);
    auto smallIconHandle =
        SendMessageW(mainView.window, WM_GETICON, ICON_SMALL, 0);
    checkUi(big && smallIconHandle, "Application icons not loaded");
    light = !light;
    applyWindowBrand(mainView.window);
    checkUi(big == SendMessageW(mainView.window, WM_GETICON, ICON_BIG, 0) &&
                smallIconHandle ==
                    SendMessageW(mainView.window, WM_GETICON, ICON_SMALL, 0),
            "Application icon changed with theme");
    light = !light;
    applyWindowBrand(mainView.window);
    createEvent(mainView, d);
    checkUi(editor != nullptr, "Editor not created");
    InvalidateRect(editor, nullptr, FALSE);
    UpdateWindow(editor);
    checkUi(renderFailures == 0, "Editor renders without errors");
    DestroyWindow(editor);
    navigate(mainView, Page::settings);
    mainView.draftRu = !ru;
    applySettings(mainView);
    {Store db(database);checkUi(db.preference("language")== (ru?"ru":"en"),"Immediate language save");}
    navigate(mainView, Page::today);
    DestroyWindow(mainView.window);
    showView(mainView);
    redraw(mainView);
    resetPreferences();
    readSettings();
    redraw(mainView);
    checkUi(!light && !ru && closeToTray && !autostart,
            "Default settings restored");
    DestroyWindow(mainView.window);
    checkUi(!mainView.window && !factory.Get() &&
                !writing.Get() && textFormats.empty(),
            "Graphics resources retained");
  }
  {
    Store db(database);
    checkUi(db.current(first, d).has_value(), "Test data lost");
  }
  releaseBrand();
  std::ofstream out(directory / L"ui-result.txt");
  out << "UI smoke passed: seven themes, Today, three calendar modes, search, "
         "settings, editor, icon selection and persistence, default "
         "carry-forward, date grid, empty date editing, normalized separators, date character filtering, centered calendar symbols, six new icons, weekly repeat, wrapped event titles, "
         "theme-independent application icon, explicit taskbar metadata, "
         "main window reopening, settings save and reset, and graphics "
         "release.\n";
  return 0;
}
} // namespace
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int) {
  instance = h;
  struct ComLifetime {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComLifetime() {
      if (SUCCEEDED(hr))
        CoUninitialize();
    }
  } com;
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  try {
    int argc = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool test = args && argc == 3 && std::wstring(args[1]) == L"--self-test";
    bool uiTest = args && argc == 3 && std::wstring(args[1]) == L"--ui-test";
    std::filesystem::path testPath = (test || uiTest)
                                         ? std::filesystem::path(args[2])
                                         : std::filesystem::path{};
    bool background = args && argc == 2 && std::wstring(args[1]) == L"--tray";
    bool invalidArgs = argc > 1 && !test && !uiTest && !background;
    if (args)
      LocalFree(args);
    if (invalidArgs)
      return 2;
    if (uiTest) {
      try {
        return uiSmoke(testPath);
      } catch (const std::exception &e) {
        std::ofstream out(testPath / L"ui-result.txt");
        out << e.what() << '\n';
        return 3;
      } catch (...) {
        return 4;
      }
    }
    if (test) {
      auto legal = licenseText();
      if (legal.size() < 10000 ||
          legal.find(L"Apache License") == std::wstring::npos ||
          legal.find(L"Copyright 2026 Hisame-00") == std::wstring::npos ||
          !FindResourceW(instance, MAKEINTRESOURCEW(105), RT_DIALOG))
        return 5;
#ifdef __MINGW32__
      if (legal.find(L"MinGW-w64 runtime licensing") == std::wstring::npos ||
          legal.find(L"LLVM Exceptions") == std::wstring::npos ||
          licenseResource(107).size() < 25000)
        return 5;
#endif
      graphics();
      {
        Store db(testPath / L"native-smoke.sqlite3");
        auto d = today();
        auto id = db.add({0, "Smoke", d, Repeat::once, 0});
        db.mark(id, d, true);
        if (!db.day(d).front().done)
          return 2;
        db.erase(id);
      }
      releaseGraphics();
      return 0;
    }
    executablePath = modulePath();
    home = std::filesystem::path(executablePath).parent_path();
    auto data = home / L"native-data";
    std::filesystem::create_directories(data);
    database = data / L"events.sqlite3";
    auto key = std::filesystem::weakly_canonical(data).wstring();
    taskbarId = portableTaskbarId(key);
    LockGuard guard;
    lockFile = CreateFileW((data / L"instance.lock").c_str(),
                           GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lockFile == INVALID_HANDLE_VALUE) {
      if (auto existing = FindWindowW(hostClass, key.c_str())) {
        PostMessageW(existing, activateMessage, 0, 0);
        return 0;
      }
      throw std::runtime_error("Native data directory is busy");
    }
    readSettings();
    INITCOMMONCONTROLSEX cc{sizeof(cc),
                            ICC_DATE_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&cc);
    registerClass(hostClass, hostProc);
    registerClass(viewClass, viewProc);
    registerClass(editorClass, editorProc,
                  reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));
    host = CreateWindowExW(WS_EX_TOOLWINDOW, hostClass, key.c_str(), WS_POPUP,
                           0, 0, 0, 0, nullptr, nullptr, h, nullptr);
    if (!host)
      throw std::runtime_error("Cannot create resident host");
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    trayReady = installTray();
    if (!background || !trayReady)
      showMain();
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
      if (handleEditorKey(msg, (GetKeyState(VK_SHIFT) & 0x8000) != 0,
                          (GetKeyState(VK_CONTROL) & 0x8000) != 0))
        continue;
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    return 0;
  } catch (...) {
    error(nullptr);
    return 1;
  }
}
