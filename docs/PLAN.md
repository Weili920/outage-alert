# outage-alert — plan

A Windows tray app for water and power outages where the user lives in Taiwan: Taiwan Water's
outage notices and Taipower's planned outages, a notification when a notice comes out and a
reminder the day before. Fetching, matching, the schedule, the tray and the notifications are in
C++ (`src/main.cpp`, `src/core.h`); the window is a WebView2 page (`src/ui.html`) that exists only
while it is open.

## v0.1 (2026-12-18)

### Where the user lives
- A county (the 22 of `core::kCounties`, 臺 not 台) and a town (its 鄉鎮市區: the page's `TOWNS`,
  368 in all, from Taiwan Water's `wateroffapi/disaster/GetTown/<county code>` plus 臺北市, 金門縣
  and 連江縣, which it doesn't serve). Each town carries Taiwan Water's 8-digit code (`10009050`),
  or none. Default 臺北市中正區.
- Optional keywords: streets or villages separated by spaces, commas or 、 (`core::Keywords`, at
  most 10). With keywords a notice counts only if its area names one of them.
- Text is compared folded (`core::Fold`): 台 as 臺, full-width digits and letters as ASCII, so
  "１８５號" matches "185號".

### Water (Taiwan Water)
- `https://web.water.gov.tw/wateroffapi/disaster/listWater_Off_Active_All`: what Taiwan Water's
  outage map shows, about two weeks ahead (~85 cases, ~3 MB, ~0.9 MB compressed), every 2 hours.
- `core::ParseWater`: `no` (the id), `type` (2 planned, 1 repair), `status` (3: the supply is
  back), `startDate` / `endDate` (a Taiwan day, written as 16:00 UTC the day before) with
  `startTime` / `endTime`, `waterOffRegion` or else `pressureDownRegion` (only lower pressure:
  降壓), the reason (brackets taken off) and `affectedTowns` (town codes). The polygons are skipped.
- A water notice is here when its towns include the user's town code (its region text is free
  text, often without the county). Where Taiwan Water doesn't serve (臺北市, 金門縣, 連江縣,
  parts of 新北市) the window says so.

### Power (Taipower)
- Planned outages (計畫性工作停電) are published per district office:
  `https://service.taipower.com.tw/branch/<d101..d124>/xcnotice?xsmsid=<page>` (`core::kBranches`).
  Only the offices serving the county are fetched (`core::kCountyBranches`, from which counties
  their notices named on 2026-12-18; neighbors included), every 3 hours.
- `core::ParsePower`: per day `<a name="YYYYMMDD">`, rows of `<td class="time">自 9 時 0 分至 16
  時 30 分</td>` and `<td class="note">job<br>area lines</td>`. The first line is the job when it
  starts with a letter and digits ("H30604(零資工程)"). Notes "無停電用戶資料" or "無" are left
  out; the same note at the same time counts once. A job or area saying 取消 / 取消停電 is called
  off (still listed, never told); "(雨天取消)" (off if it rains) is not.
- A power notice is here when its area names the county and town (folded, so 台北市大同區 works),
  or names the town and no county at all (some offices write only "大肚區").
- Unplanned power cuts (事故停電) are not announced ahead and are not covered.

### The window
- Header: county, town, keywords, language. The list: the notices not over yet, of the kinds
  watched, by day ("Today 12/18 (Fri)", "Tomorrow …", "12/21 (Mon)"): time span, kind (停水,
  降壓, 停電), tags (planned / repair, now, supply back, called off), the area (three lines; click
  for all), the reason or job, and a "Notice" button to its page. "Whole county" lists every
  notice in the county (water by the county's code prefix), the user's marked "here".
- Right: what to watch (water, power), notify on new notices, the reminder hour, a sample
  notification, start with Windows, notes, and each source's state.

### Notifications
- New notice (`core::NewOutages`): one here, not over, not called off, and not in the last fetch
  of its kind. The first fetch of each kind (and of power after the county changes) only learns.
  "停電公告 12/19 09:00–16:00" / "Power outage notice: 12/19 09:00–16:00", text "臺北市大同區：
  <the area>". Changing the town or keywords tells nothing: those notices were seen already.
- Reminder (`core::RemindersDue`): at 08:00, 12:00, 18:00, 20:00 (default) or 21:00 the day before
  it starts, or off; once per notice (`state.txt` keeps them until a day after the end). If the
  app was off then, it reminds at the first check before the start ("今天停電 …" the same day).
  A new notice that comes after its reminder time isn't reminded again.
- Checked after every fetch and every minute.

### The tray
- The app's icon (a blue water drop and an amber lightning bolt, `tools/make-icon.ps1`).
- The tooltip: "停水停電通知 · 臺北市大同區", then the next power and water outage here, or
  "近期沒有停水停電".
- Click: the window. Right-click: Open, Refresh now, Quit. Closing the window hides it to the
  tray and closes the WebView2; the first time a notification says the app is still there.
- `--tray` (starting with Windows) stays in the tray.

### Settings and files
- `%LOCALAPPDATA%\OutageAlert`: `settings.txt` (`lang`, `county`, `town`, `townCode`, `keywords`,
  `water`, `power`, `notifyNew`, `remindHour`, `showAll`, `trayTip`), `state.txt` (`fetched w`,
  `fetched p <county>`, `w <id>` / `p <id>` of the last fetch, `r <id> <end ms>` reminders given),
  `window.bin` and WebView2's `EBWebView\`.
- Language: Same as Windows (the first of the preferred languages: Traditional Chinese for
  zh-Hant, zh-TW, zh-HK, zh-MO), English or 繁體中文. The notices' own words stay in Chinese.
- Start with Windows: `HKCU\…\Run\OutageAlert` = `"<exe>" --tray`, moved along if the exe moves.
- A failed fetch is tried again after 15 minutes. If some offices fail, what came is used and what
  was seen is kept. Refresh asks again (not within 10 seconds of the last).

### For tests
- `--data <folder>` keeps everything there and runs beside a normal copy; notifications are also
  written to `notified.txt`, the tooltip to `tray.txt`, links to `opened.txt` (not opened), and
  starting with Windows to `autostart.txt` (not the registry).
- `--api <base url>` (with `--data`) fetches both from `node tools/fake-api.mjs <port>
  <state.json> [log]`: the real answers in `tests/` plus notices state.json adds (days from today),
  and offices that fail.

### Messages between the page and main.cpp
Page → main.cpp (strings, `verb:arg`):
- `ready`, `lang:<auto|en|zh-TW>`, `place:<county>|<town>|<town code or empty>`, `keywords:<text>`
- `water:<0|1>`, `power:<0|1>`, `notifyNew:<0|1>`, `remindHour:<0|8|12|18|20|21>`, `showAll:<0|1>`
- `refresh`, `notifyTest`, `autostart:<0|1>`, `quit`
- `open:<https://web.water.gov.tw/… or https://service.taipower.com.tw/branch/…>`

main.cpp → page (JSON):
- `{"t":"boot","ui","version","settings":{lang,county,town,townCode,keywords,water,power,notifyNew,remindHour,showAll},"autostart","test"}`
- `{"t":"outages","list":[{id,kind:"w"|"p",start,end,area,reason,planned,low,ended,cancelled,link,towns,match}],"water":st,"power":st}`
- `st` = `{"busy","lastEnd","error","next"}`; `error` is "" or `parse`, `timeout`, `dns`,
  `connect`, `tls`, `http:<status>`, `net:<code>`
- `{"t":"toast","key","arg"}`: `autostartFail`, `notifyFail`
