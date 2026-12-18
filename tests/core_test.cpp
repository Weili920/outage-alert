// Tests of src/core.h. Run from the repo root: powershell -ExecutionPolicy Bypass -File build.ps1 -Test
// water.json is a real answer of Taiwan Water (trimmed), power-*.html real pages of two Taipower
// offices (trimmed to a day or two).
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>

#include "core.h"

static int g_fail = 0, g_pass = 0;

#define CHECK(...)                                                      \
  do {                                                                  \
    if (__VA_ARGS__) {                                                  \
      g_pass++;                                                         \
    } else {                                                            \
      g_fail++;                                                         \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #__VA_ARGS__); \
    }                                                                   \
  } while (0)

using namespace core;

static std::string ReadFile(const char* path) {
  std::string s;
  if (FILE* f = std::fopen(path, "rb")) {
    char buf[4096];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) s.append(buf, n);
    std::fclose(f);
  }
  return s;
}

// ms since 1970 of a time in Taiwan.
static long long Tw(int y, int m, int d, int hh, int mm, int ss = 0) {
  return DaysFromCivil(y, m, d) * kDay + hh * kHour + mm * kMinute + ss * kSecond - kTaiwan;
}

static const std::string kBase = "https://service.taipower.com.tw/";

static std::vector<Outage> Power(const char* file, const Branch& b) {
  std::vector<Outage> v;
  ParsePower(ReadFile(file), b, kBase, v);
  return v;
}
static std::vector<Outage> Water() {
  std::vector<Outage> v;
  ParseWater(ReadFile("tests/water.json"), v);
  return v;
}
static const Outage* ById(const std::vector<Outage>& v, std::string_view prefix) {
  for (const Outage& o : v)
    if (o.id.rfind(prefix, 0) == 0) return &o;
  return nullptr;
}
static size_t CountMatches(const std::vector<Outage>& v, const Place& at) {
  return (size_t)std::count_if(v.begin(), v.end(), [&](const Outage& o) { return Matches(o, at); });
}

static void TestText() {
  CHECK(Fold("台北市大同區西寧北路１１２號、７５號") == "臺北市大同區西寧北路112號、75號");
  CHECK(Fold("ＡＢｃ　x") == "ABc x" && Fold("") == "" && Fold("臺") == "臺");
  const auto k = Keywords(" 民生西路、迪化街，１８５號,  x ");
  CHECK(k.size() == 4 && k[0] == "民生西路" && k[1] == "迪化街" && k[2] == "185號" && k[3] == "x");
  CHECK(Keywords("").empty() && Keywords("a b c d e f g h i j k l").size() == 10);
  CHECK(HtmlText("H1(x)<br>新北市<BR/>a&amp;b&nbsp;c&#33;&lt;") == "H1(x)\n新北市\na&b c!<");
  CHECK(HtmlText("<td class=\"x\">a</td>&zz") == "a&zz");
  long long a = 0, b = 0;
  CHECK(ParseSpan("自 9 時 0 分至 16 時 30 分", a, b) && a == 9 * kHour && b == 16 * kHour + 30 * kMinute);
  CHECK(ParseSpan("自 22 時 0 分至 5 時 0 分", a, b) && a == 22 * kHour && b == 5 * kHour);
  CHECK(!ParseSpan("自 9 時 0 分", a, b) && !ParseSpan("9 0 16 30", a, b) && !ParseSpan("自 25 時 0 分至 1 時 0 分", a, b));
  CHECK(ParseIsoMs("2026-12-17T16:00:00.000+0000") == Tw(2026, 12, 18, 0, 0) && ParseIsoMs("2026-12-18T00:00:00+08:00") == Tw(2026, 12, 18, 0, 0));
  CHECK(ParseIsoMs("2026-12-17") == 0 && ParseIsoMs("") == 0);
  CHECK(ParseClock("08:00") == 8 * kHour && ParseClock("24:00") == kDay && ParseClock("24:01") == -1 && ParseClock("8:00") == -1);
  CHECK(Hex8(Fnv1a("")) == "811c9dc5" && Hex8(0x1a2b) == "00001a2b");
  CHECK(Snippet("a\n b \nc", 100) == "a b c" && Snippet("臺北市大同區", 7) == "臺北\xE2\x80\xA6");
  CHECK(IsTownText("大同區") && IsTownText("土庫鎮") && IsTownText("太保市") && IsTownText("烏坵鄉") && !IsTownText("大同") && !IsTownText("區"));
  CHECK(IsTownCode("") && IsTownCode("10009050") && !IsTownCode("1000905") && !IsTownCode("1000905x"));
}

static void TestWater() {
  std::vector<Outage> v;
  CHECK(ParseWater(ReadFile("tests/water.json"), v) == "");
  CHECK(v.size() == 5);
  const Outage* o = ById(v, "w:202612170061");
  CHECK(o && o->kind == 'w' && o->start == Tw(2026, 12, 21, 8, 0) && o->end == Tw(2026, 12, 21, 18, 0));
  CHECK(o && o->planned && !o->lowPressure && !o->ended && o->area == "雲林縣/土庫鎮/新生街。" && o->towns == std::vector<std::string>{"10009050"});
  CHECK(o && o->reason.rfind("因土庫鎮", 0) == 0 && o->link == kWaterPage);
  o = ById(v, "w:202612180037");
  CHECK(o && !o->planned && !o->ended && o->start == Tw(2026, 12, 18, 10, 35));
  CHECK(o && o->reason.find('[') == std::string::npos);  // "[...]" taken off
  o = ById(v, "w:202612180036");
  CHECK(o && o->ended);
  o = ById(v, "w:202612150071");
  CHECK(o && o->lowPressure && o->area.rfind("嘉義縣/太保市/", 0) == 0);
  CHECK(ParseWater("{}", v) == "parse" && ParseWater("<html>", v) == "parse" && ParseWater("[]", v) == "" && v.empty());
  // Ended before it began: the next day. A case without a time is left out.
  CHECK(ParseWater("[{\"no\":\"1\",\"startDate\":\"2026-12-17T16:00:00.000+0000\",\"startTime\":\"22:00\",\"endDate\":\"2026-12-17T16:00:00.000+0000\","
                   "\"endTime\":\"05:00\",\"waterOffRegion\":\"x\",\"type\":2},{\"no\":\"2\",\"waterOffRegion\":\"y\"},"
                   "{\"no\":\"1\",\"startDate\":\"2026-12-17T16:00:00.000+0000\",\"startTime\":\"22:00\",\"endDate\":\"2026-12-17T16:00:00.000+0000\",\"endTime\":\"05:00\",\"waterOffRegion\":\"x\"}]",
                   v) == "");
  CHECK(v.size() == 1 && v[0].end - v[0].start == 7 * kHour && v[0].towns.empty());
}

static void TestPower() {
  std::vector<Outage> v;
  CHECK(ParsePower(ReadFile("tests/power-d101.html"), kBranches[0], kBase, v) == "");
  CHECK(v.size() == 11);  // the "無停電用戶資料" and "無" notes left out
  const Outage* o = ById(v, "p:d101:20261218:0000-0600:");
  CHECK(o && o->kind == 'p' && o->reason == "H30604(零資工程)" && o->area.rfind("新北市瑞芳區\n中山巷(單)1號至9號", 0) == 0);
  CHECK(o && o->start == Tw(2026, 12, 18, 0, 0) && o->end == Tw(2026, 12, 18, 6, 0) && o->planned && !o->cancelled);
  CHECK(o && o->link == "https://service.taipower.com.tw/branch/d101/xcnotice?xsmsid=0M242581316312033070");
  o = ById(v, "p:d101:20261219:1430-1700:");
  CHECK(o && o->reason == "L10137(變壓器更換)" && o->area.rfind("基隆市暖暖區", 0) == 0);
  // The same note at two times: two outages.
  CHECK(ById(v, "p:d101:20261219:0900-0930:") && ById(v, "p:d101:20261219:1400-1430:"));

  std::vector<Outage> t;
  CHECK(ParsePower(ReadFile("tests/power-d102.html"), kBranches[1], kBase, t) == "");
  CHECK(t.size() == 9);
  o = ById(t, "p:d102:20261217:0030-0330:");
  CHECK(o && o->cancelled && o->reason.find("因故取消") != std::string::npos);
  CHECK(ById(t, "p:d102:20261217:0340-0400:") && !ById(t, "p:d102:20261217:0340-0400:")->cancelled);
  // "(雨天取消)": off only if it rains, so not called off.
  std::vector<Outage> rain;
  CHECK(ParsePower("<a name=\"20261220\"></a><div class=\"ListTable\"><table><tr><td class=\"time\">自 9 時 0 分至 12 時 0 分</td>"
                   "<td class=\"note\">H1(維護工程)<br>桃園市中壢區中山路１號等(雨天取消)</td></tr>"
                   "<tr><td class=\"time\">自 13 時 0 分至 14 時 0 分</td><td class=\"note\">H2(維護工程,因工班不足取消)<br>桃園市中壢區中山路２號</td></tr></table></div>",
                   kBranches[2], kBase, rain) == "");
  CHECK(rain.size() == 2 && !rain[0].cancelled && rain[1].cancelled && rain[0].start == Tw(2026, 12, 20, 9, 0));
  CHECK(ParsePower("<html>Oops</html>", kBranches[0], kBase, t) == "parse" && t.empty());
  CHECK(ParsePower("<a href=\"x/xcnotice\">none</a>", kBranches[0], kBase, t) == "" && t.empty());

  CHECK(sizeof kBranches / sizeof kBranches[0] == 24 && sizeof kCountyBranches / sizeof kCountyBranches[0] == 22);
  for (const auto& cb : kCountyBranches) CHECK(IsCounty(cb.county) && !BranchesOf(cb.county).empty());
  const auto tp = BranchesOf("臺北市");
  CHECK(tp.size() == 3 && std::string(tp[0]->code) == "d102" && std::string(tp[2]->code) == "d116");
  CHECK(BranchesOf("火星").empty());
  // Every office serves some county.
  for (const Branch& b : kBranches) {
    bool used = false;
    for (const auto& cb : kCountyBranches) used = used || std::string_view(cb.codes).find(b.code) != std::string_view::npos;
    CHECK(used);
  }
}

static void TestMatch() {
  const std::vector<Outage> p = Power("tests/power-d101.html", kBranches[0]), t = Power("tests/power-d102.html", kBranches[1]), w = Water();
  CHECK(CountMatches(p, {"新北市", "瑞芳區", "", {}}) == 3);
  CHECK(CountMatches(p, {"基隆市", "信義區", "", {}}) == 3);
  CHECK(CountMatches(p, {"基隆市", "信義區", "", {"東信路180巷"}}) == 3 && CountMatches(p, {"基隆市", "信義區", "", {"180巷(單)43"}}) == 1);
  CHECK(CountMatches(p, {"新北市", "汐止區", "", Keywords("１８５號")}) == 1);  // "１８５號" folded on both sides
  CHECK(CountMatches(p, {"新北市", "汐止區", "", {"不存在路"}}) == 0);
  CHECK(CountMatches(p, {"臺北市", "中山區", "", {}}) == 0);  // 基隆市中山區 isn't 臺北市's
  const Outage* o = ById(t, "p:d102:20261217:0000-0020:");
  CHECK(o && Matches(*o, {"臺北市", "大同區", "", {}}) && !Matches(*o, {"臺北市", "中正區", "", {}}));  // 台北市 written with 台
  o = ById(t, "p:d102:20261217:0900-0930:");
  CHECK(o && Matches(*o, {"臺北市", "中正區", "", {"仁愛路二段"}}));
  // Only the town written: it counts when no county is named.
  Outage only;
  only.kind = 'p';
  only.area = "大肚區\n大肚段135-1033地號";
  CHECK(Matches(only, {"臺中市", "大肚區", "", {}}) && !Matches(only, {"臺北市", "大安區", "", {}}));
  only.area = "高市左營區海軍技術學校";
  CHECK(Matches(only, {"高雄市", "左營區", "", {}}));
  // Water by the town's code.
  o = ById(w, "w:202612170061");
  CHECK(o && Matches(*o, {"雲林縣", "土庫鎮", "10009050", {}}) && !Matches(*o, {"雲林縣", "虎尾鎮", "10009030", {}}));
  CHECK(o && !Matches(*o, {"雲林縣", "土庫鎮", "", {}}) && Matches(*o, {"雲林縣", "土庫鎮", "10009050", {"新生街"}}));
  CHECK(o && !Matches(*o, {"雲林縣", "土庫鎮", "10009050", {"中正路"}}));
  o = ById(w, "w:202612180037");  // "楊梅區…" without its county: the code decides
  CHECK(o && Matches(*o, {"桃園市", "楊梅區", "68000040", {}}));
}

static void TestNotify() {
  const std::vector<Outage> w = SortOutages(Water());
  const Place tuku{"雲林縣", "土庫鎮", "10009050", {}};
  const long long now = Tw(2026, 12, 18, 12, 0);
  CHECK(NewOutages(w, {}, true, now, tuku).empty());  // the first fetch only learns
  const auto n = NewOutages(w, {}, false, now, tuku);
  CHECK(n.size() == 1 && w[n[0]].id == "w:202612170061");
  CHECK(NewOutages(w, IdsOf(w), false, now, tuku).empty());
  CHECK(NewOutages(w, {}, false, Tw(2026, 12, 22, 0, 0), tuku).empty());  // over
  CHECK(NewOutages(w, {}, false, now, {"桃園市", "桃園區", "68000010", {}}).empty());  // ended
  CHECK(NewOutages(w, {}, false, now, {"桃園市", "楊梅區", "68000040", {}}).size() == 1);  // going on: still new

  const Outage* o = ById(w, "w:202612170061");
  CHECK(o && RemindAt(*o, 20) == Tw(2026, 12, 20, 20, 0) && RemindAt(*o, 0) == 0 && RemindAt(*o, 8) == Tw(2026, 12, 20, 8, 0));
  CHECK(RemindersDue(w, {}, Tw(2026, 12, 20, 19, 59), 20, tuku).empty());
  const auto r = RemindersDue(w, {}, Tw(2026, 12, 20, 20, 0), 20, tuku);
  CHECK(r.size() == 1 && w[r[0]].id == "w:202612170061");
  CHECK(RemindersDue(w, {"w:202612170061"}, Tw(2026, 12, 20, 21, 0), 20, tuku).empty());
  CHECK(RemindersDue(w, {}, Tw(2026, 12, 21, 8, 0), 20, tuku).empty());  // begun
  CHECK(RemindersDue(w, {}, Tw(2026, 12, 20, 21, 0), 0, tuku).empty());  // off

  std::vector<Outage> t = Power("tests/power-d102.html", kBranches[1]);
  const Place datong{"臺北市", "大同區", "", {}};
  for (size_t i : NewOutages(t, {}, false, Tw(2026, 12, 16, 12, 0), datong)) CHECK(!t[i].cancelled);
  CHECK(NewOutages(t, {}, false, Tw(2026, 12, 16, 12, 0), datong).size() == 4);  // 5 in 大同區, one called off

  CHECK(NextOutage(w, 'w', now, {"雲林縣", "虎尾鎮", "10009030", {}}) == ById(w, "w:202612180040"));
  CHECK(NextOutage(w, 'p', now, tuku) == nullptr && NextOutage(w, 'w', now, {"臺北市", "大同區", "", {}}) == nullptr);
}

static void TestNotice() {
  const NoticeWords zh{"停水", "降壓", "停電", "{1}公告 {2}", "明天{1} {2}", "{1}：{2}"};
  const std::vector<Outage> w = Water();
  const Outage* o = ById(w, "w:202612170061");
  if (!o) return;
  auto n = OutageNotice(*o, false, "雲林縣土庫鎮", zh);
  CHECK(n.first == "停水公告 12/21 08:00\xE2\x80\x93" "18:00" && n.second == "雲林縣土庫鎮：雲林縣/土庫鎮/新生街。");
  n = OutageNotice(*o, true, "x", zh);
  CHECK(n.first == "明天停水 12/21 08:00\xE2\x80\x93" "18:00");
  CHECK(std::string(KindWord(*ById(w, "w:202612150071"), zh)) == "降壓");
  const std::vector<Outage> p = Power("tests/power-d101.html", kBranches[0]);
  CHECK(std::string(KindWord(p[0], zh)) == "停電");
  CHECK(OutageNotice(p[0], false, "新北市瑞芳區", zh).second.size() <= std::string("新北市瑞芳區：").size() + 150 + 3);
  CHECK(JoinTip("App", {"a", "", "b"}) == "App\na\nb");
  CHECK(Utf16Size(JoinTip(std::string(200, 'y'), {"a"})) == 127);
}

static void TestSettings() {
  Settings s;
  CHECK(s.county == "臺北市" && s.town == "中正區" && s.townCode.empty() && s.water && s.power && s.notifyNew && s.remindHour == 20 && !s.showAll);
  s = LoadSettings("lang=zh-TW\ncounty=雲林縣\ntown=土庫鎮\ntownCode=10009050\nkeywords=新生街、中正路\nwater=1\npower=0\nnotifyNew=0\nremindHour=18\nshowAll=1\ntrayTip=1\nx=1\n");
  CHECK(s.lang == "zh-TW" && s.county == "雲林縣" && s.town == "土庫鎮" && s.townCode == "10009050" && s.keywords == "新生街、中正路");
  CHECK(s.water && !s.power && !s.notifyNew && s.remindHour == 18 && s.showAll && s.trayTip);
  const Settings back = LoadSettings(SaveSettings(s));
  CHECK(back.county == s.county && back.town == s.town && back.townCode == s.townCode && back.keywords == s.keywords && back.water == s.water);
  CHECK(back.power == s.power && back.notifyNew == s.notifyNew && back.remindHour == s.remindHour && back.showAll == s.showAll && back.trayTip);
  const Settings bad = LoadSettings("county=台北市\ntown=大同\ntownCode=12\nkeywords=a=b\nwater=2\nremindHour=19\n");
  CHECK(bad.county == "臺北市" && bad.town == "中正區" && bad.townCode.empty() && bad.keywords.empty() && bad.water && bad.remindHour == 20);
  CHECK(!IsKeywordText(std::string(101, 'a')) && IsKeywordText(""));
  const Place at = PlaceOf(s);
  CHECK(at.county == "雲林縣" && at.keywords.size() == 2);
  const std::string js = SettingsJson(s);
  CHECK(js.find("\"town\":\"土庫鎮\"") != std::string::npos && js.find("\"power\":false") != std::string::npos && js.find("\"remindHour\":18") != std::string::npos);
}

static void TestState() {
  State st;
  st.water = {"w:1", "w:2"};
  st.power = {"p:d101:20261218:0000-0600:1a2b3c4d"};
  st.reminded = {{"w:1", 1797600000000LL}};
  st.waterFetched = true;
  st.powerCounty = "新北市";
  const State back = LoadState(SaveState(st));
  CHECK(back.water == st.water && back.power == st.power && back.reminded == st.reminded && back.waterFetched && back.powerCounty == "新北市");
  const State e = LoadState("");
  CHECK(e.water.empty() && !e.waterFetched && e.powerCounty.empty());
  CHECK(LoadState("w bad id!\nr w:1 x\nfetched p 火星\n").water.empty());
  State p = st;
  PruneReminded(p, 1797600000000LL + kDay + 1);
  CHECK(p.reminded.empty() && WasReminded(st, "w:1") && !WasReminded(st, "w:2"));
}

static void TestSchedule() {
  const long long now = Tw(2026, 12, 18, 10, 0);
  CHECK(NextAt(now, 0, true, kWaterEvery) == now);
  CHECK(NextAt(now, now, true, kWaterEvery) == now + 2 * kHour && NextAt(now, now, false, kPowerEvery) == now + kRetry);
}

static void TestPageJson() {
  const std::vector<Outage> w = Water();
  JValue v;
  CHECK(ParseJson(OutagesJson(w, {"雲林縣", "土庫鎮", "10009050", {}}), v) && v.kind == JValue::kArr && v.a.size() == 5);
  int matches = 0;
  for (const JValue& x : v.a) matches += x.Get("match") && x.Get("match")->b;
  CHECK(matches == 1);
  CHECK(v.a.size() == 5 && v.a[0].Str("kind") == "w" && v.a[0].Arr("towns") && v.a[0].Get("cancelled"));
}

int main() {
  TestText();
  TestWater();
  TestPower();
  TestMatch();
  TestNotify();
  TestNotice();
  TestSettings();
  TestState();
  TestSchedule();
  TestPageJson();
  std::printf("%d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
