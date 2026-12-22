#include "app.h"
#include <ctime>

wstring Utf8ToW(const std::string& s) {
    if (s.empty()) return wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0) return wstring();
    wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n);
    return out;
}

std::string WToUtf8(const wstring& s) {
    if (s.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

wstring Fmt(const wchar_t* f, ...) {
    wchar_t buf[2048];
    buf[0] = 0;
    va_list ap;
    va_start(ap, f);
    _vsnwprintf(buf, 2047, f, ap);
    va_end(ap);
    buf[2047] = 0;
    return wstring(buf);
}

wstring Trim(const wstring& s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == L' ' || s[b] == L'\t' || s[b] == L'\r' || s[b] == L'\n')) b++;
    while (e > b && (s[e - 1] == L' ' || s[e - 1] == L'\t' || s[e - 1] == L'\r' || s[e - 1] == L'\n')) e--;
    return s.substr(b, e - b);
}

wstring LowerW(const wstring& s) {
    wstring o = s;
    for (size_t i = 0; i < o.size(); i++) o[i] = (wchar_t)towlower(o[i]);
    return o;
}

bool ContainsNoCase(const wstring& hay, const wstring& needle) {
    if (needle.empty()) return true;
    return LowerW(hay).find(LowerW(needle)) != wstring::npos;
}

bool EqualsNoCase(const wstring& a, const wstring& b) { return LowerW(a) == LowerW(b); }

// ---------------- dates ----------------
static bool ParseIso(const wstring& iso, int& y, int& m, int& d) {
    if (iso.size() < 10) return false;
    y = _wtoi(iso.substr(0, 4).c_str());
    m = _wtoi(iso.substr(5, 2).c_str());
    d = _wtoi(iso.substr(8, 2).c_str());
    return y > 1900 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

wstring TodayIso() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return Fmt(L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
}

wstring NowStamp() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return Fmt(L"%04d-%02d-%02d %02d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}

bool IsIsoDate(const wstring& s) {
    int y, m, d;
    return s.size() == 10 && ParseIso(s, y, m, d);
}

int DayOfWeekIso(const wstring& iso) {
    int y, m, d;
    if (!ParseIso(iso, y, m, d)) return 0;
    SYSTEMTIME st;
    ZeroMemory(&st, sizeof(st));
    st.wYear = (WORD)y; st.wMonth = (WORD)m; st.wDay = (WORD)d;
    FILETIME ft;
    if (!SystemTimeToFileTime(&st, &ft)) return 0;
    FILETIME lft;
    FileTimeToLocalFileTime(&ft, &lft);
    SYSTEMTIME out;
    FileTimeToSystemTime(&lft, &out);
    return (int)out.wDayOfWeek;
}

bool IsWeekendIso(const wstring& iso) {
    int dw = DayOfWeekIso(iso);
    return dw == 5 || dw == 6;   // Friday, Saturday
}

wstring AddDaysIso(const wstring& iso, int delta) {
    int y, m, d;
    if (!ParseIso(iso, y, m, d)) return iso;
    SYSTEMTIME st;
    ZeroMemory(&st, sizeof(st));
    st.wYear = (WORD)y; st.wMonth = (WORD)m; st.wDay = (WORD)d;
    FILETIME ft;
    SystemTimeToFileTime(&st, &ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    u.QuadPart += (LONGLONG)delta * 864000000000LL;
    ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart;
    SYSTEMTIME out;
    FileTimeToSystemTime(&ft, &out);
    return Fmt(L"%04d-%02d-%02d", out.wYear, out.wMonth, out.wDay);
}

wstring AddMonthsYm(const wstring& ym, int delta) {
    int y = _wtoi(ym.substr(0, 4).c_str());
    int m = _wtoi(ym.substr(5, 2).c_str());
    int total = y * 12 + (m - 1) + delta;
    int ny = total / 12, nm = total % 12;
    if (nm < 0) { nm += 12; ny -= 1; }
    return Fmt(L"%04d-%02d", ny, nm + 1);
}

wstring YearOfIso(const wstring& iso) { return iso.size() >= 4 ? iso.substr(0, 4) : wstring(L"0"); }
wstring MonthOfIso(const wstring& iso) { return iso.size() >= 7 ? iso.substr(0, 7) : wstring(L"0"); }

wstring ArabicMonthName(int month) {
    static const wchar_t* names[12] = { L"يناير", L"فبراير", L"مارس", L"أبريل", L"مايو", L"يونيو",
                                        L"يوليو", L"أغسطس", L"سبتمبر", L"أكتوبر", L"نوفمبر", L"ديسمبر" };
    if (month < 1 || month > 12) return wstring();
    return wstring(names[month - 1]);
}

wstring ArabicLongDate(const wstring& iso) {
    int y, m, d;
    if (!ParseIso(iso, y, m, d)) return iso;
    static const wchar_t* days[7] = { L"الأحد", L"الاثنين", L"الثلاثاء", L"الأربعاء", L"الخميس", L"الجمعة", L"السبت" };
    int dw = DayOfWeekIso(iso);
    return Fmt(L"%s %d %s %d", days[dw], d, ArabicMonthName(m).c_str(), y);
}

wstring HumanDate(const wstring& iso) { return iso; }

wstring ArabicDayName(const wstring& iso) {
    static const wchar_t* days[7] = { L"الأحد", L"الاثنين", L"الثلاثاء", L"الأربعاء",
                                      L"الخميس", L"الجمعة", L"السبت" };
    if (!IsIsoDate(iso)) return wstring();
    return wstring(days[DayOfWeekIso(iso)]);
}

wstring DateWithDay(const wstring& iso) {
    if (!IsIsoDate(iso)) return iso;
    return iso + L" (" + ArabicDayName(iso) + L")";
}

wstring TimestampWithDay(const wstring& ts) {
    if (ts.size() < 10) return ts;
    wstring date = ts.substr(0, 10);
    wstring rest = ts.substr(10);
    return DateWithDay(date) + rest;
}

// ---------------- paths ----------------
wstring ExeFolder() {
    wchar_t buf[MAX_PATH * 2];
    GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    wstring p(buf);
    size_t pos = p.find_last_of(L"\\/");
    if (pos != wstring::npos) p = p.substr(0, pos);
    return p;
}

wstring JoinPath(const wstring& a, const wstring& b) {
    if (a.empty()) return b;
    wchar_t last = a[a.size() - 1];
    if (last == L'\\' || last == L'/') return a + b;
    return a + L"\\" + b;
}

bool EnsureFolder(const wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) return true;
    return CreateDirectoryW(path.c_str(), nullptr) != 0;
}

wstring FormatNum(double v, int decimals) {
    wchar_t buf[64];
    if (decimals <= 0) {
        _snwprintf(buf, 63, L"%d", (int)floor(v + 0.5));
    } else {
        _snwprintf(buf, 63, L"%.*f", decimals, v);
        wstring s(buf);
        // trim trailing zeros
        if (s.find(L'.') != wstring::npos) {
            while (!s.empty() && s[s.size() - 1] == L'0') s.erase(s.size() - 1);
            if (!s.empty() && s[s.size() - 1] == L'.') s.erase(s.size() - 1);
        }
        return s;
    }
    buf[63] = 0;
    return wstring(buf);
}

wstring FormatInt(int v) { return Fmt(L"%d", v); }

static unsigned int g_idCounter = 0;

wstring NewId() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    g_idCounter++;
    unsigned int a = (unsigned int)GetTickCount();
    unsigned int b = (unsigned int)(st.wMilliseconds * 7919 + g_idCounter * 104729);
    unsigned int c = (unsigned int)((st.wSecond * 1000 + st.wMinute) * 2654435761u);
    unsigned int d = (unsigned int)((rand() << 16) ^ rand());
    return Fmt(L"%08x-%04x-%04x-%04x-%08x%04x", a, (b >> 16) & 0xFFFF, b & 0xFFFF,
               (c >> 16) & 0xFFFF, c, d & 0xFFFF);
}
