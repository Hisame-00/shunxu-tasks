// File services. No external runtime.
// Read the license directly from embedded resources, without writing any files.
std::wstring licenseResource(int id) {
  auto r = FindResourceW(instance, MAKEINTRESOURCEW(id), RT_RCDATA);
  if (!r)
    throw std::runtime_error("Missing license resource");
  auto data =
      static_cast<const char *>(LockResource(LoadResource(instance, r)));
  auto size = SizeofResource(instance, r);
  if (!data || !size)
    throw std::runtime_error("Empty license resource");
  auto raw = wide(std::string(data, size));
  std::wstring text;
  for (std::size_t i = 0; i < raw.size(); ++i) {
    if (raw[i] == L'\n' && (i == 0 || raw[i - 1] != L'\r'))
      text += L'\r';
    text += raw[i];
  }
  return text;
}
std::wstring licenseText() {
  auto text = licenseResource(104) + L"\r\n\r\n" + licenseResource(103);
#ifdef __MINGW32__
  text += L"\r\n\r\n" + licenseResource(107);
#endif
  return text;
}
INT_PTR CALLBACK licenseDialogProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_INITDIALOG) {
    SetWindowTextW(w,
                   tr(L"Shunxu-Tasks - License", L"Shunxu-Tasks - Лицензия"));
    SendDlgItemMessageW(w, 1001, EM_SETLIMITTEXT, 0x7ffffffe, 0);
    SetDlgItemTextW(w, 1001, reinterpret_cast<const wchar_t *>(lp));
    SendDlgItemMessageW(w, 1001, EM_SETSEL, 0, 0);
    SetFocus(GetDlgItem(w, IDOK));
    return FALSE;
  }
  if (msg == WM_CLOSE ||
      (msg == WM_COMMAND && (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL))) {
    EndDialog(w, 0);
    return TRUE;
  }
  return FALSE;
}
void showLicense(HWND owner) {
  auto text = licenseText();
  auto result =
      DialogBoxParamW(instance, MAKEINTRESOURCEW(105), owner, licenseDialogProc,
                      reinterpret_cast<LPARAM>(text.c_str()));
  guardAfterPopup(owner);
  if (result == -1)
    throw std::runtime_error("License dialog initialization failed");
}
std::optional<std::filesystem::path>
fileDialog(HWND owner, bool save, const wchar_t *filter,
           const wchar_t *extension, const std::filesystem::path &initial = {},
           const wchar_t *suggested = L"") {
  std::array<wchar_t, 32768> buffer{};
  wcsncpy_s(buffer.data(), buffer.size(), suggested, _TRUNCATE);
  auto dir = initial.wstring();
  OPENFILENAMEW of{}; of.lStructSize=sizeof(of);
  of.hwndOwner = owner;
  of.lpstrFilter = filter;
  of.lpstrFile = buffer.data();
  of.nMaxFile = DWORD(buffer.size());
  of.lpstrDefExt = extension;
  of.lpstrInitialDir = dir.empty() ? nullptr : dir.c_str();
  of.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
             (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
  BOOL selected = save ? GetSaveFileNameW(&of) : GetOpenFileNameW(&of);
  guardAfterPopup(owner);
  if (selected)
    return std::filesystem::path(buffer.data());
  return {};
}
void changeStartup(bool on) {
  constexpr auto runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
  constexpr auto legacy = L"Shunxu-Tasks-Native";
  auto name = std::wstring(legacy) + L"-" + taskbarId;
  auto command = L"\"" + executablePath + L"\" --tray";
  auto legacyCommand =
      L"\"" + (home / L"Shunxu-Tasks.exe").wstring() + L"\" --tray";
  // The Windows Run key limits each command line to 260 characters.
  if (on && command.size() > 260)
    throw std::runtime_error("Startup command is too long");
  struct RunKey {
    HKEY key{};
    ~RunKey() {
      if (key)
        RegCloseKey(key);
    }
  } run;
  auto result = on ? RegCreateKeyExW(HKEY_CURRENT_USER, runKey, 0, nullptr, 0,
                                     KEY_QUERY_VALUE | KEY_SET_VALUE, nullptr,
                                     &run.key, nullptr)
                   : RegOpenKeyExW(HKEY_CURRENT_USER, runKey, 0,
                                   KEY_QUERY_VALUE | KEY_SET_VALUE, &run.key);
  if (!on && result == ERROR_FILE_NOT_FOUND)
    return;
  if (result != ERROR_SUCCESS)
    throw std::runtime_error("Startup registry unavailable");
  if (on) {
    result = RegSetValueExW(run.key, name.c_str(), 0, REG_SZ,
                            reinterpret_cast<const BYTE *>(command.c_str()),
                            DWORD((command.size() + 1) * sizeof(wchar_t)));
  } else {
    result = RegDeleteValueW(run.key, name.c_str());
  }
  if (result != ERROR_SUCCESS && (on || result != ERROR_FILE_NOT_FOUND))
    throw std::runtime_error("Startup setting failed");

  // Migrate the shared value only when it points to this portable copy.
  std::array<wchar_t, 261> old{};
  DWORD size = sizeof(old);
  if (RegGetValueW(run.key, nullptr, legacy, RRF_RT_REG_SZ, nullptr, old.data(),
                   &size) == ERROR_SUCCESS &&
      CompareStringOrdinal(old.data(), -1, legacyCommand.c_str(), -1, TRUE) ==
          CSTR_EQUAL) {
    result = RegDeleteValueW(run.key, legacy);
    if (result != ERROR_SUCCESS && result != ERROR_FILE_NOT_FOUND)
      throw std::runtime_error("Cannot remove old startup registration");
  }
}
void saveGeometry(View &v) {
  if (!v.window)
    return;
  WINDOWPLACEMENT wp{}; wp.length=sizeof(wp);
  if (!GetWindowPlacement(v.window, &wp))
    return;
  auto r = wp.rcNormalPosition;
  try {
    Store db(database);
    db.preference("geometry", std::to_string(r.left) + "," +
                                  std::to_string(r.top) + "," +
                                  std::to_string(r.right - r.left) + "," +
                                  std::to_string(r.bottom - r.top));
    db.preference("maximized",
                  wp.showCmd == SW_SHOWMAXIMIZED ? "true" : "false");
  } catch (...) {
  }
}
void restoreGeometry(int &x, int &y, int &w, int &h, const RECT &work) {
  try {
    Store db(database);
    auto value = db.preference("geometry");
    int xx, yy, ww, hh;
    if (value &&
        sscanf_s(value->c_str(), "%d,%d,%d,%d", &xx, &yy, &ww, &hh) == 4 &&
        ww >= 520 && hh >= 400 && ww <= 10000 && hh <= 10000) {
      w = std::min(ww, int(work.right - work.left));
      h = std::min(hh, int(work.bottom - work.top));
      x = std::clamp(xx, int(work.left),
                     std::max(int(work.left), int(work.right) - w));
      y = std::clamp(yy, int(work.top),
                     std::max(int(work.top), int(work.bottom) - h));
    }
  } catch (...) {
  }
}
void saveBackup(View &v) {
  auto folder = home / L"backups";
  std::filesystem::create_directories(folder);
  auto name = L"Shunxu-Tasks-" + wide(date_string(today())) + L".sqlite3";
  auto file =
      fileDialog(v.window, true, L"Native backup (*.sqlite3)\0*.sqlite3\0\0",
                 L"sqlite3", folder, name.c_str());
  if (!file)
    return;
  Store db(database);
  db.backup(*file);
  info(v.window, tr(L"Backup saved.", L"Резервная копия сохранена."));
}
void openBackups(View &v) {
  auto folder = home / L"backups";
  std::filesystem::create_directories(folder);
  ShellExecuteW(v.window, L"open", folder.c_str(), nullptr, nullptr,
                SW_SHOWNORMAL);
}
void readSettings() {
  Store db(database);
  loadTimeZones();
  auto legacyZone=wide(db.preference("timeZone").value_or(""));
  timeZoneKey=migrateZone(legacyZone);
  if(timeZoneKey!=legacyZone)db.preference("timeZone",utf8(timeZoneKey));
  ru = db.preference("language") == "ru";
  theme=Theme::slate;
  auto savedTheme=db.preference("theme").value_or("SLATE");
  for(int i=0;i<7;++i)if(savedTheme==themeKeys[i])theme=static_cast<Theme>(i);
  light=theme==Theme::light || theme==Theme::plugsuit;
  closeToTray = db.preference("closeToTray") != "false";
  autostart = db.preference("autostart") == "true";
  firstWeekday = 0;
  if (auto week = db.preference("firstWeekday");
      week && week->size() == 1 && (*week)[0] >= '0' && (*week)[0] <= '6')
    firstWeekday = (*week)[0] - '0';
}
void resetPreferences() {
  Store db(database);
  db.preference("theme", "SLATE");
  db.preference("language", "en");
  db.preference("closeToTray", "true");
  db.preference("timeZone", "");
  db.preference("firstWeekday", "0");
  db.preference("autostart", "false");

}
void applyWindowBrand(HWND w);
void restoreBackup(View &v) {
  auto file =
      fileDialog(v.window, false, L"Native backup (*.sqlite3)\0*.sqlite3\0\0",
                 L"sqlite3", home / L"backups");
  if (!file)
    return;
  if (std::filesystem::equivalent(*file, database))
    return;
  if (!confirm(v.window,
               tr(L"Replace all current native data with this backup?",
                  L"Заменить все текущие данные нативной версии этой копией?")))
    return;
  auto folder = home / L"backups";
  std::filesystem::create_directories(folder);
  auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
  auto safety =
      folder / (L"before-restore-" + wide(std::to_string(stamp)) + L".sqlite3");
  {
    Store db(database);
    db.backup(safety);
    db.restore(*file);
  }
  readSettings();
  if (auto current = mainView.window)
    applyWindowBrand(current);
  refresh();
  navigate(v, Page::settings);
  changeStartup(autostart);
}

int initialShow() {
  try {
    Store db(database);
    if (db.preference("maximized") == "true")
      return SW_MAXIMIZE;
  } catch (...) {
  }
  return SW_SHOW;
}
HICON makeTrayGlyph() {
  DWORD value = 0, size = sizeof(value);
  bool darkIcon =
      RegGetValueW(
          HKEY_CURRENT_USER,
          L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
          L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &value,
          &size) == ERROR_SUCCESS &&
      value == 1;
  std::array<BYTE, 32> mask{}, pixels{};
  mask.fill(0xff);
  auto dot = [&](int x, int y) {
    BYTE bit = BYTE(0x80u >> (x % 8));
    int i = y * 2 + x / 8;
    mask[i] &= BYTE(~bit);
    if (!darkIcon)
      pixels[i] |= bit;
  };
  for (int y : {3, 8, 13}) {
    dot(1, y);
    dot(2, y + 1);
    dot(3, y);
    dot(4, y - 1);
    dot(5, y - 2);
    for (int x = 8; x < 15; ++x)
      dot(x, y);
  }
  return CreateIcon(instance, 16, 16, 1, 1, mask.data(), pixels.data());
}
// A stable, version-independent identity for each portable data directory.
// Hash locally; no machine identifier, persistent registry entry or network
// access.
std::wstring portableTaskbarId(std::wstring folder) {
  int n = LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, folder.data(),
                        int(folder.size()), nullptr, 0, nullptr, nullptr, 0);
  if (n > 0) {
    std::wstring lower(std::size_t(n), L'\0');
    if (LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, folder.data(),
                      int(folder.size()), lower.data(), n, nullptr, nullptr,
                      0) > 0)
      folder = std::move(lower);
  }
  uint64_t hash = 14695981039346656037ull;
  for (wchar_t c : folder) {
    hash ^= uint64_t(c);
    hash *= 1099511628211ull;
  }
  wchar_t suffix[17]{};
  swprintf_s(suffix, 17, L"%016llx", static_cast<unsigned long long>(hash));
  return std::wstring(L"Hisame00.ShunxuTasks.Portable.") + suffix;
}
std::wstring modulePath() {
  std::wstring path(32768, L'\0');
  DWORD n = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
  if (!n || n >= path.size())
    throw std::runtime_error("Cannot find executable");
  path.resize(n);
  return path;
}
HRESULT setShellString(IPropertyStore *store, REFPROPERTYKEY key,
                       const std::wstring &text) {
  PROPVARIANT value{};
  auto hr = InitPropVariantFromString(text.c_str(), &value);
  if (SUCCEEDED(hr))
    hr = store->SetValue(key, value);
  PropVariantClear(&value);
  return hr;
}
bool applyTaskbarIdentity(HWND w) {
  if (executablePath.empty() || taskbarId.empty())
    return false;
  ComPtr<IPropertyStore> store;
  if (FAILED(
          SHGetPropertyStoreForWindow(w, IID_PPV_ARGS(store.GetAddressOf()))))
    return false;
  // Set relaunch properties before AppUserModelID, which triggers the shell
  // refresh.
  if (FAILED(setShellString(store.Get(), PKEY_AppUserModel_RelaunchCommand,
                            L"\"" + executablePath + L"\"")))
    return false;
  if (FAILED(setShellString(store.Get(),
                            PKEY_AppUserModel_RelaunchDisplayNameResource,
                            L"@" + executablePath + L",-106")))
    return false;
  if (FAILED(setShellString(store.Get(), PKEY_AppUserModel_RelaunchIconResource,
                            executablePath + L",-1")))
    return false;
  return SUCCEEDED(
      setShellString(store.Get(), PKEY_AppUserModel_ID, taskbarId));
}
void clearTaskbarIdentity(HWND w) {
  ComPtr<IPropertyStore> store;
  if (FAILED(
          SHGetPropertyStoreForWindow(w, IID_PPV_ARGS(store.GetAddressOf()))))
    return;
  PROPVARIANT empty{};
  for (auto key :
       {PKEY_AppUserModel_RelaunchCommand,
        PKEY_AppUserModel_RelaunchDisplayNameResource,
        PKEY_AppUserModel_RelaunchIconResource, PKEY_AppUserModel_ID})
    store->SetValue(key, empty);
}
// Use the same embedded multi-resolution ICO for both application themes.
void applyWindowBrand(HWND w) {
  int dark = light ? 0 : 1;
  DwmSetWindowAttribute(w, 20, &dark, sizeof(dark));
  if (!brandLarge)
    brandLarge = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON),
        GetSystemMetrics(SM_CYICON), 0));
  if (!brandSmall)
    brandSmall = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
  if (brandSmall)
    SendMessageW(w, WM_SETICON, ICON_SMALL,
                 reinterpret_cast<LPARAM>(brandSmall));
  if (brandLarge)
    SendMessageW(w, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(brandLarge));
}
void releaseBrand() {
  if (brandLarge) {
    DestroyIcon(brandLarge);
    brandLarge = nullptr;
  }
  if (brandSmall) {
    DestroyIcon(brandSmall);
    brandSmall = nullptr;
  }
}
