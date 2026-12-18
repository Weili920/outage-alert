# 停水停電通知（outage-alert）

系統匣的停水停電通知：台水的停水公告、台電各區處的計畫性停電，依使用者的縣市、鄉鎮區（和可選的街道關鍵字）比對，新公告通知、前一天提醒。功能與規則見 [docs/PLAN.md](docs/PLAN.md)。共用規則在上層的 `CLAUDE.md`，並行開發規則在 `../.automation/README.md`；這裡只寫本專案的結構和例外。

## 結構
- `src/core.h`：純邏輯，`tests/core_test.cpp` 測
  - 自寫的 JSON 解析（`ParseJson`），台水 `ParseWater`、台電 `ParsePower`（HTML 用字串搜尋解析）、`HtmlText`
  - 比對 `Fold`（台→臺、全形→半形）、`Keywords`、`NamesPlace`、`Matches`；通知 `NewOutages`、`RemindersDue`、`OutageNotice`
  - 台電 24 區處 `kBranches`（代碼＋頁面 xsmsid）和縣市對應 `kCountyBranches`
  - `settings.txt`（`Settings`）、`state.txt`（`State`）、排程 `NextAt`
  - 縣市 `kCounties`：頁面的 `COUNTIES`、`TOWNS` 鍵和 main.cpp 的 `Words::counties` 要同順序（頁面測試會比對）
- `src/main.cpp`：從 weather-quake-alert 改來；兩個來源（`g_waterSrc`、`g_powerSrc`）各自一條執行緒
- `src/ui.html`：純函式區 `// ---------- core (pure: no DOM) ----------` 到 `// ---------- page ----------`，`tests/core.test.js` 測（別改這兩行）
  - `TOWNS`：368 個鄉鎮市區和台水代碼（台水 `GetTown/<縣市代碼>`；臺北市、金門、連江台水不供水，代碼空白）
  - 比對只在 C++ 做（送給頁面的每筆帶 `match`），頁面只做「全縣市」的篩選
- `tests/water.json`、`tests/power-d101.html`、`tests/power-d102.html`：真實回應裁剪
- `tools/fake-api.mjs`：本機假的台水、台電，測實際 exe 用
- 資料在 `%LOCALAPPDATA%\OutageAlert`：`settings.txt`、`state.txt`、`window.bin`、`EBWebView\`

## 資料來源（2026-12-18 確認，都不用金鑰）
- 台水：`https://web.water.gov.tw/wateroffapi/disaster/listWater_Off_Active_All`（停水查詢網頁用的，約兩週內、3 MB，含地圖多邊形）。政府開放資料的 `wateroffapi/openData/export/json` 只有當天，不夠提前提醒
  - 地區文字很亂（常沒寫縣市），用 `affectedTowns` 的鄉鎮代碼比對
  - `type` 2 計畫性、1 搶修；`status` 3 已復水
- 台電：各區處網頁 `https://service.taipower.com.tw/branch/dNNN/xcnotice?xsmsid=...`，每個區處的 xsmsid 不同（從區處首頁「計畫性工作停電公告」連結取得）
  - 公告寫法不一：有的先一行「新北市瑞芳區」再列地址，有的每筆都「台北市大同區…」，少數只寫「大肚區」：所以比對規則是「縣市＋區」或「只寫區、沒寫任何縣市」
  - 「(雨天取消)」是下雨才取消，不是已取消；工作代碼那行寫「因故取消」或地區寫「取消停電」才是
- 北水（臺北自來水事業處）沒有計畫性停水的資料，只有災時供水 KML：臺北市的停水不在範圍內

## 建置與驗證
- 建置 → `out\outage-alert.exe`（約 360 KB）；視窗類別 `Weili920.OutageAlert`
- 測試：`build.ps1 -Test`、`node tests/core.test.js`；整套 `tools/verify.ps1 -Name outage-alert`
- `WM_CLOSE` 只縮到系統匣：用系統匣的「結束」、頁面的「結束程式」、遠端除錯 `send('quit')` 或結束行程
- 實際 exe 測試：`--data <暫存資料夾>`（`notified.txt`、`tray.txt`、`opened.txt`、`autostart.txt`）、`--api http://127.0.0.1:<port>/`（`node tools/fake-api.mjs <port> <state.json> [log]`；state.json 加 `water`／`power` 的未來公告、`fail` 讓區處回 500，再 `send('refresh')`）、遠端除錯。頁面狀態在 `B`（設定）、`O`（公告和來源狀態）
- 不帶 `--api` 會連真的台水、台電網站（不用金鑰），可以直接驗證
- 視窗隱藏後再顯示：`PostMessage(hwnd, WM_APP + 3)`

## 慣例
- 介面語言：英文和繁體中文（預設跟隨 Windows 慣用語言清單第一個，可切換）。頁面的字放 `WORDS`（兩種語言鍵要一致，測試會查頁面和 main.cpp 用到的字都在），main.cpp 的放 `Words`。公告內容維持中文
- C++20 的 range-for 不延長內層暫存物件的壽命：`for (auto x : Split(HtmlText(...)))` 的 string_view 會懸空，要先把字串存成區域變數（本專案踩過）
