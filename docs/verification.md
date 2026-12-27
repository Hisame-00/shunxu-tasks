# Verification

## Automated checks

- C++23 core tests: dates, recurrence, completion, history, ordering, conflicts, deletion, backup, restore, corruption rejection and database migration.
- Windows native smoke: graphics initialization, isolated database and embedded license resources.
- UI smoke: seven themes, calendar modes, search, settings, editor, keyboard editing, completion, scrolling, tray and taskbar identity.
- Release packaging: product version, system DLL imports, license notices and SHA-256 checksums.

Run the commands in [README](../README.md#build-from-source). GitHub Actions also builds with MSVC and runs core tests.

## Manual acceptance

Verify Windows 11 at normal and elevated DPI, window and tray lifecycle, all recurrence rules, date input, editor movement, calendar selection, search, task ordering, backup recovery, autostart, theme changes and the offline license dialog. Check taskbar pinning and relaunch, memory usage and standalone launch on an independent Windows system.

Automated tests do not establish pixel-perfect rendering, memory usage on every device or Windows 10 compatibility. Database migration tests must remain intact to protect existing data and backups.
