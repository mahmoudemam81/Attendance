#pragma once
#include "app.h"

// ---------- fixed Arabic value lists (identical to the original app) ----------
extern const wchar_t* kAttPresent;      // حاضر
extern const wchar_t* kAttAbsent;       // غائب
extern const wchar_t* kAttLeave;        // إجازة
extern const wchar_t* kAttMission;      // مأمورية
extern const wchar_t* kAttPermission;   // إذن
extern const wchar_t* kAttWeeklyRest;   // راحة أسبوعية
extern const wchar_t* kAttHoliday;      // عطلة رسمية

extern const wchar_t* kLeaveAnnual;     // اعتيادية
extern const wchar_t* kLeaveCasual;     // عارضة
extern const wchar_t* kLeaveSick;       // مرضية

extern const wchar_t* kSvcActive;       // على رأس العمل
extern const wchar_t* kSvcDelegated;    // منتدب
extern const wchar_t* kSvcLongLeave;    // إجازة طويلة
extern const wchar_t* kSvcLeft;         // ترك الخدمة

vector<wstring> AllAttendanceStatuses();
vector<wstring> AllLeaveTypes();
vector<wstring> AllServiceStatuses();

const int kCasualDaysPerYear = 7;
const int kPermissionsPerMonth = 3;

struct Employee {
    wstring id, no, name, job, grade, status;
    bool isDeleted = false;
    int annualDays = 0;      // annual balance for the requested year
};

struct AttRow {
    wstring empId, empNo, empName, job;
    wstring status, leaveType, note;
    bool isAutoWeeklyRest = false;
    bool dirty = false;
    wstring existingId;      // empty when there is no stored record yet
};

struct LeaveRec {
    wstring id, empId, empName, type, from, to, note, srcAttId;
    double days = 0;
    int year = 0;
    bool cancelled = false;
};

struct PermRec {
    wstring id, empId, empName, date, note, srcAttId;
    bool cancelled = false;
};

struct AuditEntry {
    wstring at, action, detail;
};

struct BalanceRow {
    wstring empId, empNo, empName;
    double annualEntitled = 0, annualUsed = 0;
    double casualEntitled = kCasualDaysPerYear, casualUsed = 0;
    double sickUsed = 0;
    double AnnualRemaining() const { return annualEntitled - annualUsed; }
    double CasualRemaining() const { return casualEntitled - casualUsed; }
};

struct PermSummaryRow {
    wstring empId, empNo, empName;
    int used = 0;
    vector<wstring> dates;
    int Remaining() const { return kPermissionsPerMonth - used; }
};

struct ReportRow {
    vector<wstring> cells;
};
