# Shunxu Tasks (顺序)

[English](#english) | [Русский](#русский)

<img src="assets/brand/logo.png" alt="Shunxu Tasks logo" width="96">

## English

Minimalist, portable, offline task organizer for Windows.

**Version 2.3.0** · English and Russian · Seven color themes

No accounts, telemetry, cloud services or installation.

## Features

- Today, Calendar (week/month/year), Search and Settings.
- Until completed by default, with daily, weekly, monthly and yearly recurrence. Choose Customizable and click each field to cycle through options, e.g. the last Sunday of November. Back up your database before upgrading to retain a 2.1.0-compatible copy.
- Unfinished carry-forward tasks appear on the current date (or their future start date) and move to the next day without leaving duplicate unfinished entries. Completed tasks remain on their completion date.
- Drag tasks up or down in Today; their saved order is shared with the calendar and search.
- Automatic system time zone or a fixed UTC offset (including fractional offsets); system mode follows local daylight-saving rules.
- Independent completion for each date; historical versions preserved when editing.
- Separate event titles and optional descriptions, with multiline editing and no application-defined character limit. Seventeen optional accent-colored event icons. Double-click a date to enter it manually using dots, slashes or backslashes.
- Native Markdown formatting: headings, emphasis, strikethrough, lists, inline code and pipe tables.
- Search across event titles and descriptions, with one result per event and the nearest upcoming occurrence.
- Solid theme-aware task cards, dialogs and scrollbars.
- Persistent system tray and optional Windows autostart. Left-click opens the main window; right-click opens the theme-matched Open/Exit menu.
- Local database and manual backups.

## System requirements

- Windows 11 x64 (tested locally).
- Windows 10 22H2 x64 — compatibility not verified.

## Run

Download `Shunxu-Tasks.exe` from [Releases](https://github.com/Hisame-00/shunxu-tasks/releases), place it in a writable folder and run it. No separate runtime is required. The executable is unsigned; Windows SmartScreen may display a warning.

## Data and backups

Events and preferences are stored in `native-data/events.sqlite3` beside the executable. Backups are stored in `backups/` by default. Use the built-in backup feature rather than copying a live database.

Before replacing the executable, create a backup, exit through the tray and retain `native-data/`. Database upgrades may prevent older executables from opening the updated database. Disable autostart before moving the portable folder and enable it again afterward if needed.

## Build from source

Release toolchain:

- [LLVM-MinGW 20261202](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261202), UCRT x86_64 (LLVM 23.1.7).
- CMake 3.24 or newer and Ninja.
- Windows SDK 10.0.26100.0 with the x64 WinSQLite headers and import library.

Add the LLVM-MinGW `bin` directory and Ninja to PATH. Adjust the SDK path if necessary.

```powershell
cmake -S . -B build-llvm -G Ninja `
    "-DCMAKE_CXX_COMPILER=clang++.exe" `
    "-DCMAKE_BUILD_TYPE=Release" `
    "-DSHUNXU_WINSDK_ROOT=C:/Program Files (x86)/Windows Kits/10" `
    -DSHUNXU_WINSDK_VERSION=10.0.26100.0
cmake --build build-llvm --parallel
ctest --test-dir build-llvm --output-on-failure
cmake --install build-llvm --prefix package
```

The executable is `build-llvm/Shunxu-Tasks.exe`. The install command also stages documentation and notices. Release builds statically link the LLVM/MinGW runtime and use Windows system DLLs. No separate runtime installation is required on supported Windows systems.

MSVC remains an optional development toolchain, subject to its own licensing terms. The published release build uses LLVM-MinGW.

See [verification](docs/verification.md) and [distribution notes](docs/distribution.md).

## License

The project source code is licensed under the Apache License 2.0, to the extent of the rights held by the project copyright holder.

See [LICENSE](LICENSE), [NOTICE](NOTICE), [third-party notices](THIRD_PARTY_NOTICES.txt) and [distribution notes](docs/distribution.md) for details.

Copyright © 2026 Hisame-00.

The application uses one neutral logo in all themes. The system tray glyph adapts to the Windows theme.

The taskbar identity is stable across executable updates in the same data directory. Moving the portable folder or upgrading from a build without explicit taskbar identity may require unpinning the old shortcut and pinning the running application once. No global icon caches or shortcuts are deleted.

---

## Русский

Минималистичный портативный органайзер задач для Windows.

**Версия 2.3.0** · Русский и английский языки · Семь цветовых тем

Без регистрации, телеметрии, облачных сервисов и установки.

## Возможности

- Разделы «Сегодня», календарь (неделя, месяц, год), поиск и настройки.
- Задачи до выполнения, ежедневные, еженедельные, ежемесячные и ежегодные повторения. В режиме «Настраиваемое» выберите порядковый номер и день недели, например последнее воскресенье ноября. Нажимайте на параметры, чтобы менять их. Перед обновлением сделайте резервную копию базы данных для версии 2.1.0.
- Незавершённые задачи до выполнения переносятся на следующий день без дублирования; завершённые сохраняются на дату выполнения.
- Изменение порядка задач перетаскиванием с сохранением порядка в календаре и поиске.
- Автоматический часовой пояс с учётом сезонного времени или фиксированное смещение UTC.
- Независимые отметки выполнения по датам и история изменений.
- Отдельные названия и необязательные описания событий, многострочное редактирование без заданного приложением ограничения длины, 17 значков. Двойной щелчок по дате очищает поле для ручного ввода; допустимы точки, прямые и обратные косые черты.
- Markdown: заголовки, выделение, зачёркивание, списки, встроенный код и таблицы.
- Поиск по названиям и описаниям с ближайшим предстоящим событием.
- Карточки, диалоги и полосы прокрутки в цветах выбранной темы.
- Системный трей и необязательный автозапуск Windows. Левая кнопка открывает окно, правая — меню открытия и выхода.
- Локальная база данных и ручное резервное копирование.

## Системные требования

- Windows 11 x64 (проверено локально).
- Windows 10 22H2 x64 — совместимость не подтверждена.

## Запуск

Скачайте `Shunxu-Tasks.exe` из раздела [Releases](https://github.com/Hisame-00/shunxu-tasks/releases), поместите в доступную для записи папку и запустите. Дополнительная среда выполнения не требуется. EXE не подписан; Windows SmartScreen может показать предупреждение.

## Данные и резервные копии

События и настройки хранятся в `native-data/events.sqlite3` рядом с EXE, резервные копии — в `backups/`. Используйте встроенное резервное копирование вместо копирования работающей базы.

Перед заменой EXE создайте резервную копию, полностью выйдите через трей и сохраните `native-data/`. После обновления структуры базы старые исполняемые файлы могут не открывать её. Перед перемещением папки отключите автозапуск и при необходимости включите снова.

## Сборка из исходников

Используются CMake 3.24+, Ninja, LLVM-MinGW 20261202 (UCRT x86_64, LLVM 23.1.7) и Windows SDK 10.0.26100.0 с WinSQLite. Добавьте LLVM-MinGW и Ninja в PATH. Команды сборки и проверки приведены в [английском README](README.md#build-from-source).

Документация: [проверки](docs/verification.md), [распространение](docs/distribution.md).

## Лицензия

Исходный код распространяется по Apache License 2.0 в пределах прав правообладателя. См. [LICENSE](LICENSE), [NOTICE](NOTICE), [уведомления о сторонних компонентах](THIRD_PARTY_NOTICES.txt). Тексты также доступны без интернета в настройках приложения.

Copyright © 2026 Hisame-00.

Логотип приложения одинаков для всех тем; значок в трее адаптируется к теме Windows. При перемещении портативной папки может потребоваться заново закрепить приложение на панели задач. Программа не удаляет глобальные кэши значков и ярлыки.
