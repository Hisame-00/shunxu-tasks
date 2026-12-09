# Verification
C++23 core tests cover date validation, monthly/yearly skipped dates, weekly masks, per-date marks, history, conflict rejection, deletion/cascade, backups, restore and corruption rejection. Windows smoke checks initialize the graphics stack and isolated database. UI smoke checks both themes, four calendar modes, search, settings, editor, keyboard editing shortcuts, completion/scroll retention, multiline event titles in Today, calendar, search and tray, theme-independent application icon, tray, shared wallpaper in both windows, wallpaper replacement/removal, theme changes, reset of the saved wallpaper folder and graphics release.

Manual acceptance before public release: Windows 11 at 100% and elevated DPI; open/close/relaunch, tray interaction, all recurrence rules and history, backup recovery, wallpaper selection, autostart toggle, memory in main/tray/idle, and clean standalone EXE launch on a second Windows system. No automated test establishes pixel-perfect screenshots or actual memory use on every device. The visual layout is intentionally kept stable.

Carry-forward tests cover skipped days, inclusive completion, undo, edited versions, rejected duplicate completion, search cutoff and backup restore. The UI refreshes dates while windows are open (within 15 seconds), without a resident background timer.
Schema-3 fixture tests verify an existing native database and old backup migrate to schema 4 without losing identity, marks, settings or wallpaper. UI smoke selects the actual sixth recurrence menu item.

The executable smoke test checks the embedded LICENSE, NOTICE and (in LLVM-MinGW builds) third-party notices and the presence of the license dialog resource. Manually open Settings → License, check scrolling and closing the dialog, and confirm the standalone executable runs from a writable folder.

The executable and running windows use the same neutral embedded icon in both themes. The functional tray glyph adapts to the Windows theme. Windows may cache icons for existing pins; no shortcuts or shell icon caches are modified. Wallpaper smoke fixtures are generated in memory.

Taskbar smoke checks read back the window AppUserModelID and explicit relaunch command, display-name resource and icon resource. Identity is stable across versions at the same data path, with separate identities for separate portable folders. Manually check the Windows taskbar right-click menu and pin/relaunch behavior; the shell's cached icon rendering cannot be proven by property-store tests alone.

Development 1.1.0: schema 5 adds optional description text to event versions. Schema 3 and 4 databases and backups migrate with empty descriptions; long UTF-8 titles and raw Markdown descriptions, history, completion and backup/restore have regression tests. Schema 5 databases are not readable by 1.0.0; retain a pre-upgrade backup before testing a development build. The editor and Markdown renderer are not yet part of this storage-only change.
