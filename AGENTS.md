# AGENTS.md

Project notes for coding agents. The full notes (in Traditional Chinese) are in [CLAUDE.md](CLAUDE.md);
the shared rules for every project here are in the parent folder's `CLAUDE.md`, and the rules for
parallel Codex/Claude work in `../.automation/README.md`.

- A C++ Win32 + WebView2 tray app: `build.ps1` -> `out\outage-alert.exe`; `build.ps1 -Test` runs `tests/core_test.cpp`.
- `src/core.h` (no Windows API): a small JSON reader and HTML-to-text; Taiwan Water's outages
  (`ParseWater`, matched by town codes) and Taipower's planned outages (`ParsePower`, 24 offices in
  `kBranches`, `kCountyBranches`), matching (`Fold`, `Keywords`, `Matches`), what to notify about
  (`NewOutages`, `RemindersDue`) and its words, `settings.txt`, `state.txt`, the schedule.
- `src/main.cpp`: window, tray, two sources fetched by WinHTTP on threads, notifications,
  reminders each minute, start with Windows. The WebView2 exists only while the window is open, so
  scheduling and notifications stay in C++. Matching is done there; the page gets `match` per notice.
- `src/ui.html` is the whole window; `TOWNS` has the 368 towns with Taiwan Water's codes; its pure
  section (`visible`, `tagsOf`, `dayLabel`, `inCounty`...) is tested by `node tests/core.test.js`.
- Every word is in `WORDS.en` and `WORDS['zh-TW']` (page) and `kEnglish` / `kChinese` (main.cpp).
  `COUNTIES` and `TOWNS` (page), `core::kCounties` and `Words::counties` keep the same order.
- UI language: English and Traditional Chinese, following Windows, switchable. The notices stay in Chinese.
- `tests/water.json` and `tests/power-*.html` are real answers, trimmed.
- Real-exe tests: `--data <folder>` (notifications also logged to notified.txt, the tooltip to
  tray.txt, links to opened.txt instead of the browser, autostart.txt instead of the Run key),
  `--api <base url>` with `node tools/fake-api.mjs`, remote debugging. Without `--api` it reads the
  real sites (no key needed). WM_CLOSE only hides to the tray.
- C++20 range-for doesn't extend the life of a temporary inside the range expression: keep a
  string in a local before splitting it into views.
