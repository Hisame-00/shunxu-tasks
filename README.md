# Shunxu-Tasks (顺序)

<img src="assets/brand/logo.png" alt="Shunxu-Tasks logo" width="96">

Minimalist, portable, offline task organizer for Windows.

No accounts, telemetry, cloud services or installation.

English and Russian languages. Light and dark themes.

**Version 1.2.0**

## Screenshots

| Today — Light | Calendar — Dark |
| --- | --- |
| ![Today, light theme, Russian](assets/screenshots/today-light-ru.webp) | ![Calendar, dark theme, English](assets/screenshots/calendar-dark-en.webp) |
| **Search — Dark** | **Settings — Light** |
| ![Search, dark theme, English](assets/screenshots/search-dark-en.webp) | ![Settings, light theme, Russian](assets/screenshots/settings-light-ru.webp) |

## Wallpaper credits

The custom wallpapers shown in the application screenshots are photographs from [Unsplash](https://unsplash.com/), used under the [Unsplash License](https://unsplash.com/license).

| Screenshot | Photographer and original photograph |
| --- | --- |
| Today (light) | [Pacha Shot S](https://unsplash.com/photos/high-angle-photography-of-high-rise-building-d3AFql-AGvc) |
| Settings (light) | [Sergey Pesterev](https://unsplash.com/photos/brown-rock-formation-y-b_FOmJXdg) |
| Search (dark) | [Sergei Shershen](https://unsplash.com/photos/a-large-body-of-water-surrounded-by-trees-vOVuElw5kEI) |
| Calendar (dark) | [Alexandr Bormotin](https://unsplash.com/photos/black-railway-FuHKcKoPl0c) |

These photographs are used for demonstration only. They are not bundled with the executable and are not covered by the project's Apache 2.0 license.

## Features

- Today, Calendar (day/week/month/year), Search and Settings.
- Daily, weekly, monthly and yearly recurrence, until completed, or no repeat.
- Unfinished carry-forward tasks appear on the current date (or their future start date) and move to the next day without leaving duplicate unfinished entries. Completed tasks remain on their completion date.
- Drag tasks up or down in Today; their saved order is shared with the calendar, search and tray.
- Automatic system time zone or a manually selected Windows time zone, with local daylight-saving rules.
- Independent completion for each date; historical versions preserved when editing.
- Separate event titles and optional descriptions, with multiline editing and no application-defined character limit.
- Native Markdown formatting: headings, emphasis, strikethrough, lists, inline code and pipe tables.
- Search across event titles and descriptions.
- Frosted task cards over custom wallpapers, theme-aware dialogs and scrollbars.
- Live wallpaper dimming and horizontal/vertical positioning, with Apply, Revert and unsaved-settings confirmation.
- Persistent tray with shared wallpaper and optional Windows autostart.
- Local database and manual backups.

## System requirements

- Windows 11 x64 (tested locally).
- Windows 10 22H2 x64 — compatibility not yet verified.

## Run

Download `Shunxu-Tasks.exe` from [Releases](https://github.com/Hisame-00/shunxu-tasks/releases). Place it in a writable folder and run it. No archive extraction is required. The full license, NOTICE and third-party notices are available offline in Settings → License.

No Java or separately installed runtime is required.

All events, preferences and wallpaper are stored in `native-data/events.sqlite3` beside the executable.

Backup files are stored in `backups/` by default.

Exit from the tray before replacing the EXE or moving the folder.

Keep `native-data/` to retain settings and events when upgrading.

**Upgrading from 1.1.0:** exit the app completely, including the tray, create a backup and replace the EXE while keeping `native-data` beside it. Version 1.2.0 retains schema 5 and stores time zone and task order as local preferences.

**Upgrading from 1.0.0:** create a backup before replacing the EXE. Version 1.1.0 upgrades the database schema automatically and preserves existing events, completion history and settings. The upgraded database is not readable by 1.0.0. To return to 1.0.0, use the pre-upgrade backup; changes made after upgrading will not be in that backup.

Do not copy a live database while the app is running (use the backup feature).

Autostart is per-user and depends on the executable path (disable it before moving the folder and re-enable it afterward).

The executable is unsigned. Windows SmartScreen may display a warning.

## Build from source

Release toolchain:

- [LLVM-MinGW 20261202](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261202), UCRT x86_64 (LLVM 23.1.7).
- CMake 3.24 or newer and Ninja.
- Windows SDK 10.0.26100.0 with the x64 WinSQLite headers and import library.

Add the LLVM-MinGW `bin` directory and Ninja to PATH. Adjust the SDK path if necessary.

```powershell
cmake -S . -B build-llvm -G Ninja `
    -DCMAKE_CXX_COMPILER=clang++.exe `
    -DCMAKE_BUILD_TYPE=Release `
    "-DSHUNXU_WINSDK_ROOT=C:/Program Files (x86)/Windows Kits/10" `
    -DSHUNXU_WINSDK_VERSION=10.0.26100.0
cmake --build build-llvm --parallel
ctest --test-dir build-llvm --output-on-failure
cmake --install build-llvm --prefix package
```

The executable is `build-llvm/Shunxu-Tasks.exe`. The install command also stages documentation and notices. Release builds statically link the LLVM/MinGW runtime and use Windows system DLLs. No separate runtime installation is required on supported Windows systems.

MSVC remains an optional development toolchain, subject to its own licensing terms. The published release build uses LLVM-MinGW.

See [verification](docs/verification.md) and [distribution notes](docs/distribution.md).

## Русский

Минималистичный локальный портативный органайзер для Windows.

Скачайте `Shunxu-Tasks.exe` из Releases, поместите в доступную для записи папку и запустите. Полный текст лицензии, NOTICE и уведомления о сторонних компонентах доступны без интернета в Настройки → Лицензия.

Данные сохраняются в `native-data/`, резервные копии — в `backups/` по умолчанию.

Версия 1.2.0 обновляет прозрачность карточек и окна события, оформление трея и поиска, добавляет сохранение порядка событий перетаскиванием в разделе «Сегодня», автоматический и ручной выбор часового пояса. Незавершённые события «До выполнения» переносятся на новый день без дублирования в календаре.

Версия 1.1.0 добавляет отдельные названия и описания событий, Markdown с таблицами, поиск по описаниям, стеклянные карточки, регулировку приглушения и положения обоев, предупреждение о несохранённых настройках и обновлённые элементы интерфейса.

Перед обновлением создайте резервную копию, полностью выйдите через трей, замените EXE и сохраните папку данных. Структура базы обновляется автоматически. Версия 1.0.0 не сможет открыть обновлённую базу; для возврата к ней потребуется резервная копия, сделанная до обновления.

Программа не использует облачные сервисы, не требует регистрации, установки или подключения к интернету.

## License

The project source code is licensed under the Apache License 2.0, to the extent of the rights held by the project copyright holder.

See [LICENSE](LICENSE), [NOTICE](NOTICE), [third-party notices](THIRD_PARTY_NOTICES.txt) and [distribution notes](docs/distribution.md) for details.

Copyright © 2026 Hisame-00.

The application uses one neutral logo in both themes. The system tray glyph adapts to the Windows theme.

The taskbar identity is stable across executable updates in the same data directory. Moving the portable folder or upgrading from a build without explicit taskbar identity may require unpinning the old shortcut and pinning the running application once. No global icon caches or shortcuts are deleted.
