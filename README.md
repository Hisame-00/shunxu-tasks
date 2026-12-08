# Shunxu-Tasks (顺序)

<img src="assets/brand/logo.png" alt="Shunxu-Tasks logo" width="96">

Minimalist, portable, offline task organizer for Windows.

No accounts, telemetry, cloud services or installation.

English and Russian languages. Light and dark themes.

**Version 1.0.0-beta.5**

## Features

- Today, Calendar (day/week/month/year), Search and Settings.
- Daily, weekly, monthly and yearly recurrence, until completed, or no repeat.
- Tasks that carry forward until completed; undoing completion resumes them.
- Independent completion for each date; historical versions preserved when editing.
- Compact editor, shared custom wallpaper in the main window and tray popup, persistent tray and optional Windows autostart.
- Local database and manual backups.

## System requirements

- Windows 11 x64 (tested with the previous development build).
- Windows 10 22H2 x64 — compatibility not yet verified.

## Run

Download `Shunxu-Tasks.exe` from Releases when available. Place it in a writable folder and run it. No archive extraction is required. The full license and NOTICE are available offline in Settings → License.

No Java or separately installed runtime is required.

All events, preferences and wallpaper are stored in `native-data/events.sqlite3` beside the executable.

Backup files are stored in `backups/` by default.

Exit from the tray before replacing the EXE or moving the folder.

Keep `native-data/` to retain settings and events when upgrading.

Do not copy a live database while the app is running (use the backup feature).

Autostart is per-user and depends on the executable path (disable it before moving the folder and re-enable it afterward).

The executable is unsigned. Windows SmartScreen may display a warning.

## Build from source

- A properly licensed MSVC toolchain (e.g. Visual Studio Community for eligible individual developers) with Desktop development with C++.
- Windows SDK with WinSQLite.
- CMake 4.2 or newer for Visual Studio 2026.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix package
```

The install command stages the executable, license and documentation in `package/`. The Windows workflow checks the executable and tests the interface in both themes using isolated test data.

See [verification](docs/verification.md) and [distribution notes](docs/distribution.md).

## Русский

Минималистичный локальный портативный органайзер для Windows.

Скачайте `Shunxu-Tasks.exe` из Releases, поместите в доступную для записи папку и запустите. Полный текст лицензии и NOTICE доступен без интернета в Настройки → Лицензия.

Данные сохраняются в `native-data/`, резервные копии — в `backups/` по умолчанию.

Перед обновлением полностью выйдите через трей, замените EXE и сохраните папку данных.

Программа не использует облачные сервисы, не требует регистрации, установки или подключения к интернету.

## License

The project source code is licensed under the Apache License 2.0, to the extent of the rights held by the project copyright holder.

See [LICENSE](LICENSE), [NOTICE](NOTICE) and [distribution notes](docs/distribution.md) for details.

Copyright © 2026 Hisame-00.

The application uses one neutral logo in both themes. The system tray glyph adapts to the Windows theme.

The taskbar identity is stable across executable updates in the same data directory. Moving the portable folder or upgrading from a build without explicit taskbar identity may require unpinning the old shortcut and pinning the running application once. No global icon caches or shortcuts are deleted.
