// Unit tests for the leave / balance / permission rules.
// They link against the very same db.cpp + biz_rules.cpp the app uses, and run
// against a throw-away in-memory SQLite database.
#include "../src/business.h"
#include <cstdio>

static int g_pass = 0;
static int g_fail = 0;
static int g_num = 0;

static void Check(bool ok, const wstring& name, const wstring& detail = wstring()) {
    g_num++;
    wstring line = Fmt(L"%ls %02d | %ls", ok ? L"PASS" : L"FAIL", g_num, name.c_str());
    if (!ok && !detail.empty()) line += L"   [" + detail + L"]";
    printf("%s\n", WToUtf8(line).c_str());
    fflush(stdout);
    if (ok) g_pass++; else g_fail++;
}

static wstring Num(double v) { return FormatNum(v, 2); }

struct Fixture {
    Db db;
    wstring err;
    wstring msg;

    bool open() {
        err.clear();
        msg.clear();
        if (!db.Open(L":memory:", err, msg)) {
            printf("cannot open the in-memory database: %s\n", WToUtf8(err).c_str());
            return false;
        }
        return true;
    }

    Employee AddEmp(const wchar_t* no, const wchar_t* name, int annual2026) {
        Employee e;
        e.no = no;
        e.name = name;
        e.job = L"مهندس";
        e.grade = L"الثانية";
        e.status = kSvcActive;
        e.annualDays = annual2026;
        wstring er;
        db.InsertEmployee(e, 2026, er);
        return e;
    }

    void SetAnnual(const Employee& e, int year, int days) {
        Employee copy = e;
        copy.annualDays = days;
        wstring er;
        db.UpdateEmployee(copy, year, er);
    }

    double Used(const wstring& empId, int year, const wstring& type) {
        double v = 0;
        wstring er;
        db.UsedLeaveDays(empId, year, type, L"", v, er);
        return v;
    }

    bool AddLeave(const Employee& e, const wchar_t* type, const wchar_t* from, const wchar_t* to,
                  LeaveRec* out = nullptr) {
        LeaveRec l;
        l.empId = e.id;
        l.empName = e.name;
        l.type = type;
        l.from = from;
        l.to = to;
        bool ok = biz::RecordLeave(db, l, err, msg);
        if (ok && out) *out = l;
        return ok;
    }

    bool AttendanceSave(const wstring& date, vector<AttRow>& rows) {
        return biz::SaveAttendance(db, date, rows, _wtoi(YearOfIso(date).c_str()), err, msg);
    }
};

// 1) annual leave Wed -> Mon: the weekend must not be counted
static void T1_WeekendNotCounted() {
    Fixture f;
    if (!f.open()) { Check(false, L"1) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    double d = biz::CountLeaveDays(f.db, e.id, kLeaveAnnual, L"2026-12-23", L"2026-12-28", f.err);
    Check(d == 4, L"1) إجازة اعتيادية الأربعاء 23/12 → الاثنين 28/12 = 4 أيام عمل (الويكند مستبعد)",
          Fmt(L"counted %ls", Num(d).c_str()));
}

// 2) a leave that crosses the new year is refused
static void T2_CrossYearRefused() {
    Fixture f;
    if (!f.open()) { Check(false, L"2) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    bool ok = f.AddLeave(e, kLeaveAnnual, L"2026-12-28", L"2027-01-03");
    Check(!ok && f.msg.find(L"رأس السنة") != wstring::npos,
          L"2) إجازة من 28/12/2026 إلى 3/1/2027 مرفوضة (تعبر رأس السنة)", f.msg);
}

// 3) casual balance is 7 per year
static void T3_CasualSevenDays() {
    Fixture f;
    if (!f.open()) { Check(false, L"3) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    LeaveRec l1, l2;
    bool a = f.AddLeave(e, kLeaveCasual, L"2026-12-13", L"2026-12-17", &l1);   // Sun..Thu = 5
    bool b = f.AddLeave(e, kLeaveCasual, L"2026-12-20", L"2026-12-21", &l2);   // Sun..Mon = 2
    bool c = f.AddLeave(e, kLeaveCasual, L"2026-12-22", L"2026-12-22");        // the 8th day
    Check(a && b && l1.days == 5 && l2.days == 2 && !c,
          L"3) عارضة: 5 + 2 = 7 أيام مقبولة واليوم الثامن مرفوض",
          Fmt(L"first=%ls(%ls) second=%ls(%ls) eighthAccepted=%d msg=%ls", a ? L"ok" : L"no",
              Num(l1.days).c_str(), b ? L"ok" : L"no", Num(l2.days).c_str(), (int)c, f.msg.c_str()));
}

// 4) sick leave never touches a balance and shows up as a total
static void T4_SickDoesNotDeduct() {
    Fixture f;
    if (!f.open()) { Check(false, L"4) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    LeaveRec l;
    bool ok = f.AddLeave(e, kLeaveSick, L"2026-12-01", L"2026-12-10", &l);
    double sick = 0;
    f.db.SickTotal(L"2026-12-01", L"2026-12-31", sick, f.err);
    double annual = f.Used(e.id, 2026, kLeaveAnnual);
    double casual = f.Used(e.id, 2026, kLeaveCasual);
    Check(ok && l.days == 10 && annual == 0 && casual == 0 && sick == 10,
          L"4) مرضية 10 أيام: محسوبة 10 ولا تخصم من الاعتيادي ولا العارضة وتظهر كإجمالي",
          Fmt(L"days=%ls annualUsed=%ls casualUsed=%ls sickTotal=%ls", Num(l.days).c_str(),
              Num(annual).c_str(), Num(casual).c_str(), Num(sick).c_str()));
}

// 5) annual balance 21 against a 25 working-day request
static void T5_AnnualOverBalance() {
    Fixture f;
    if (!f.open()) { Check(false, L"5) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    double d = biz::CountLeaveDays(f.db, e.id, kLeaveAnnual, L"2026-01-04", L"2026-02-05", f.err);
    bool ok = f.AddLeave(e, kLeaveAnnual, L"2026-01-04", L"2026-02-05");
    Check(d == 25 && !ok, L"5) رصيد اعتيادي 21 وطلب 25 يوم عمل → مرفوض",
          Fmt(L"counted=%ls accepted=%d msg=%ls", Num(d).c_str(), (int)ok, f.msg.c_str()));
}

// 6) attendance status "leave" then "present": the linked leave is cancelled and the balance returns
static void T6_AttendanceLeaveThenPresent() {
    Fixture f;
    if (!f.open()) { Check(false, L"6) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    vector<AttRow> rows;
    AttRow r;
    r.empId = e.id;
    r.empName = e.name;
    r.status = kAttLeave;
    r.leaveType = kLeaveAnnual;
    rows.push_back(r);
    bool first = f.AttendanceSave(L"2026-12-22", rows);
    double usedAfterLeave = f.Used(e.id, 2026, kLeaveAnnual);
    rows[0].status = kAttPresent;
    rows[0].leaveType.clear();
    bool second = f.AttendanceSave(L"2026-12-22", rows);
    double usedAfterPresent = f.Used(e.id, 2026, kLeaveAnnual);
    vector<LeaveRec> leaves;
    f.db.LoadLeaves(2026, leaves, f.err);
    bool cancelled = false;
    for (size_t i = 0; i < leaves.size(); i++) if (leaves[i].empId == e.id) cancelled = leaves[i].cancelled;
    Check(first && second && usedAfterLeave == 1 && usedAfterPresent == 0 && cancelled,
          L"6) حالة «إجازة» في الحضور تخصم يومًا، وتغييرها إلى «حاضر» يلغي السجل ويرجّع الرصيد",
          Fmt(L"save1=%d used1=%ls save2=%d used2=%ls cancelled=%d", (int)first,
              Num(usedAfterLeave).c_str(), (int)second, Num(usedAfterPresent).c_str(), (int)cancelled));
}

// 7) three permissions in a month, the fourth is refused
static void T7_PermissionLimit() {
    Fixture f;
    if (!f.open()) { Check(false, L"7) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    int accepted = 0;
    for (int i = 1; i <= 3; i++) {
        PermRec p;
        p.empId = e.id;
        p.empName = e.name;
        p.date = Fmt(L"2026-12-%02d", i);
        if (biz::RecordPermission(f.db, p, f.err, f.msg)) accepted++;
    }
    PermRec fourth;
    fourth.empId = e.id;
    fourth.empName = e.name;
    fourth.date = L"2026-12-04";
    bool ok4 = biz::RecordPermission(f.db, fourth, f.err, f.msg);
    Check(accepted == 3 && !ok4, L"7) 3 أذونات في ديسمبر مقبولة والرابع مرفوض",
          Fmt(L"accepted=%d fourth=%d msg=%ls", accepted, (int)ok4, f.msg.c_str()));
}

// 8) a fourth permission in another month is accepted
static void T8_PermissionNextMonth() {
    Fixture f;
    if (!f.open()) { Check(false, L"8) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    for (int i = 1; i <= 3; i++) {
        PermRec p;
        p.empId = e.id;
        p.empName = e.name;
        p.date = Fmt(L"2026-12-%02d", i);
        biz::RecordPermission(f.db, p, f.err, f.msg);
    }
    PermRec jan;
    jan.empId = e.id;
    jan.empName = e.name;
    jan.date = L"2027-01-05";
    bool ok = biz::RecordPermission(f.db, jan, f.err, f.msg);
    Check(ok, L"8) رابع إذن في شهر آخر (يناير) مقبول", f.msg);
}

// 9) cancelling a leave that came from an attendance row resets the row and the balance
static void T9_CancelAttendanceLeave() {
    Fixture f;
    if (!f.open()) { Check(false, L"9) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    vector<AttRow> rows;
    AttRow r;
    r.empId = e.id;
    r.empName = e.name;
    r.status = kAttLeave;
    r.leaveType = kLeaveAnnual;
    rows.push_back(r);
    bool saved = f.AttendanceSave(L"2026-12-22", rows);
    vector<LeaveRec> leaves;
    f.db.LoadLeaves(2026, leaves, f.err);
    wstring leaveId;
    for (size_t i = 0; i < leaves.size(); i++) if (leaves[i].empId == e.id && !leaves[i].cancelled) leaveId = leaves[i].id;
    bool cancelledOk = !leaveId.empty() && biz::CancelLeave(f.db, leaveId, f.err, f.msg);
    AttRow row;
    bool found = false;
    f.db.GetAttendanceRow(e.id, L"2026-12-22", row, found, f.err);
    wstring expected = biz::DefaultStatusFor(L"2026-12-22");
    double used = f.Used(e.id, 2026, kLeaveAnnual);
    Check(saved && cancelledOk && found && row.status == expected && used == 0,
          L"9) إلغاء إجازة مصدرها سطر حضور: السطر يرجع للحالة الافتراضية والرصيد يرجع",
          Fmt(L"saved=%d cancel=%d status=%ls expected=%ls used=%ls", (int)saved, (int)cancelledOk,
              row.status.c_str(), expected.c_str(), Num(used).c_str()));
}

// 10) a batch save with one failing row changes nothing at all
static void T10_BatchRollback() {
    Fixture f;
    if (!f.open()) { Check(false, L"10) فتح قاعدة الاختبار"); return; }
    Employee zero = f.AddEmp(L"1", L"بدون رصيد", 0);
    Employee normal = f.AddEmp(L"2", L"عادي", 21);
    vector<AttRow> rows;
    AttRow a;
    a.empId = zero.id;
    a.empName = zero.name;
    a.status = kAttLeave;
    a.leaveType = kLeaveAnnual;
    rows.push_back(a);
    AttRow b;
    b.empId = normal.id;
    b.empName = normal.name;
    b.status = kAttPresent;
    rows.push_back(b);
    bool saved = f.AttendanceSave(L"2026-12-15", rows);
    vector<AttRow> after;
    f.db.LoadAttendance(L"2026-12-15", after, f.err);
    int stored = 0;
    for (size_t i = 0; i < after.size(); i++) if (!after[i].existingId.empty()) stored++;
    vector<LeaveRec> leaves;
    f.db.LoadLeaves(2026, leaves, f.err);
    Check(!saved && stored == 0 && leaves.empty(),
          L"10) حفظ جماعي فيه سطر واحد فاشل: مفيش أي سطر اتحفظ (rollback كامل)",
          Fmt(L"saved=%d storedRows=%d leaves=%d msg=%ls", (int)saved, stored, (int)leaves.size(), f.msg.c_str()));
}

// 11) a manual "present" record inside an annual leave period makes that day count
static void T11_ManualRecordInsideLeave() {
    Fixture f;
    if (!f.open()) { Check(false, L"11) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    wstring er;
    f.db.InsertAttendance(NewId(), e.id, L"2026-12-25", kAttPresent, L"", L"", false, er);
    double d = biz::CountLeaveDays(f.db, e.id, kLeaveAnnual, L"2026-12-23", L"2026-12-28", f.err);
    Check(d == 5, L"11) يوم جمعة عليه سجل حضور يدوي «حاضر» داخل فترة إجازة → يتحسب (5 بدل 4)",
          Fmt(L"counted %ls", Num(d).c_str()));
}

// 12) a leave that starts and ends on a Friday is zero days and refused
static void T12_ZeroDaysRefused() {
    Fixture f;
    if (!f.open()) { Check(false, L"12) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    double d = biz::CountLeaveDays(f.db, e.id, kLeaveAnnual, L"2026-12-25", L"2026-12-25", f.err);
    bool ok = f.AddLeave(e, kLeaveAnnual, L"2026-12-25", L"2026-12-25");
    Check(d == 0 && !ok && f.msg.find(L"صفر") != wstring::npos,
          L"12) إجازة يوم الجمعة فقط = صفر أيام → مرفوضة",
          Fmt(L"counted=%ls accepted=%d msg=%ls", Num(d).c_str(), (int)ok, f.msg.c_str()));
}

// 13) attendance saved for a date in another year must book the leave in that year
static void T13_AttendanceYearOfDate() {
    Fixture f;
    if (!f.open()) { Check(false, L"13) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    f.SetAnnual(e, 2025, 21);
    vector<AttRow> rows;
    AttRow r;
    r.empId = e.id;
    r.empName = e.name;
    r.status = kAttLeave;
    r.leaveType = kLeaveAnnual;
    rows.push_back(r);
    bool saved = f.AttendanceSave(L"2025-12-30", rows);
    vector<LeaveRec> leaves;
    f.db.LoadLeaves(0, leaves, f.err);
    int year = 0;
    for (size_t i = 0; i < leaves.size(); i++) if (leaves[i].empId == e.id) year = leaves[i].year;
    double used2025 = f.Used(e.id, 2025, kLeaveAnnual);
    double used2026 = f.Used(e.id, 2026, kLeaveAnnual);
    Check(saved && year == 2025 && used2025 == 1 && used2026 == 0,
          L"13) حفظ حضور بتاريخ في سنة تانية يسجّل الإجازة على سنة التاريخ نفسها",
          Fmt(L"saved=%d leaveYear=%d used2025=%ls used2026=%ls msg=%ls", (int)saved, year,
              Num(used2025).c_str(), Num(used2026).c_str(), f.msg.c_str()));
}

// 14) recording a leave writes the daily attendance sheet (reverse sync)
static void T14_LeaveWritesAttendance() {
    Fixture f;
    if (!f.open()) { Check(false, L"14) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    bool ok = f.AddLeave(e, kLeaveAnnual, L"2026-12-23", L"2026-12-28");
    const wchar_t* days[6] = { L"2026-12-23", L"2026-12-24", L"2026-12-25", L"2026-12-26", L"2026-12-27", L"2026-12-28" };
    int leaveDays = 0, emptyDays = 0;
    bool typeOk = true;
    for (int i = 0; i < 6; i++) {
        AttRow row;
        bool found = false;
        f.db.GetAttendanceRow(e.id, days[i], row, found, f.err);
        if (found) {
            if (row.status == kAttLeave) leaveDays++;
            if (row.status == kAttLeave && row.leaveType != kLeaveAnnual) typeOk = false;
        } else {
            emptyDays++;
        }
    }
    Check(ok && leaveDays == 4 && emptyDays == 2 && typeOk,
          L"14) تسجيل إجازة اعتيادية 23→28/12 يكتب 4 أيام «إجازة» في الحضور بنوعها، والويكند يفضل فاضي",
          Fmt(L"leaveDays=%d emptyDays=%d typeOk=%d msg=%ls", leaveDays, emptyDays, (int)typeOk, f.msg.c_str()));
}

// 15) cancelling that leave clears the attendance days again
static void T15_CancelLeaveClearsAttendance() {
    Fixture f;
    if (!f.open()) { Check(false, L"15) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    LeaveRec l;
    if (!f.AddLeave(e, kLeaveAnnual, L"2026-12-23", L"2026-12-28", &l)) {
        Check(false, L"15) تسجيل إجازة للاختبار", f.msg);
        return;
    }
    bool cancelled = biz::CancelLeave(f.db, l.id, f.err, f.msg);
    const wchar_t* days[4] = { L"2026-12-23", L"2026-12-24", L"2026-12-27", L"2026-12-28" };
    int restored = 0;
    for (int i = 0; i < 4; i++) {
        AttRow row;
        bool found = false;
        f.db.GetAttendanceRow(e.id, days[i], row, found, f.err);
        if (found && row.status == biz::DefaultStatusFor(days[i])) restored++;
    }
    double used = f.Used(e.id, 2026, kLeaveAnnual);
    Check(cancelled && restored == 4 && used == 0,
          L"15) إلغاء الإجازة يرجّع أيام الحضور للحالة الافتراضية ويرجّع الرصيد",
          Fmt(L"cancelled=%d restored=%d used=%ls", (int)cancelled, restored, Num(used).c_str()));
}

// 16) a permission shows on the daily sheet as "إذن"
static void T16_PermissionWritesAttendance() {
    Fixture f;
    if (!f.open()) { Check(false, L"16) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    PermRec p;
    p.empId = e.id;
    p.empName = e.name;
    p.date = L"2026-12-22";
    p.note = L"ساعتين";
    bool ok = biz::RecordPermission(f.db, p, f.err, f.msg);
    AttRow row;
    bool found = false;
    f.db.GetAttendanceRow(e.id, L"2026-12-22", row, found, f.err);
    Check(ok && found && row.status == kAttPermission,
          L"16) تسجيل إذن في 22/12 يظهر في الحضور بحالة «إذن»",
          Fmt(L"ok=%d found=%d status=%ls msg=%ls", (int)ok, (int)found, row.status.c_str(), f.msg.c_str()));
}

// 17) a manual status inside the leave range is never overwritten
static void T17_ManualStatusSurvives() {
    Fixture f;
    if (!f.open()) { Check(false, L"17) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    wstring er;
    f.db.InsertAttendance(NewId(), e.id, L"2026-12-24", kAttAbsent, L"", L"بدون إخطار", false, er);
    bool ok = f.AddLeave(e, kLeaveAnnual, L"2026-12-23", L"2026-12-24");
    AttRow absent;
    bool foundAbsent = false;
    f.db.GetAttendanceRow(e.id, L"2026-12-24", absent, foundAbsent, f.err);
    AttRow first;
    bool foundFirst = false;
    f.db.GetAttendanceRow(e.id, L"2026-12-23", first, foundFirst, f.err);
    Check(ok && foundAbsent && absent.status == kAttAbsent && foundFirst && first.status == kAttLeave,
          L"17) يوم عليه «غائب» يدوي داخل فترة الإجازة مايتلمسش، وباقي الأيام تتكتب «إجازة»",
          Fmt(L"ok=%d absentStatus=%ls firstStatus=%ls", (int)ok, absent.status.c_str(), first.status.c_str()));
}

// 18) cancelling a permission clears its attendance day
static void T18_CancelPermissionClearsAttendance() {
    Fixture f;
    if (!f.open()) { Check(false, L"18) فتح قاعدة الاختبار"); return; }
    Employee e = f.AddEmp(L"1", L"عامل واحد", 21);
    PermRec p;
    p.empId = e.id;
    p.empName = e.name;
    p.date = L"2026-12-22";
    bool ok = biz::RecordPermission(f.db, p, f.err, f.msg);
    bool cancelled = ok && biz::CancelPermission(f.db, p.id, f.err, f.msg);
    AttRow row;
    bool found = false;
    f.db.GetAttendanceRow(e.id, L"2026-12-22", row, found, f.err);
    Check(ok && cancelled && found && row.status == biz::DefaultStatusFor(L"2026-12-22"),
          L"18) إلغاء الإذن يرجّع يوم الحضور للحالة الافتراضية",
          Fmt(L"ok=%d cancelled=%d status=%ls", (int)ok, (int)cancelled, row.status.c_str()));
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    printf("Attendance native - leave / balance / permission rule tests\n");
    printf("===========================================================\n");
    T1_WeekendNotCounted();
    T2_CrossYearRefused();
    T3_CasualSevenDays();
    T4_SickDoesNotDeduct();
    T5_AnnualOverBalance();
    T6_AttendanceLeaveThenPresent();
    T7_PermissionLimit();
    T8_PermissionNextMonth();
    T9_CancelAttendanceLeave();
    T10_BatchRollback();
    T11_ManualRecordInsideLeave();
    T12_ZeroDaysRefused();
    T13_AttendanceYearOfDate();
    T14_LeaveWritesAttendance();
    T15_CancelLeaveClearsAttendance();
    T16_PermissionWritesAttendance();
    T17_ManualStatusSurvives();
    T18_CancelPermissionClearsAttendance();
    printf("===========================================================\n");
    printf("passed: %d   failed: %d   total: %d\n", g_pass, g_fail, g_num);
    printf("%s\n", g_fail == 0 ? "ALL TESTS PASSED" : "TESTS FAILED");
    return g_fail == 0 ? 0 : 1;
}
