// Outage Alert's logic that needs no Windows: reading JSON and HTML, Taiwan Water's outages and
// Taipower's planned outages, whether one is where the user lives, which of them to notify
// about and the words for it, the tray's tooltip, settings.txt, state.txt, when to fetch and the
// JSON the page gets. tests/core_test.cpp checks it; keep anything testable here.
#pragma once
#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace core {

inline bool IsWs(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }
inline bool IsAlnum(char c) { return IsDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

inline std::string_view Trim(std::string_view s) {
  while (!s.empty() && IsWs(s.front())) s.remove_prefix(1);
  while (!s.empty() && IsWs(s.back())) s.remove_suffix(1);
  return s;
}

inline std::vector<std::string_view> Lines(std::string_view s) {
  std::vector<std::string_view> v;
  while (!s.empty()) {
    const size_t nl = s.find('\n');
    v.push_back(s.substr(0, nl));
    if (nl == std::string_view::npos) break;
    s.remove_prefix(nl + 1);
  }
  return v;
}

// `s` split at `sep` (a character or a longer separator such as "、").
inline std::vector<std::string_view> Split(std::string_view s, std::string_view sep) {
  std::vector<std::string_view> v;
  for (;;) {
    const size_t at = s.find(sep);
    v.push_back(s.substr(0, at));
    if (at == std::string_view::npos) return v;
    s.remove_prefix(at + sep.size());
  }
}

// Runs of spaces as one, trimmed: CWA writes "花蓮縣政府西南西方  16.7  公里".
inline std::string Squeeze(std::string_view s) {
  std::string o;
  for (const char c : Trim(s)) {
    if (IsWs(c)) {
      if (!o.empty() && o.back() != ' ') o += ' ';
    } else {
      o += c;
    }
  }
  return o;
}

// Appends `s` as a JSON string. Bytes that aren't UTF-8 pass as they are; control characters
// are escaped.
inline void Json(std::string& o, std::string_view s) {
  static const char hex[] = "0123456789abcdef";
  o += '"';
  for (const char ch : s) {
    const unsigned char c = (unsigned char)ch;
    if (c == '"' || c == '\\') {
      o += '\\';
      o += ch;
    } else if (c == '\n') {
      o += "\\n";
    } else if (c == '\r') {
      o += "\\r";
    } else if (c == '\t') {
      o += "\\t";
    } else if (c < 0x20) {
      o += "\\u00";
      o += hex[c >> 4];
      o += hex[c & 15];
    } else {
      o += ch;
    }
  }
  o += '"';
}
inline std::string JsonStr(std::string_view s) {
  std::string o;
  Json(o, s);
  return o;
}

// A whole number from `lo` to `hi` written in plain digits (no sign, at most 15 digits), or -1.
inline long long ParseNum(std::string_view v, long long lo, long long hi) {
  if (v.empty() || v.size() > 15) return -1;
  long long n = 0;
  for (const char c : v) {
    if (!IsDigit(c)) return -1;
    n = n * 10 + (c - '0');
  }
  return n >= lo && n <= hi ? n : -1;
}
// A whole number with an optional '-', from -999 to 9999; `bad` if it isn't one.
inline int ParseInt(std::string_view v, int bad) {
  v = Trim(v);
  const bool neg = !v.empty() && v[0] == '-';
  const long long n = ParseNum(neg ? v.substr(1) : v, 0, neg ? 999 : 9999);
  return n < 0 ? bad : (int)(neg ? -n : n);
}

// `pattern` with {1}, {2}... replaced by `args`.
inline std::string Fill(std::string_view pattern, std::initializer_list<std::string> args) {
  std::string s(pattern);
  int i = 0;
  for (const auto& a : args) {
    const std::string key = "{" + std::to_string(++i) + "}";
    for (size_t at = 0; (at = s.find(key, at)) != std::string::npos; at += a.size()) s.replace(at, key.size(), a);
  }
  return s;
}

inline void AppendUtf8(std::string& o, unsigned cp) {
  if (cp < 0x80) {
    o += (char)cp;
  } else if (cp < 0x800) {
    o += (char)(0xC0 | (cp >> 6));
    o += (char)(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    o += (char)(0xE0 | (cp >> 12));
    o += (char)(0x80 | ((cp >> 6) & 0x3F));
    o += (char)(0x80 | (cp & 0x3F));
  } else {
    o += (char)(0xF0 | (cp >> 18));
    o += (char)(0x80 | ((cp >> 12) & 0x3F));
    o += (char)(0x80 | ((cp >> 6) & 0x3F));
    o += (char)(0x80 | (cp & 0x3F));
  }
}

// How many UTF-16 units `s` (UTF-8) takes: what a Windows string limit counts.
inline size_t Utf16Size(std::string_view s) {
  size_t n = 0;
  for (const char ch : s) {
    const unsigned char c = (unsigned char)ch;
    if ((c & 0xC0) != 0x80) n += c >= 0xF0 ? 2 : 1;  // a lead byte; 4-byte sequences need a surrogate pair
  }
  return n;
}

// `s` cut to at most `max` bytes without splitting a UTF-8 character.
inline std::string_view CutUtf8(std::string_view s, size_t max) {
  if (s.size() <= max) return s;
  size_t n = max;
  while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
  return s.substr(0, n);
}

// `s` (UTF-8) for a URL's query: unreserved characters as they are, every other byte as %XX.
inline std::string UrlEncode(std::string_view s) {
  static const char hex[] = "0123456789ABCDEF";
  std::string o;
  for (const char ch : s) {
    const unsigned char c = (unsigned char)ch;
    if (IsAlnum(ch) || ch == '-' || ch == '_' || ch == '.' || ch == '~') {
      o += ch;
    } else {
      o += '%';
      o += hex[c >> 4];
      o += hex[c & 15];
    }
  }
  return o;
}

// ---------- JSON (reading) ----------
// Enough of JSON for Taiwan Water's answer. Numbers are kept as written (`s`); an object's
// keys are in `keys`, its values in `a`, in the same order.
struct JValue {
  enum Kind { kNull, kBool, kNum, kStr, kArr, kObj } kind = kNull;
  bool b = false;
  std::string s;
  std::vector<std::string> keys;
  std::vector<JValue> a;

  const JValue* Get(std::string_view key) const {
    if (kind != kObj) return nullptr;
    for (size_t i = 0; i < keys.size(); i++)
      if (keys[i] == key) return &a[i];
    return nullptr;
  }
  // A string's or a number's text; empty for anything else.
  std::string_view Str(std::string_view key) const {
    const JValue* v = Get(key);
    return v && (v->kind == kStr || v->kind == kNum) ? std::string_view(v->s) : std::string_view();
  }
  // The array at `key`, or null.
  const JValue* Arr(std::string_view key) const {
    const JValue* v = Get(key);
    return v && v->kind == kArr ? v : nullptr;
  }
};

class JsonReader {
 public:
  bool Parse(std::string_view text, JValue& out) {
    s_ = text;
    i_ = 0;
    depth_ = 0;
    if (s_.substr(0, 3) == "\xEF\xBB\xBF") i_ = 3;
    if (!Value(out)) return false;
    Ws();
    return i_ == s_.size();
  }

 private:
  std::string_view s_;
  size_t i_ = 0;
  int depth_ = 0;

  void Ws() {
    while (i_ < s_.size() && IsWs(s_[i_])) i_++;
  }
  bool Lit(std::string_view w) {
    if (s_.substr(i_, w.size()) != w) return false;
    i_ += w.size();
    return true;
  }
  bool Hex4(unsigned& u) {
    if (i_ + 4 > s_.size()) return false;
    u = 0;
    for (int k = 0; k < 4; k++) {
      const char c = s_[i_++];
      u <<= 4;
      if (IsDigit(c)) u |= (unsigned)(c - '0');
      else if (c >= 'a' && c <= 'f') u |= (unsigned)(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') u |= (unsigned)(c - 'A' + 10);
      else return false;
    }
    return true;
  }
  bool String(std::string& out) {  // at the opening quote
    i_++;
    while (i_ < s_.size()) {
      const char c = s_[i_++];
      if (c == '"') return true;
      if ((unsigned char)c < 0x20) return false;
      if (c != '\\') {
        out += c;
        continue;
      }
      if (i_ >= s_.size()) return false;
      switch (s_[i_++]) {
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'u': {
          unsigned u = 0;
          if (!Hex4(u)) return false;
          if (u >= 0xD800 && u < 0xDC00) {
            unsigned lo = 0;
            if (!Lit("\\u") || !Hex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return false;
            u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00);
          } else if (u >= 0xDC00 && u < 0xE000) {
            return false;
          }
          AppendUtf8(out, u);
          break;
        }
        default: return false;
      }
    }
    return false;
  }
  bool Value(JValue& v) {
    Ws();
    if (i_ >= s_.size()) return false;
    const char c = s_[i_];
    if (c == '{' || c == '[') {
      if (++depth_ > 64) return false;
      i_++;
      v.kind = c == '{' ? JValue::kObj : JValue::kArr;
      const char close = c == '{' ? '}' : ']';
      Ws();
      if (i_ < s_.size() && s_[i_] == close) {
        i_++;
        depth_--;
        return true;
      }
      for (;;) {
        if (v.kind == JValue::kObj) {
          Ws();
          if (i_ >= s_.size() || s_[i_] != '"') return false;
          std::string key;
          if (!String(key)) return false;
          Ws();
          if (i_ >= s_.size() || s_[i_] != ':') return false;
          i_++;
          v.keys.push_back(std::move(key));
        }
        v.a.emplace_back();
        if (!Value(v.a.back())) return false;
        Ws();
        if (i_ < s_.size() && s_[i_] == ',') {
          i_++;
          continue;
        }
        if (i_ < s_.size() && s_[i_] == close) {
          i_++;
          depth_--;
          return true;
        }
        return false;
      }
    }
    if (c == '"') {
      v.kind = JValue::kStr;
      return String(v.s);
    }
    if (Lit("true")) {
      v.kind = JValue::kBool;
      v.b = true;
      return true;
    }
    if (Lit("false")) {
      v.kind = JValue::kBool;
      return true;
    }
    if (Lit("null")) return true;
    const size_t at = i_;
    while (i_ < s_.size() && (IsDigit(s_[i_]) || s_[i_] == '-' || s_[i_] == '+' || s_[i_] == '.' || s_[i_] == 'e' || s_[i_] == 'E')) i_++;
    if (i_ == at) return false;
    v.kind = JValue::kNum;
    v.s = std::string(s_.substr(at, i_ - at));
    return true;
  }
};

inline bool ParseJson(std::string_view text, JValue& out) {
  JsonReader r;
  out = JValue();
  return r.Parse(text, out);
}

// ---------- dates and times ----------
// Days since 1970-01-01 of a Gregorian date, and back (Howard Hinnant's civil-date algorithms).
inline long long DaysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (unsigned)(m + (m > 2 ? -3 : 9)) + 2) / 5 + (unsigned)d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long long)doe - 719468;
}
struct Date {
  int y, m, d;
};
inline Date CivilFromDays(long long z) {
  z += 719468;
  const long long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long long y = (long long)yoe + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp < 10 ? mp + 3 : mp - 9;
  return {(int)(y + (m <= 2)), (int)m, (int)d};
}

constexpr long long kSecond = 1000, kMinute = 60 * kSecond, kHour = 60 * kMinute, kDay = 24 * kHour;
constexpr long long kTaiwan = 8 * kHour;  // Taiwan time is UTC+8 all year

inline std::string Two(long long n) { return std::string(n < 10 ? "0" : "") + std::to_string(n); }

// "2026-11-14 18:00:00" or "2026/10/23 13:00:00" (Taiwan time) as ms since 1970, or 0. With
// `withZone`, also "2026-12-02T12:32:19+08:00" (any offset, or Z).
inline long long ParseTime(std::string_view s, bool withZone = false) {
  s = Trim(s);
  if (s.size() < 19 || (s[4] != '-' && s[4] != '/') || s[7] != s[4] || (s[10] != ' ' && s[10] != 'T') || s[13] != ':' || s[16] != ':') return 0;
  const long long y = ParseNum(s.substr(0, 4), 1990, 2200), mo = ParseNum(s.substr(5, 2), 1, 12), d = ParseNum(s.substr(8, 2), 1, 31);
  const long long h = ParseNum(s.substr(11, 2), 0, 23), mi = ParseNum(s.substr(14, 2), 0, 59), se = ParseNum(s.substr(17, 2), 0, 60);
  if (y < 0 || mo < 0 || d < 0 || h < 0 || mi < 0 || se < 0) return 0;
  const long long day = DaysFromCivil((int)y, (int)mo, (int)d);
  const Date back = CivilFromDays(day);
  if (back.m != mo || back.d != d) return 0;  // not 2026-02-30
  long long offset = kTaiwan;
  const std::string_view zone = s.substr(19);
  if (!zone.empty()) {
    if (!withZone) return 0;
    if (zone == "Z") {
      offset = 0;
    } else {
      const long long zh = zone.size() == 6 && zone[3] == ':' ? ParseNum(zone.substr(1, 2), 0, 14) : -1;
      const long long zm = zh >= 0 ? ParseNum(zone.substr(4, 2), 0, 59) : -1;
      if (zm < 0 || (zone[0] != '+' && zone[0] != '-')) return 0;
      offset = (zone[0] == '-' ? -1 : 1) * (zh * kHour + zm * kMinute);
    }
  }
  return day * kDay + h * kHour + mi * kMinute + se * kSecond - offset;
}

inline long long TaiwanDay(long long ms) { return (ms + kTaiwan) / kDay; }
// "13:30" in Taiwan.
inline std::string TaiwanClock(long long ms) {
  const long long tod = (ms + kTaiwan) % kDay;
  return Two(tod / kHour) + ":" + Two(tod / kMinute % 60);
}
// "12/18 13:30" in Taiwan.
inline std::string TaiwanTimeText(long long ms) {
  const Date d = CivilFromDays(TaiwanDay(ms));
  return std::to_string(d.m) + "/" + std::to_string(d.d) + " " + TaiwanClock(ms);
}
// "12/18 18:00–06:00", or with the end's date when it is two days on.
inline std::string PeriodText(long long start, long long end) {
  const std::string to = TaiwanDay(end) - TaiwanDay(start) > 1 ? TaiwanTimeText(end) : TaiwanClock(end);
  return TaiwanTimeText(start) + "\xE2\x80\x93" + to;  // en dash
}

// ---------- counties ----------
// Taiwan's 22 counties and cities as Taiwan Water writes them (臺, not 台), north to south, then
// the east and the islands. src/ui.html's COUNTIES has the same list with English names.
inline constexpr std::string_view kCounties[] = {
    "基隆市", "臺北市", "新北市", "桃園市", "新竹市", "新竹縣", "苗栗縣", "臺中市", "彰化縣", "南投縣", "雲林縣",
    "嘉義市", "嘉義縣", "臺南市", "高雄市", "屏東縣", "宜蘭縣", "花蓮縣", "臺東縣", "澎湖縣", "金門縣", "連江縣"};
inline bool IsCounty(std::string_view s) {
  for (const auto c : kCounties)
    if (c == s) return true;
  return false;
}

// What an answer said, beside the data: "" fine, "parse" not readable.
using Error = std::string;

// "2026-12-17T16:00:00.000+0000" (Taiwan Water's dates: milliseconds, a +hhmm zone) as ms, or 0.
inline long long ParseIsoMs(std::string_view s) {
  s = Trim(s);
  if (s.size() < 24 || s[10] != 'T') return 0;
  std::string t(s.substr(0, 19));
  std::string_view zone = s.substr(19);
  if (!zone.empty() && zone[0] == '.') {
    size_t i = 1;
    while (i < zone.size() && IsDigit(zone[i])) i++;
    zone.remove_prefix(i);
  }
  if (zone.size() == 5 && (zone[0] == '+' || zone[0] == '-')) t += std::string(zone.substr(0, 3)) + ":" + std::string(zone.substr(3));
  else t += std::string(zone);
  return ParseTime(t, true);
}

// "08:00" as ms into a day, or -1.
inline long long ParseClock(std::string_view s) {
  s = Trim(s);
  if (s.size() != 5 || s[2] != ':') return -1;
  const long long h = ParseNum(s.substr(0, 2), 0, 24), m = ParseNum(s.substr(3, 2), 0, 59);
  return h < 0 || m < 0 || (h == 24 && m) ? -1 : h * kHour + m * kMinute;
}

// ---------- text for matching ----------
// Text as compared: 台 as 臺, full-width digits, letters and spaces as ASCII ("１８５號" -> "185號").
inline std::string Fold(std::string_view s) {
  std::string o;
  o.reserve(s.size());
  for (size_t i = 0; i < s.size(); i++) {
    const unsigned char c = (unsigned char)s[i];
    if (c == 0xE5 && i + 2 < s.size() && (unsigned char)s[i + 1] == 0x8F && (unsigned char)s[i + 2] == 0xB0) {  // 台 U+53F0
      o += "\xE8\x87\xBA";                                                                                       // 臺 U+81FA
      i += 2;
    } else if (c == 0xEF && i + 2 < s.size() && ((unsigned char)s[i + 1] == 0xBC || (unsigned char)s[i + 1] == 0xBD)) {
      const unsigned cp = 0xFF00 + (((unsigned char)s[i + 1] & 0x03) << 6) + ((unsigned char)s[i + 2] & 0x3F);
      if (cp >= 0xFF01 && cp <= 0xFF5E) {  // ！ to ～: ASCII ! to ~
        o += (char)(cp - 0xFF01 + 0x21);
        i += 2;
      } else {
        o += s[i];
      }
    } else if (c == 0xE3 && i + 2 < s.size() && (unsigned char)s[i + 1] == 0x80 && (unsigned char)s[i + 2] == 0x80) {  // ideographic space
      o += ' ';
      i += 2;
    } else {
      o += s[i];
    }
  }
  return o;
}

// The keywords the user typed ("民生西路、迪化街"): split at spaces, commas and 、, folded; at most 10.
inline std::vector<std::string> Keywords(std::string_view s) {
  std::string t = Fold(s);
  for (const std::string_view sep : {"\xE3\x80\x81", "\xEF\xBC\x8C", ",", ";", "\t"})  // 、 ，
    for (size_t at; (at = t.find(sep)) != std::string::npos;) t.replace(at, sep.size(), " ");
  std::vector<std::string> out;
  for (const auto part : Split(t, " "))
    if (!Trim(part).empty() && out.size() < 10) out.emplace_back(Trim(part));
  return out;
}

// ---------- outages ----------
// One notice of Taiwan Water (停水, or only lower pressure: 降壓) or Taipower (計畫性工作停電).
struct Outage {
  char kind = 'w';         // 'w' water, 'p' power
  std::string id;          // "w:202612170061", "p:d101:20261218:0000-0600:1a2b3c4d"
  long long start = 0, end = 0;
  std::string area;        // where, as written (lines joined with '\n')
  std::string reason;      // water: why; power: the job ("H30604(零資工程)")
  bool planned = true;     // water: type 2 (計畫性); 1 is a repair (非計畫性). Power: always planned
  bool lowPressure = false;  // water: only the pressure drops
  bool ended = false;      // water: status 3, the supply is back
  bool cancelled = false;  // power: called off ("因故取消", "(取消停電)")
  std::vector<std::string> towns;  // water: the towns' codes ("10009050")
  std::string link;        // the notice's page
};

constexpr char kWaterPage[] = "https://web.water.gov.tw/wateroff/";

// Taiwan Water's outages (wateroffapi/disaster/listWater_Off_Active_All): [{"no":"202612170061",
// "type":2,"status":0,"startDate":"2026-12-20T16:00:00.000+0000","startTime":"08:00",
// "endDate":"...","endTime":"18:00","waterOffRegion":"雲林縣/土庫鎮/新生街。","waterOffReason":"...",
// "pressureDownRegion":null,"affectedTowns":["10009050"],"waterOffArea":{MultiPolygon},...}].
// The dates are the Taiwan days (at 16:00 UTC the day before), the times Taiwan clock times.
inline Error ParseWater(std::string_view body, std::vector<Outage>& out) {
  out.clear();
  JValue root;
  if (!ParseJson(body, root) || root.kind != JValue::kArr) return "parse";
  for (const JValue& r : root.a) {
    Outage o;
    o.kind = 'w';
    const std::string_view no = Trim(r.Str("no"));
    if (no.empty() || no.size() > 20 || !std::all_of(no.begin(), no.end(), IsAlnum)) continue;
    o.id = "w:" + std::string(no);
    const long long sd = ParseIsoMs(r.Str("startDate")), ed = ParseIsoMs(r.Str("endDate"));
    const long long st = ParseClock(r.Str("startTime")), et = ParseClock(r.Str("endTime"));
    if (!sd || !ed || st < 0 || et < 0) continue;
    o.start = TaiwanDay(sd) * kDay + st - kTaiwan;
    o.end = TaiwanDay(ed) * kDay + et - kTaiwan;
    if (o.end <= o.start) o.end += kDay;
    const std::string water = Squeeze(r.Str("waterOffRegion")), low = Squeeze(r.Str("pressureDownRegion"));
    if (water.empty() && low.empty()) continue;
    o.lowPressure = water.empty();
    o.area = water.empty() ? low : low.empty() ? water : water + "\n" + low;
    std::string why = Squeeze(o.lowPressure ? r.Str("pressureDownReason") : r.Str("waterOffReason"));
    if (why.size() >= 2 && why.front() == '[' && why.back() == ']') why = Squeeze(std::string_view(why).substr(1, why.size() - 2));
    o.reason = why;
    o.planned = r.Str("type") == "2";
    o.ended = r.Str("status") == "3";
    if (const JValue* t = r.Arr("affectedTowns"))
      for (const JValue& c : t->a)
        if (c.kind == JValue::kStr && c.s.size() == 8 && std::all_of(c.s.begin(), c.s.end(), IsDigit)) o.towns.push_back(c.s);
    o.link = kWaterPage;
    if (std::none_of(out.begin(), out.end(), [&](const Outage& x) { return x.id == o.id; })) out.push_back(std::move(o));
  }
  return "";
}

// ---------- Taipower's branches ----------
// Taipower's 24 district offices, each with its page of planned outages
// (service.taipower.com.tw/branch/<code>/xcnotice?xsmsid=<page>), and the counties they serve
// (from their notices, 2026-12-18).
struct Branch {
  const char* code;
  const char* page;
};
inline constexpr Branch kBranches[] = {
    {"d101", "0M242581316312033070"}, {"d102", "0M242581312773778160"}, {"d103", "0M242581312675626779"},
    {"d104", "0M242581313964252236"}, {"d105", "0M242581317628413301"}, {"d106", "0M242581314418510444"},
    {"d107", "0M242581317006659586"}, {"d108", "0M242581311248677644"}, {"d109", "0M242581310382588530"},
    {"d110", "0M242581319136855888"}, {"d111", "0M242581313752905496"}, {"d112", "0M242581312305799678"},
    {"d113", "0M242581316816175510"}, {"d114", "0M242581315569736204"}, {"d115", "0M242581317718023029"},
    {"d116", "0M242581312941137933"}, {"d117", "0M242581310300276906"}, {"d118", "0M242581317452513865"},
    {"d119", "0M242581312415567180"}, {"d120", "0M242581310910082112"}, {"d121", "0M242581311631230866"},
    {"d122", "0M242581315483543322"}, {"d123", "0M242581316172686774"}, {"d124", "0M242581313368873957"}};
struct CountyBranches {
  std::string_view county;
  const char* codes;  // space-separated
};
inline constexpr CountyBranches kCountyBranches[] = {
    {"基隆市", "d101"}, {"臺北市", "d102 d115 d116"}, {"新北市", "d101 d103 d113 d115 d116 d117"},
    {"桃園市", "d103 d104 d117"}, {"新竹市", "d104"}, {"新竹縣", "d104"}, {"苗栗縣", "d104 d105 d122"},
    {"臺中市", "d105 d118 d122"}, {"彰化縣", "d106 d118"}, {"南投縣", "d118 d120"}, {"雲林縣", "d120"},
    {"嘉義市", "d107"}, {"嘉義縣", "d107 d108"}, {"臺南市", "d108 d121"}, {"高雄市", "d109 d119"},
    {"屏東縣", "d110"}, {"宜蘭縣", "d105 d113"}, {"花蓮縣", "d111 d112"}, {"臺東縣", "d111"},
    {"澎湖縣", "d114"}, {"金門縣", "d123"}, {"連江縣", "d124"}};

inline std::vector<const Branch*> BranchesOf(std::string_view county) {
  std::vector<const Branch*> out;
  for (const auto& cb : kCountyBranches)
    if (cb.county == county)
      for (const auto code : Split(cb.codes, " "))
        for (const Branch& b : kBranches)
          if (code == b.code) out.push_back(&b);
  return out;
}
inline std::string BranchUrl(const std::string& base, const Branch& b) { return base + "branch/" + b.code + "/xcnotice?xsmsid=" + b.page; }

// HTML's text: <br> as a new line, other tags dropped, the common entities decoded.
inline std::string HtmlText(std::string_view h) {
  std::string o;
  for (size_t i = 0; i < h.size();) {
    if (h[i] == '<') {
      const size_t close = h.find('>', i);
      if (close == std::string_view::npos) break;
      std::string tag(h.substr(i + 1, std::min<size_t>(close - i - 1, 3)));
      for (char& c : tag) c = (char)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
      if (tag.rfind("br", 0) == 0 || tag == "/p" || tag == "/di") o += '\n';
      i = close + 1;
    } else if (h[i] == '&') {
      const size_t semi = h.find(';', i);
      const std::string_view ent = semi != std::string_view::npos && semi - i <= 8 ? h.substr(i + 1, semi - i - 1) : std::string_view();
      if (ent == "nbsp") o += ' ';
      else if (ent == "amp") o += '&';
      else if (ent == "lt") o += '<';
      else if (ent == "gt") o += '>';
      else if (ent == "quot") o += '"';
      else if (ent == "#39" || ent == "apos") o += '\'';
      else if (ent.size() > 1 && ent[0] == '#') {
        const long long cp = ent[1] == 'x' || ent[1] == 'X' ? -1 : ParseNum(ent.substr(1), 1, 0x10FFFF);
        if (cp > 0) AppendUtf8(o, (unsigned)cp);
        else o.append(h.substr(i, semi - i + 1));
      } else {
        o += '&';
        i++;
        continue;
      }
      i = semi + 1;
    } else {
      o += h[i++];
    }
  }
  return o;
}

// "自 9 時 0 分至 16 时 30 分" as two ms-into-day values; false if it isn't one.
inline bool ParseSpan(std::string_view s, long long& from, long long& to) {
  std::vector<long long> n;
  for (size_t i = 0; i < s.size();) {
    if (!IsDigit(s[i])) {
      i++;
      continue;
    }
    size_t j = i;
    while (j < s.size() && IsDigit(s[j])) j++;
    n.push_back(ParseNum(s.substr(i, j - i), 0, 99));
    i = j;
  }
  if (n.size() != 4 || s.find("\xE8\x87\xB3") == std::string_view::npos) return false;  // 至
  if (n[0] > 24 || n[1] > 59 || n[2] > 24 || n[3] > 59) return false;
  from = n[0] * kHour + n[1] * kMinute;
  to = n[2] * kHour + n[3] * kMinute;
  return true;
}

inline uint32_t Fnv1a(std::string_view s) {
  uint32_t h = 2166136261u;
  for (const char c : s) h = (h ^ (unsigned char)c) * 16777619u;
  return h;
}
inline std::string Hex8(uint32_t v) {
  static const char hex[] = "0123456789abcdef";
  std::string s(8, '0');
  for (int i = 7; i >= 0; i--, v >>= 4) s[(size_t)i] = hex[v & 15];
  return s;
}

// A branch's page of planned outages: per day <a name="20261218"></a><div class="ListTable">
// <table> ... rows of <td class="time">自 0 時 0 分至 6 時 0 分</td><td class="note">H30604(零資工程)
// <br>新北市瑞芳區<br>中山巷(單)1號至9號...</td>. A note's first line is the job when it starts
// with a letter and digits; "無停電用戶資料" notes (no customers) are left out. The same note twice
// is one outage; so is a note of only "無" (none).
inline Error ParsePower(std::string_view html, const Branch& b, const std::string& base, std::vector<Outage>& out) {
  out.clear();
  const std::string_view anchor = "<a name=\"";
  if (html.find("ListTable") == std::string_view::npos && html.find("xcnotice") == std::string_view::npos) return "parse";
  size_t at = html.find(anchor);
  while (at != std::string_view::npos) {
    const size_t next = html.find(anchor, at + anchor.size());
    const std::string_view sec = html.substr(at, next == std::string_view::npos ? std::string_view::npos : next - at);
    at = next;
    const std::string_view ymd = sec.substr(anchor.size(), 8);
    if (ymd.size() != 8 || !std::all_of(ymd.begin(), ymd.end(), IsDigit) || sec.size() <= anchor.size() + 8 || sec[anchor.size() + 8] != '"') continue;
    const long long y = ParseNum(ymd.substr(0, 4), 1990, 2200), mo = ParseNum(ymd.substr(4, 2), 1, 12), d = ParseNum(ymd.substr(6, 2), 1, 31);
    if (y < 0 || mo < 0 || d < 0) continue;
    const long long day = DaysFromCivil((int)y, (int)mo, (int)d);
    for (size_t p = sec.find("<td class=\"time\">"); p != std::string_view::npos; p = sec.find("<td class=\"time\">", p + 1)) {
      const size_t te = sec.find("</td>", p);
      const size_t np = te == std::string_view::npos ? te : sec.find("<td class=\"note\">", te);
      const size_t ne = np == std::string_view::npos ? np : sec.find("</td>", np);
      if (ne == std::string_view::npos) break;
      long long from = 0, to = 0;
      if (!ParseSpan(HtmlText(sec.substr(p, te - p)), from, to)) continue;
      std::vector<std::string> lines;
      const std::string note = HtmlText(sec.substr(np + 17, ne - np - 17));  // kept: Split's views point into it
      for (const auto line : Split(note, "\n"))
        if (!Squeeze(line).empty()) lines.push_back(Squeeze(line));
      Outage o;
      o.kind = 'p';
      if (!lines.empty() && lines[0].size() > 1 && lines[0][0] >= 'A' && lines[0][0] <= 'Z' && IsDigit(lines[0][1])) {
        o.reason = lines[0];
        lines.erase(lines.begin());
      }
      for (const std::string& l : lines) o.area += (o.area.empty() ? "" : "\n") + l;
      if (o.area.empty() || o.area == "\xE7\x84\xA1" || o.area.find("\xE7\x84\xA1\xE5\x81\x9C\xE9\x9B\xBB\xE7\x94\xA8\xE6\x88\xB6\xE8\xB3\x87\xE6\x96\x99") != std::string::npos) continue;  // 無停電用戶資料
      o.start = day * kDay + from - kTaiwan;
      o.end = day * kDay + to - kTaiwan;
      if (o.end <= o.start) o.end += kDay;
      o.id = "p:" + std::string(b.code) + ":" + std::string(ymd) + ":" + Two(from / kHour) + Two(from / kMinute % 60) + "-" + Two(to / kHour) +
             Two(to / kMinute % 60) + ":" + Hex8(Fnv1a(o.reason + "|" + o.area));
      // Called off: the job says so ("H14805(維護工程,因故取消)") or the area does ("(取消停電)");
      // "(雨天取消)" in the area only means it is off if it rains.
      o.cancelled = o.reason.find("\xE5\x8F\x96\xE6\xB6\x88") != std::string::npos ||                       // 取消
                    o.area.find("\xE5\x8F\x96\xE6\xB6\x88\xE5\x81\x9C\xE9\x9B\xBB") != std::string::npos;  // 取消停電
      o.link = BranchUrl(base, b);
      if (std::none_of(out.begin(), out.end(), [&](const Outage& x) { return x.id == o.id; })) out.push_back(std::move(o));
    }
  }
  return "";
}

// Both kinds, by start (then the id), each once.
inline std::vector<Outage> SortOutages(std::vector<Outage> v) {
  std::sort(v.begin(), v.end(), [](const Outage& a, const Outage& b) { return a.start != b.start ? a.start < b.start : a.id < b.id; });
  return v;
}

// ---------- where the user lives ----------
// A town as written in the lists: 1 to 5 characters ending in 區, 鄉, 鎮 or 市.
inline bool IsTownText(std::string_view s) {
  if (s.size() < 6 || s.size() > 18) return false;
  const std::string_view last = s.substr(s.size() - 3);
  return last == "\xE5\x8D\x80" || last == "\xE9\x84\x89" || last == "\xE9\x8E\xAE" || last == "\xE5\xB8\x82";  // 區 鄉 鎮 市
}
inline bool IsTownCode(std::string_view s) { return s.empty() || (s.size() == 8 && std::all_of(s.begin(), s.end(), IsDigit)); }

struct Place {
  std::string county, town, townCode;  // townCode: Taiwan Water's ("" where it doesn't serve)
  std::vector<std::string> keywords;   // Keywords(); none: the whole town
};

// Whether `text` (folded) names `county`+`town`, or names the town and no county at all (some
// branches write only "大肚區").
inline bool NamesPlace(const std::string& text, const Place& at) {
  if (text.find(at.county + at.town) != std::string::npos) return true;
  if (text.find(at.town) == std::string::npos) return false;
  for (const auto c : kCounties)
    if (text.find(c) != std::string::npos) return false;
  return true;
}

// Whether an outage is where the user lives: water by the town's code (or the text where it has
// none), power by the text; then any keyword in its area.
inline bool Matches(const Outage& o, const Place& at) {
  const std::string text = Fold(o.area);
  bool here;
  if (o.kind == 'w' && !o.towns.empty()) here = !at.townCode.empty() && std::find(o.towns.begin(), o.towns.end(), at.townCode) != o.towns.end();
  else here = NamesPlace(text, at);
  if (!here) return false;
  if (at.keywords.empty()) return true;
  return std::any_of(at.keywords.begin(), at.keywords.end(), [&](const std::string& k) { return text.find(k) != std::string::npos; });
}

// ---------- what to notify about ----------
// New notices: not among `seen` (the ids of the last fetch of that kind), matching, and not over.
// The first fetch only learns.
inline std::vector<size_t> NewOutages(const std::vector<Outage>& v, const std::vector<std::string>& seen, bool first, long long now, const Place& at) {
  std::vector<size_t> out;
  if (first) return out;
  for (size_t i = 0; i < v.size(); i++) {
    const Outage& o = v[i];
    if (o.ended || o.cancelled || o.end <= now || std::find(seen.begin(), seen.end(), o.id) != seen.end()) continue;
    if (Matches(o, at)) out.push_back(i);
  }
  return out;
}
inline std::vector<std::string> IdsOf(const std::vector<Outage>& v) {
  std::vector<std::string> ids;
  for (const Outage& o : v) ids.push_back(o.id);
  return ids;
}

// The reminder: `hour`:00 on the day before the outage starts, Taiwan time (hour 0: none).
inline long long RemindAt(const Outage& o, int hour) { return hour ? (TaiwanDay(o.start) - 1) * kDay + hour * kHour - kTaiwan : 0; }
// Reminders due: matching, not over or begun, past RemindAt, not reminded yet.
inline std::vector<size_t> RemindersDue(const std::vector<Outage>& v, const std::vector<std::string>& reminded, long long now, int hour, const Place& at) {
  std::vector<size_t> out;
  if (!hour) return out;
  for (size_t i = 0; i < v.size(); i++) {
    const Outage& o = v[i];
    if (o.ended || o.cancelled || now >= o.start || now < RemindAt(o, hour) || std::find(reminded.begin(), reminded.end(), o.id) != reminded.end()) continue;
    if (Matches(o, at)) out.push_back(i);
  }
  return out;
}

// ---------- the words of a notification ----------
struct NoticeWords {
  const char *water, *low, *power;  // the kinds: 停水, 降壓, 停電
  const char* newTitle;             // {1} the kind, {2} the time ("12/20 08:00–18:00")
  const char* remindTitle;          // {1} the kind, {2} the time
  const char* body;                 // {1} the place, {2} the area (its start)
};
inline const char* KindWord(const Outage& o, const NoticeWords& w) { return o.kind == 'p' ? w.power : o.lowPressure ? w.low : w.water; }
// The area in one line of at most `max` bytes ("…" after a cut).
inline std::string Snippet(std::string_view area, size_t max) {
  std::string s;
  for (const auto line : Split(area, "\n")) s += (s.empty() ? "" : " ") + Squeeze(line);
  if (s.size() <= max) return s;
  return std::string(CutUtf8(s, max)) + "\xE2\x80\xA6";
}
inline std::pair<std::string, std::string> OutageNotice(const Outage& o, bool remind, const std::string& place, const NoticeWords& w) {
  return {Fill(remind ? w.remindTitle : w.newTitle, {KindWord(o, w), PeriodText(o.start, o.end)}), Fill(w.body, {place, Snippet(o.area, 150)})};
}

// ---------- the tray's tooltip ----------
// The tooltip: `head`, then as many `lines` as fit in `max` UTF-16 units (Windows keeps 127).
inline std::string JoinTip(const std::string& head, const std::vector<std::string>& lines, size_t max = 127) {
  std::string s(CutUtf8(head, max));
  while (Utf16Size(s) > max) s = std::string(CutUtf8(s, s.size() - 1));
  for (const std::string& l : lines) {
    if (l.empty()) continue;
    if (Utf16Size(s) + 1 + Utf16Size(l) > max) break;
    s += '\n' + l;
  }
  return s;
}
// The next matching outage of `kind` not over yet (null: none).
inline const Outage* NextOutage(const std::vector<Outage>& v, char kind, long long now, const Place& at) {
  for (const Outage& o : v)
    if (o.kind == kind && !o.ended && !o.cancelled && o.end > now && Matches(o, at)) return &o;
  return nullptr;
}

// ---------- settings.txt ----------
// key=value lines. Unknown keys are ignored, so an older app reads a newer file.
// A new setting: add it to Settings, SetValue, SaveSettings and SettingsJson (and the page).
struct Settings {
  std::string lang = "auto";          // auto (follow Windows), en or zh-TW
  std::string county = "臺北市";      // kCounties
  std::string town = "中正區";        // IsTownText
  std::string townCode;               // Taiwan Water's code of the town: "" where it doesn't serve
  std::string keywords;               // streets or villages to narrow it to (Keywords); "" the whole town
  bool water = true, power = true;    // which kinds to watch
  bool notifyNew = true;              // tell about a new notice
  int remindHour = 20;                // remind the day before at this hour: 0 off, IsRemindHour
  bool showAll = false;               // the window lists the whole county
  bool trayTip = false;               // the "still in the tray" notification was shown once
};
inline bool IsRemindHour(long long h) { return h == 0 || h == 8 || h == 12 || h == 18 || h == 20 || h == 21; }
inline bool IsKeywordText(std::string_view s) {
  return s.size() <= 100 && std::none_of(s.begin(), s.end(), [](char c) { return (unsigned char)c < 0x20 || c == '='; });
}
inline Place PlaceOf(const Settings& s) { return {s.county, s.town, s.townCode, Keywords(s.keywords)}; }

inline bool SetValue(Settings& s, std::string_view k, std::string_view v) {
  k = Trim(k);
  v = Trim(v);
  auto flag = [&](bool& b) {
    if (v != "0" && v != "1") return false;
    b = v == "1";
    return true;
  };
  if (k == "lang") {
    s.lang = v == "en" || v == "zh-TW" ? std::string(v) : "auto";
    return true;
  }
  if (k == "county") {
    if (!IsCounty(v)) return false;
    s.county = std::string(v);
    return true;
  }
  if (k == "town") {
    if (!IsTownText(v)) return false;
    s.town = std::string(v);
    return true;
  }
  if (k == "townCode") {
    if (!IsTownCode(v)) return false;
    s.townCode = std::string(v);
    return true;
  }
  if (k == "keywords") {
    if (!IsKeywordText(v)) return false;
    s.keywords = std::string(v);
    return true;
  }
  if (k == "remindHour") {
    const long long n = ParseNum(v, 0, 23);
    if (!IsRemindHour(n)) return false;
    s.remindHour = (int)n;
    return true;
  }
  if (k == "water") return flag(s.water);
  if (k == "power") return flag(s.power);
  if (k == "notifyNew") return flag(s.notifyNew);
  if (k == "showAll") return flag(s.showAll);
  if (k == "trayTip") return flag(s.trayTip);
  return false;
}

inline Settings LoadSettings(std::string_view text) {
  Settings s;
  for (auto line : Lines(text)) {
    const size_t eq = line.find('=');
    if (eq != std::string_view::npos) SetValue(s, line.substr(0, eq), line.substr(eq + 1));
  }
  return s;
}

inline std::string SaveSettings(const Settings& s) {
  auto b = [](bool v) { return v ? "1" : "0"; };
  return "lang=" + s.lang + "\ncounty=" + s.county + "\ntown=" + s.town + "\ntownCode=" + s.townCode + "\nkeywords=" + s.keywords +
         "\nwater=" + b(s.water) + "\npower=" + b(s.power) + "\nnotifyNew=" + b(s.notifyNew) + "\nremindHour=" + std::to_string(s.remindHour) +
         "\nshowAll=" + b(s.showAll) + "\ntrayTip=" + b(s.trayTip) + "\n";
}

inline std::string SettingsJson(const Settings& s) {
  auto b = [](bool v) { return v ? "true" : "false"; };
  return "{\"lang\":" + JsonStr(s.lang) + ",\"county\":" + JsonStr(s.county) + ",\"town\":" + JsonStr(s.town) + ",\"townCode\":" + JsonStr(s.townCode) +
         ",\"keywords\":" + JsonStr(s.keywords) + ",\"water\":" + b(s.water) + ",\"power\":" + b(s.power) + ",\"notifyNew\":" + b(s.notifyNew) +
         ",\"remindHour\":" + std::to_string(s.remindHour) + ",\"showAll\":" + b(s.showAll) + "}";
}

// ---------- state.txt ----------
// What has been seen and told, so a restart doesn't tell again: "w <id>" / "p <id>" per notice in
// the last fetch of each kind, "r <id> <end ms>" per reminder given, "fetched w" / "fetched p
// <county>" once each kind was fetched (power: for that county).
struct State {
  std::vector<std::string> water, power;               // the ids of the last fetch
  std::vector<std::pair<std::string, long long>> reminded;  // id, the outage's end
  bool waterFetched = false;
  std::string powerCounty;  // the county the power ids are of ("": none fetched)
};

inline bool IsIdText(std::string_view s) {
  return !s.empty() && s.size() <= 60 && std::all_of(s.begin(), s.end(), [](char c) { return IsAlnum(c) || c == ':' || c == '-'; });
}

inline State LoadState(std::string_view text) {
  State st;
  for (auto line : Lines(text)) {
    const auto f = Split(Trim(line), " ");
    if (f.size() == 2 && (f[0] == "w" || f[0] == "p") && IsIdText(f[1])) (f[0] == "w" ? st.water : st.power).emplace_back(f[1]);
    else if (f.size() == 3 && f[0] == "r" && IsIdText(f[1]) && ParseNum(f[2], 1, 999999999999999LL) > 0)
      st.reminded.emplace_back(std::string(f[1]), ParseNum(f[2], 1, 999999999999999LL));
    else if (f.size() == 2 && f[0] == "fetched" && f[1] == "w") st.waterFetched = true;
    else if (f.size() == 3 && f[0] == "fetched" && f[1] == "p" && IsCounty(f[2])) st.powerCounty = std::string(f[2]);
  }
  return st;
}

inline std::string SaveState(const State& st) {
  std::string s = "# outage-alert: what has been seen and told\n";
  if (st.waterFetched) s += "fetched w\n";
  if (!st.powerCounty.empty()) s += "fetched p " + st.powerCounty + "\n";
  for (const auto& id : st.water) s += "w " + id + "\n";
  for (const auto& id : st.power) s += "p " + id + "\n";
  for (const auto& r : st.reminded) s += "r " + r.first + " " + std::to_string(r.second) + "\n";
  return s;
}

// Reminders of outages over for a day are forgotten.
inline void PruneReminded(State& st, long long now) {
  st.reminded.erase(std::remove_if(st.reminded.begin(), st.reminded.end(), [&](const auto& r) { return r.second < now - kDay; }), st.reminded.end());
}
inline bool WasReminded(const State& st, const std::string& id) {
  return std::any_of(st.reminded.begin(), st.reminded.end(), [&](const auto& r) { return r.first == id; });
}

// ---------- when to fetch ----------
// Notices come days ahead: water every 2 hours, power every 3 (one page per office of the county);
// a failure tries again in 15 minutes.
constexpr long long kWaterEvery = 2 * kHour, kPowerEvery = 3 * kHour, kRetry = 15 * kMinute;
inline long long NextAt(long long now, long long last, bool ok, long long every) {
  if (!last) return now;
  return last + (ok ? every : std::min(every, kRetry));
}

// ---------- JSON for the page ----------
// Each outage with whether it is where the user lives.
inline std::string OutagesJson(const std::vector<Outage>& v, const Place& at) {
  std::string o = "[";
  for (const Outage& x : v) {
    if (o.size() > 1) o += ',';
    o += std::string("{\"id\":") + JsonStr(x.id) + ",\"kind\":\"" + x.kind + "\",\"start\":" + std::to_string(x.start) +
         ",\"end\":" + std::to_string(x.end) + ",\"area\":" + JsonStr(x.area) + ",\"reason\":" + JsonStr(x.reason) +
         ",\"planned\":" + (x.planned ? "true" : "false") + ",\"low\":" + (x.lowPressure ? "true" : "false") +
         ",\"ended\":" + (x.ended ? "true" : "false") + ",\"cancelled\":" + (x.cancelled ? "true" : "false") + ",\"link\":" + JsonStr(x.link) + ",\"towns\":[";
    for (size_t i = 0; i < x.towns.size(); i++) o += (i ? "," : "") + JsonStr(x.towns[i]);
    o += std::string("],\"match\":") + (Matches(x, at) ? "true" : "false") + "}";
  }
  return o + "]";
}

}  // namespace core
