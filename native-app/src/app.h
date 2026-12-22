#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <map>
#include <functional>
#include <algorithm>
#include <cstdio>
#include <cstdarg>
#include <cmath>

using std::wstring;
using std::vector;
using std::map;

// ---------- text helpers ----------
wstring Utf8ToW(const std::string& s);
std::string WToUtf8(const wstring& s);
wstring Fmt(const wchar_t* f, ...);
wstring Trim(const wstring& s);
wstring LowerW(const wstring& s);
bool ContainsNoCase(const wstring& hay, const wstring& needle);
bool EqualsNoCase(const wstring& a, const wstring& b);

// ---------- date helpers (all dates are ISO 'YYYY-MM-DD' strings) ----------
wstring TodayIso();
wstring NowStamp();                 // 'YYYY-MM-DD HH:MM:SS'
bool IsIsoDate(const wstring& s);
bool IsWeekendIso(const wstring& iso);
int  DayOfWeekIso(const wstring& iso);   // 0=Sunday .. 6=Saturday
wstring AddDaysIso(const wstring& iso, int delta);
wstring AddMonthsYm(const wstring& ym, int delta);  // 'YYYY-MM'
wstring YearOfIso(const wstring& iso);
wstring MonthOfIso(const wstring& iso);
wstring ArabicLongDate(const wstring& iso);
wstring ArabicMonthName(int month);
wstring HumanDate(const wstring& iso);
wstring ArabicDayName(const wstring& iso);      // الثلاثاء
wstring DateWithDay(const wstring& iso);        // 2026-12-22 (الثلاثاء)
wstring TimestampWithDay(const wstring& ts);    // 2026-12-22 (الثلاثاء) 14:05:00

// ---------- misc ----------
wstring ExeFolder();
wstring JoinPath(const wstring& a, const wstring& b);
bool  EnsureFolder(const wstring& path);
wstring FormatNum(double v, int decimals);
wstring FormatInt(int v);
wstring NewId();
