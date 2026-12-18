# outage-alert

A small Windows tray app that watches Taiwan Water's outage notices and Taipower's planned
outages for where you live, tells you when one comes out, and reminds you the day before. The
interface is in English or Traditional Chinese (停水停電通知), following Windows.

- **One exe, nothing installed.** About 360 KB, using the WebView2 that ships with Windows 11.
- **Your town, or your street.** Pick your county and town (鄉鎮市區); add streets or villages to
  narrow it down if your town is big.
- **Water and power.** Taiwan Water's outages and lower-pressure notices, about two weeks ahead,
  and the planned outages of the Taipower offices serving your county.
- **Told in time.** A notification when a notice for your area comes out, and a reminder the day
  before at the hour you pick.
- **In the tray.** Hover for the next outage of each kind; closing the window keeps it there,
  still watching. It can start with Windows.
- **No account, no key.** It reads the same public pages you would; nothing else is sent anywhere.

## Use

1. Download `outage-alert.exe` from [Releases](../../releases) and run it.
2. Pick your county and town at the top. Optionally type streets or villages (民生西路、迪化街).
3. The list shows the outages coming up there; tick "Whole county" to see the rest. "Notice"
   opens the original notice.
4. On the right, choose water, power or both, the notifications and the reminder hour.
5. Close the window to keep it in the tray. Right-click the tray icon to quit.

Windows SmartScreen may warn about an unknown publisher the first time, because the exe isn't
signed. Click "More info", then "Run anyway".

The settings and what it has told you about are kept in `%LOCALAPPDATA%\OutageAlert`. To
uninstall, turn off "Start with Windows" (or quit the app from its tray icon), then delete the exe
and that folder.

**Requirements:** Windows 10 or 11 (x64) with the
[Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/).
Windows 11 already has it.

## How it works

Water outages come from Taiwan Water's outage map (`web.water.gov.tw`), every 2 hours; a notice
counts when it lists your town. Power outages come from the planned-outage pages of the Taipower
district offices serving your county (`service.taipower.com.tw`), every 3 hours; a notice counts
when it names your county and town. Not covered: the Taipei Water Department (Taipei City and parts
of New Taipei), Kinmen's and Matsu's waterworks, and unplanned power cuts, which aren't announced
ahead. See [docs/PLAN.md](docs/PLAN.md) for the details.

## Build

You need Visual Studio 2022 or later, or just the Build Tools, with the
**Desktop development with C++** workload. Then run:

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1        # out\outage-alert.exe
powershell -ExecutionPolicy Bypass -File build.ps1 -Test  # tests of src\core.h
node tests/core.test.js                                   # tests of the page's logic
```

The script downloads the WebView2 SDK from nuget.org into `third_party\` the first time. The icon
is drawn by `tools\make-icon.ps1`. `node tools/fake-api.mjs` stands in for both sites when testing
the exe (see the comment at its top); the files in `tests\` are real answers of both, trimmed.

## Disclaimer

This is an unofficial tool, not made or endorsed by Taiwan Water Corporation or Taipower. It
reads their public notices, which may change, lag or be missing; check the original notice when
it matters.
