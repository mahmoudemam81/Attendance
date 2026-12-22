#include "ui.h"

using namespace Gdiplus;

namespace ui {

// ---------------- shared layout state ----------------
namespace {
Rect g_content;
Rect g_homeCards[4];
Rect g_homeTable;
Rect g_empSearch, g_empFilter, g_empTable;
Rect g_attDate, g_attSearch, g_attTable;
Rect g_leaveBalTable, g_leaveLogTable;
Rect g_permMonth, g_permSumTable, g_permLogTable;
Rect g_repKind, g_repFrom, g_repTo, g_repEmp, g_repTable;
Rect g_bkCards[4], g_bkAudit;
vector<Employee*> g_empView;
vector<AttRow*> g_attView;
Table g_leaveLog, g_permLog;
}  // namespace

static Rect ContentArea() {
    App& a = A();
    int top = S(64) + S(46);
    int bottom = a.height - S(28);
    return Rect(S(16), top + S(16), a.width - S(32), bottom - top - S(32));
}

// ---------------- data loading ----------------
void LoadEmployees() {
    App& a = A();
    wstring err;
    if (!a.db.LoadEmployees(a.year, a.employees, err)) ErrorBox(err);
}

void LoadAttendance() {
    App& a = A();
    wstring err;
    if (!a.db.LoadAttendance(a.attDate, a.attRows, err)) { ErrorBox(err); return; }
    wstring def = biz::DefaultStatusFor(a.attDate);
    for (size_t i = 0; i < a.attRows.size(); i++) {
        if (a.attRows[i].existingId.empty()) a.attRows[i].status = def;
    }
}

void LoadLeaves() {
    App& a = A();
    wstring err;
    if (!biz::LoadBalances(a.db, a.year, a.balances, err)) ErrorBox(err);
    if (!a.db.LoadLeaves(0, a.leaves, err)) ErrorBox(err);
}

void LoadPermissions() {
    App& a = A();
    wstring err;
    if (!biz::LoadPermissionSummary(a.db, a.permMonth, a.permSummary, err)) ErrorBox(err);
    if (!a.db.LoadPermissions(a.permMonth, a.perms, err)) ErrorBox(err);
}

void LoadHome() {
    App& a = A();
    wstring err;
    if (!a.db.LoadEmployees(a.year, a.employees, err)) { ErrorBox(err); return; }
    a.statPresent = a.statAbsent = a.statLeave = 0;
    if (!a.db.AttendanceSummary(TodayIso(), a.statPresent, a.statAbsent, a.statLeave, err)) {
        ErrorBox(err);
    }
    if (!a.db.RecentAttendance(TodayIso(), 8, a.recent, err)) ErrorBox(err);
}

void LoadReports() {
    App& a = A();
    wstring err;
    if (!a.db.LoadEmployees(a.year, a.employees, err)) { ErrorBox(err); return; }
    if (!biz::BuildReport(a.db, a.repKind, a.repFrom, a.repTo, a.repEmpId, a.report, err)) {
        if (!err.empty()) ErrorBox(err);
    }
}

void LoadBackup() {
    App& a = A();
    wstring err;
    a.db.CountRows("Employees", a.countEmployees, err);
    a.db.CountRows("Attendance", a.countAttendance, err);
    a.db.CountRows("Leaves", a.countLeaves, err);
    a.db.CountRows("Permissions", a.countPerms, err);
    a.db.LoadAudit(30, a.audit, err);
}

// ---------------- layout ----------------
static void BuildEmployeeView() {
    App& a = A();
    g_empView.clear();
    for (size_t i = 0; i < a.employees.size(); i++) {
        Employee& e = a.employees[i];
        if (a.empStatusFilter > 0) {
            vector<wstring> statuses = AllServiceStatuses();
            int idx = a.empStatusFilter - 1;
            if (idx < (int)statuses.size() && e.status != statuses[idx]) continue;
        }
        if (!a.empSearch.empty()) {
            if (!ContainsNoCase(e.name, a.empSearch) && !ContainsNoCase(e.no, a.empSearch) &&
                !ContainsNoCase(e.job, a.empSearch)) continue;
        }
        g_empView.push_back(&e);
    }
}

static void BuildAttendanceView() {
    App& a = A();
    g_attView.clear();
    for (size_t i = 0; i < a.attRows.size(); i++) {
        AttRow& r = a.attRows[i];
        if (!a.attSearch.empty()) {
            if (!ContainsNoCase(r.empName, a.attSearch) && !ContainsNoCase(r.empNo, a.attSearch)) continue;
        }
        g_attView.push_back(&r);
    }
}

void LayoutScreen(int screen) {
    App& a = A();
    ClearWidgets();
    g_content = ContentArea();
    Rect c = g_content;
    int gap = S(12);

    switch (screen) {
    case SC_HOME: {
        int cw = (c.w - gap * 3) / 4;
        for (int i = 0; i < 4; i++) g_homeCards[i] = Rect(c.right() - (i + 1) * cw - i * gap, c.y, cw, S(92));
        int by = c.y + S(92) + gap;
        AddButton(ID_HOME_GOTO_ATT, Rect(c.right() - S(150), by, S(150), S(36)), L"تسجيل حضور اليوم", 0);
        AddButton(ID_HOME_GOTO_EMP, Rect(c.right() - S(310), by, S(150), S(36)), L"ملفات العاملين", 1);
        AddButton(ID_HOME_GOTO_REP, Rect(c.right() - S(470), by, S(150), S(36)), L"التقارير", 1);
        g_homeTable = Rect(c.x, by + S(36) + gap, c.w, c.bottom() - by - S(36) - gap);
        vector<Column> cols;
        cols.push_back(Column(L"العامل", 300, AL_RIGHT));
        cols.push_back(Column(L"رقم العامل", 120, AL_CENTER));
        cols.push_back(Column(L"الحالة", 130, AL_CENTER));
        cols.push_back(Column(L"ملاحظات", 400, AL_RIGHT));
        a.table.Set(g_homeTable, cols, S(38), S(34));
        break;
    }
    case SC_EMPLOYEES: {
        int y = c.y;
        int bh = S(36);
        AddField(ID_EMP_SEARCH, Rect(c.right() - S(280), y, S(280), bh), a.empSearch);
        g_empFilter = Rect(c.right() - S(280) - gap - S(170), y, S(170), bh);
        AddButton(ID_EMP_STATUS, g_empFilter, L"", 4);
        int bx = g_empFilter.x - gap;
        AddButton(ID_EMP_ADD, Rect(bx - S(120), y, S(120), bh), L"إضافة عامل", 0);
        AddButton(ID_EMP_EDIT, Rect(bx - S(120) - gap - S(100), y, S(100), bh), L"تعديل", 1);
        AddButton(ID_EMP_DELETE, Rect(bx - S(120) - gap - S(100) - gap - S(100), y, S(100), bh), L"حذف", 2);
        AddButton(ID_EMP_STATEMENT, Rect(bx - S(120) - gap - S(100) - gap - S(100) - gap - S(120), y, S(120), bh),
                  L"كشف العامل", 3);
        g_empTable = Rect(c.x, y + bh + gap, c.w, c.bottom() - y - bh - gap);
        vector<Column> cols;
        cols.push_back(Column(L"رقم العامل", 110, AL_CENTER));
        cols.push_back(Column(L"الاسم", 300, AL_RIGHT));
        cols.push_back(Column(L"الوظيفة", 240, AL_RIGHT));
        cols.push_back(Column(L"الدرجة", 120, AL_RIGHT));
        cols.push_back(Column(L"حالة الخدمة", 160, AL_CENTER));
        cols.push_back(Column(L"رصيد الإجازات", 130, AL_CENTER));
        a.table.Set(g_empTable, cols, S(38), S(34));
        break;
    }
    case SC_ATTENDANCE: {
        int y = c.y;
        int bh = S(36);
        AddButton(ID_ATT_PREV, Rect(c.right() - S(34), y, S(34), bh), L"›", 1);
        AddField(ID_ATT_DATE, Rect(c.right() - S(34) - gap - S(130), y, S(130), bh), a.attDate);
        AddButton(ID_ATT_NEXT, Rect(c.right() - S(34) - gap - S(130) - gap - S(34), y, S(34), bh), L"‹", 1);
        int afterDate = c.right() - S(34) - gap - S(130) - gap - S(34);
        AddButton(ID_ATT_TODAY, Rect(afterDate - gap - S(90), y, S(90), bh), L"اليوم", 3);
        int x2 = afterDate - gap - S(90) - gap * 2;
        AddButton(ID_ATT_SAVE, Rect(x2 - S(150), y, S(150), bh), L"حفظ تسجيلات اليوم", 0);
        AddButton(ID_ATT_ALL, Rect(x2 - S(150) - gap - S(120), y, S(120), bh), L"الكل حاضر", 1);
        AddButton(ID_ATT_REST, Rect(x2 - S(150) - gap - S(120) - gap - S(160), y, S(160), bh),
                  L"تطبيق الراحة الأسبوعية", 3, IsWeekendIso(a.attDate));
        AddField(ID_ATT_SEARCH, Rect(c.x, y, S(240), bh), a.attSearch);
        g_attTable = Rect(c.x, y + bh + gap, c.w, c.bottom() - y - bh - gap);
        vector<Column> cols;
        cols.push_back(Column(L"العامل", 280, AL_RIGHT));
        cols.push_back(Column(L"رقم العامل", 100, AL_CENTER));
        cols.push_back(Column(L"الحالة", 150, AL_CENTER));
        cols.push_back(Column(L"نوع الإجازة", 140, AL_CENTER));
        cols.push_back(Column(L"ملاحظات", 320, AL_RIGHT));
        a.table.Set(g_attTable, cols, S(38), S(36));
        break;
    }
    case SC_LEAVES: {
        int y = c.y;
        int bh = S(36);
        AddButton(ID_LEAVE_ADD, Rect(c.right() - S(130), y, S(130), bh), L"تسجيل إجازة", 0);
        AddButton(ID_LEAVE_CANCEL, Rect(c.right() - S(130) - gap - S(130), y, S(130), bh), L"إلغاء المحدد", 2);
        int tablesTop = y + bh + gap;
        int avail = c.bottom() - tablesTop;
        int balH = (avail - gap) * 42 / 100;
        g_leaveBalTable = Rect(c.x, tablesTop, c.w, balH);
        g_leaveLogTable = Rect(c.x, tablesTop + balH + gap, c.w, avail - balH - gap);
        vector<Column> cols;
        cols.push_back(Column(L"العامل", 240, AL_RIGHT));
        cols.push_back(Column(L"رقم العامل", 100, AL_CENTER));
        cols.push_back(Column(L"اعتيادي مستحق", 120, AL_CENTER));
        cols.push_back(Column(L"مستخدم", 100, AL_CENTER));
        cols.push_back(Column(L"متبقي", 100, AL_CENTER));
        cols.push_back(Column(L"عارضة مستحق", 120, AL_CENTER));
        cols.push_back(Column(L"مستخدم", 100, AL_CENTER));
        cols.push_back(Column(L"متبقي", 100, AL_CENTER));
        a.table.Set(g_leaveBalTable, cols, S(38), S(34));
        break;
    }
    case SC_PERMISSIONS: {
        int y = c.y;
        int bh = S(36);
        AddButton(ID_PERM_PREV, Rect(c.right() - S(34), y, S(34), bh), L"›", 1);
        Rect monthBox(c.right() - S(34) - gap - S(120), y, S(120), bh);
        AddButton(ID_PERM_NEXT, Rect(monthBox.x - gap - S(34), y, S(34), bh), L"‹", 1);
        g_permMonth = monthBox;
        AddButton(ID_PERM_ADD, Rect(monthBox.x - gap - S(34) - gap * 2 - S(130), y, S(130), bh), L"تسجيل إذن", 0);
        AddButton(ID_PERM_CANCEL, Rect(monthBox.x - gap - S(34) - gap * 2 - S(130) - gap - S(130), y, S(130), bh),
                  L"إلغاء المحدد", 2);
        int top = y + bh + gap;
        int avail = c.bottom() - top;
        int sumH = (avail - gap) * 45 / 100;
        g_permSumTable = Rect(c.x, top, c.w, sumH);
        g_permLogTable = Rect(c.x, top + sumH + gap, c.w, avail - sumH - gap);
        vector<Column> cols;
        cols.push_back(Column(L"العامل", 260, AL_RIGHT));
        cols.push_back(Column(L"رقم العامل", 100, AL_CENTER));
        cols.push_back(Column(L"المستخدم", 110, AL_CENTER));
        cols.push_back(Column(L"المتبقي من 3", 120, AL_CENTER));
        cols.push_back(Column(L"تواريخ الأذونات", 400, AL_RIGHT));
        a.table.Set(g_permSumTable, cols, S(38), S(34));
        break;
    }
    case SC_REPORTS: {
        int y = c.y;
        int bh = S(36);
        g_repKind = Rect(c.right() - S(220), y, S(220), bh);
        AddButton(ID_REP_KIND, g_repKind, L"", 4);
        AddField(ID_REP_FROM, Rect(g_repKind.x - gap - S(130), y, S(130), bh), a.repFrom);
        AddField(ID_REP_TO, Rect(g_repKind.x - gap - S(130) - gap - S(130), y, S(130), bh), a.repTo);
        g_repEmp = Rect(g_repKind.x - gap - S(130) - gap - S(130) - gap - S(200), y, S(200), bh);
        AddButton(ID_REP_EMP, g_repEmp, L"", 4);
        int bx = g_repEmp.x - gap;
        AddButton(ID_REP_SHOW, Rect(bx - S(90), y, S(90), bh), L"عرض", 0);
        AddButton(ID_REP_PRINT, Rect(bx - S(90) - gap - S(90), y, S(90), bh), L"طباعة", 1);
        AddButton(ID_REP_CSV, Rect(bx - S(90) - gap - S(90) - gap - S(90), y, S(90), bh), L"تصدير CSV", 1);
        g_repTable = Rect(c.x, y + bh + gap, c.w, c.bottom() - y - bh - gap);
        vector<Column> cols;
        int n = (int)a.report.headers.size();
        if (n == 0) { cols.push_back(Column(L"—", 200, AL_RIGHT)); }
        for (int i = 0; i < n; i++) {
            int w = (c.w - S(4)) / (n > 0 ? n : 1);
            if (n == 2) w = (i == 0) ? c.w * 35 / 100 : c.w * 65 / 100;
            int al = (n == 2 && i == 1) ? AL_RIGHT : AL_CENTER;
            cols.push_back(Column(a.report.headers[i], w, al));
        }
        a.table.Set(g_repTable, cols, S(38), S(34));
        break;
    }
    case SC_BACKUP: {
        int cw = (c.w - gap * 3) / 4;
        for (int i = 0; i < 4; i++) g_bkCards[i] = Rect(c.right() - (i + 1) * cw - i * gap, c.y, cw, S(80));
        int by = c.y + S(80) + gap;
        AddButton(ID_BK_EXPORT, Rect(c.right() - S(180), by, S(180), S(36)), L"تصدير نسخة JSON", 0);
        AddButton(ID_BK_RESTORE, Rect(c.right() - S(180) - gap - S(180), by, S(180), S(36)), L"استعادة نسخة JSON", 1);
        g_bkAudit = Rect(c.x, by + S(36) + gap, c.w, c.bottom() - by - S(36) - gap);
        vector<Column> cols;
        cols.push_back(Column(L"التوقيت", 180, AL_CENTER));
        cols.push_back(Column(L"العملية", 200, AL_RIGHT));
        cols.push_back(Column(L"التفاصيل", 600, AL_RIGHT));
        a.table.Set(g_bkAudit, cols, S(38), S(32));
        break;
    }
    default: break;
    }
}

// ---------------- row helpers ----------------
static void RowBg(Graphics& g, const Table& t, int row, bool sel, bool hover) {
    Rect r = t.RowRect(row);
    if (sel) FillRect(g, r, C(0xEA, 0xF3, 0xFA));
    else if (hover) FillRect(g, r, C(0xF7, 0xFA, 0xFC));
    FillRect(g, Rect(r.x + S(10), r.bottom() - S(1), r.w - S(20), S(1)), C(0xEE, 0xF2, 0xF5));
}

static void DrawPill(Graphics& g, const Rect& box, const wstring& text, bool active) {
    FillRound(g, box, S(8), C(0xFF, 0xFF, 0xFF));
    StrokeRound(g, box, S(8), active ? C(0x1B, 0x6F, 0xA8) : C(0xDC, 0xE4, 0xEA), 1.0f);
    DrawStr(g, text, Rect(box.x + S(10), box.y, box.w - S(30), box.h), A().fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
    // chevron
    int cx = box.x + S(16), cy = box.y + box.h / 2;
    Pen pen(C(0x5B, 0x6B, 0x7A), 1.6f);
    g.DrawLine(&pen, cx - S(4), cy - S(2), cx, cy + S(3));
    g.DrawLine(&pen, cx, cy + S(3), cx + S(4), cy - S(2));
}

// ---------------- screens ----------------
void DrawHome(Graphics& g) {
    App& a = A();
    const wchar_t* labels[4] = { L"إجمالي العاملين", L"على رأس العمل", L"حضور اليوم", L"غياب اليوم" };
    int vals[4];
    vals[0] = (int)a.employees.size();
    vals[1] = 0;
    for (size_t i = 0; i < a.employees.size(); i++) if (a.employees[i].status == kSvcActive) vals[1]++;
    vals[2] = a.statPresent;
    vals[3] = a.statAbsent;
    Color dots[4] = { C(0x1B, 0x6F, 0xA8), C(0x1E, 0x7B, 0x3C), C(0x1E, 0x7B, 0x3C), C(0xB4, 0x23, 0x18) };
    for (int i = 0; i < 4; i++) {
        Rect card = g_homeCards[i];
        FillRound(g, card, S(10), C(0xFF, 0xFF, 0xFF));
        SolidBrush db(dots[i]);
        g.FillEllipse(&db, card.right() - S(26), card.y + S(18), S(8), S(8));
        DrawStr(g, labels[i], Rect(card.x + S(16), card.y + S(14), card.w - S(46), S(22)), a.fSmall,
                C(0x5B, 0x6B, 0x7A), AL_RIGHT);
        DrawStr(g, FormatInt(vals[i]), Rect(card.x + S(16), card.y + S(40), card.w - S(32), S(36)),
                a.fHuge, C(0x1F, 0x2A, 0x33), AL_RIGHT);
    }
    // table
    a.table.rowCount = (int)a.recent.size();
    a.table.Clamp();
    DrawTableCard(g, a.table);
    if (a.recent.empty()) {
        DrawEmptyRow(g, a.table, L"لا توجد تسجيلات حضور اليوم بعد");
    } else {
        for (int i = 0; i < (int)a.recent.size(); i++) {
            AttRow& r = a.recent[i];
            if (i < a.table.scroll || i >= a.table.scroll + a.table.RowsVisible()) continue;
            RowBg(g, a.table, i, false, false);
            Rect c0 = a.table.CellRect(i, 0), c1 = a.table.CellRect(i, 1);
            Rect c2 = a.table.CellRect(i, 2), c3 = a.table.CellRect(i, 3);
            DrawStr(g, r.empName, Rect(c0.x + S(10), c0.y, c0.w - S(20), c0.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
            DrawStr(g, r.empNo, Rect(c1.x, c1.y, c1.w, c1.h), a.fBody, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawBadge(g, c2, r.status);
            DrawStr(g, r.note, Rect(c3.x + S(10), c3.y, c3.w - S(20), c3.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
        }
    }
}

void DrawEmployees(Graphics& g) {
    App& a = A();
    BuildEmployeeView();
    // search box frame
    Rect sf(a.fields.empty() ? g_empSearch : g_empSearch);
    FillRound(g, g_empSearch, S(8), C(0xFF, 0xFF, 0xFF));
    StrokeRound(g, g_empSearch, S(8), C(0xC3, 0xD2, 0xDD), 1.0f);
    vector<wstring> statuses = AllServiceStatuses();
    wstring filterText = a.empStatusFilter == 0 ? L"كل الحالات" : statuses[a.empStatusFilter - 1];
    DrawPill(g, g_empFilter, filterText, a.empStatusFilter > 0);

    a.table.rowCount = (int)g_empView.size();
    a.table.Clamp();
    DrawTableCard(g, a.table);
    if (g_empView.empty()) {
        DrawEmptyRow(g, a.table, L"لا يوجد عاملون مطابقون للبحث");
    } else {
        int vis = a.table.RowsVisible();
        for (int i = a.table.scroll; i < (int)g_empView.size() && i < a.table.scroll + vis; i++) {
            Employee& e = *g_empView[i];
            RowBg(g, a.table, i, i == a.empSel, i == a.table.hover);
            Rect c0 = a.table.CellRect(i, 0), c1 = a.table.CellRect(i, 1), c2 = a.table.CellRect(i, 2);
            Rect c3 = a.table.CellRect(i, 3), c4 = a.table.CellRect(i, 4), c5 = a.table.CellRect(i, 5);
            DrawStr(g, e.no, Rect(c0.x, c0.y, c0.w, c0.h), a.fBold, C(0x1B, 0x6F, 0xA8), AL_CENTER);
            DrawStr(g, e.name, Rect(c1.x + S(10), c1.y, c1.w - S(20), c1.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
            DrawStr(g, e.job, Rect(c2.x + S(10), c2.y, c2.w - S(20), c2.h), a.fBody, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
            DrawStr(g, e.grade, Rect(c3.x + S(10), c3.y, c3.w - S(20), c3.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
            DrawStr(g, e.status, Rect(c4.x, c4.y, c4.w, c4.h), a.fSmall,
                    e.status == kSvcActive ? C(0x1E, 0x7B, 0x3C) : C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, FormatInt(e.annualDays), Rect(c5.x, c5.y, c5.w, c5.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_CENTER);
        }
    }
}

void DrawAttendance(Graphics& g) {
    App& a = A();
    BuildAttendanceView();
    FillRound(g, g_attDate, S(8), C(0xFF, 0xFF, 0xFF));
    StrokeRound(g, g_attDate, S(8), C(0xC3, 0xD2, 0xDD), 1.0f);
    FillRound(g, g_attSearch, S(8), C(0xFF, 0xFF, 0xFF));
    StrokeRound(g, g_attSearch, S(8), C(0xC3, 0xD2, 0xDD), 1.0f);
    DrawStr(g, ArabicLongDate(a.attDate), Rect(g_attDate.x - S(260), g_attDate.y, S(250), g_attDate.h),
            a.fSmall, C(0x5B, 0x6B, 0x7A), AL_LEFT);

    a.table.rowCount = (int)g_attView.size();
    a.table.Clamp();
    DrawTableCard(g, a.table);
    if (g_attView.empty()) {
        DrawEmptyRow(g, a.table, L"لا يوجد عاملون");
    } else {
        int vis = a.table.RowsVisible();
        for (int i = a.table.scroll; i < (int)g_attView.size() && i < a.table.scroll + vis; i++) {
            AttRow& r = *g_attView[i];
            RowBg(g, a.table, i, i == a.attSel, i == a.table.hover);
            Rect c0 = a.table.CellRect(i, 0), c1 = a.table.CellRect(i, 1), c2 = a.table.CellRect(i, 2);
            Rect c3 = a.table.CellRect(i, 3), c4 = a.table.CellRect(i, 4);
            DrawStr(g, r.empName, Rect(c0.x + S(10), c0.y, c0.w - S(20), c0.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
            DrawStr(g, r.empNo, Rect(c1.x, c1.y, c1.w, c1.h), a.fBody, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawBadge(g, c2, r.status);
            wstring lt = (r.status == kAttLeave) ? (r.leaveType.empty() ? wstring(kLeaveAnnual) : r.leaveType) : wstring();
            DrawStr(g, lt, Rect(c3.x, c3.y, c3.w, c3.h), a.fSmall,
                    lt.empty() ? C(0xB6, 0xBD, 0xC4) : C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, r.note, Rect(c4.x + S(10), c4.y, c4.w - S(20), c4.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
        }
    }
    if (IsWeekendIso(a.attDate)) {
        Rect hint(g_attTable.x + S(12), g_attTable.bottom() - S(44), g_attTable.w - S(24), S(32));
        FillRound(g, hint, S(8), C(0xFF, 0xF3, 0xE0));
        DrawStr(g, L"اليوم راحة أسبوعية (الجمعة/السبت) — استخدم زر «تطبيق الراحة الأسبوعية» لتسجيلها صريحًا.",
                Rect(hint.x + S(12), hint.y, hint.w - S(24), hint.h), a.fSmall, C(0xB5, 0x47, 0x08), AL_RIGHT);
    }
}

void DrawLeaves(Graphics& g) {
    App& a = A();
    // balances
    vector<Column> balCols = a.table.cols;
    a.table.rowCount = (int)a.balances.size();
    a.table.Clamp();
    DrawTableCard(g, a.table);
    if (a.balances.empty()) {
        DrawEmptyRow(g, a.table, L"لا يوجد عاملون");
    } else {
        int vis = a.table.RowsVisible();
        for (int i = a.table.scroll; i < (int)a.balances.size() && i < a.table.scroll + vis; i++) {
            BalanceRow& b = a.balances[i];
            RowBg(g, a.table, i, false, i == a.table.hover);
            Rect c0 = a.table.CellRect(i, 0), c1 = a.table.CellRect(i, 1), c2 = a.table.CellRect(i, 2);
            Rect c3 = a.table.CellRect(i, 3), c4 = a.table.CellRect(i, 4), c5 = a.table.CellRect(i, 5);
            Rect c6 = a.table.CellRect(i, 6), c7 = a.table.CellRect(i, 7);
            DrawStr(g, b.empName, Rect(c0.x + S(10), c0.y, c0.w - S(20), c0.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
            DrawStr(g, b.empNo, Rect(c1.x, c1.y, c1.w, c1.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, FormatNum(b.annualEntitled, 2), Rect(c2.x, c2.y, c2.w, c2.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_CENTER);
            DrawStr(g, FormatNum(b.annualUsed, 2), Rect(c3.x, c3.y, c3.w, c3.h), a.fBody, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, FormatNum(b.AnnualRemaining(), 2), Rect(c4.x, c4.y, c4.w, c4.h), a.fBold,
                    b.AnnualRemaining() < 0 ? C(0xB4, 0x23, 0x18) : C(0x1E, 0x7B, 0x3C), AL_CENTER);
            DrawStr(g, FormatNum(b.casualEntitled, 2), Rect(c5.x, c5.y, c5.w, c5.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_CENTER);
            DrawStr(g, FormatNum(b.casualUsed, 2), Rect(c6.x, c6.y, c6.w, c6.h), a.fBody, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, FormatNum(b.CasualRemaining(), 2), Rect(c7.x, c7.y, c7.w, c7.h), a.fBold,
                    b.CasualRemaining() < 0 ? C(0xB4, 0x23, 0x18) : C(0x1E, 0x7B, 0x3C), AL_CENTER);
        }
    }

    // leaves log
    Table& log = g_leaveLog;
    log = Table();
    vector<Column> cols;
    cols.push_back(Column(L"العامل", 220, AL_RIGHT));
    cols.push_back(Column(L"النوع", 110, AL_CENTER));
    cols.push_back(Column(L"من", 110, AL_CENTER));
    cols.push_back(Column(L"إلى", 110, AL_CENTER));
    cols.push_back(Column(L"الأيام", 80, AL_CENTER));
    cols.push_back(Column(L"السنة", 80, AL_CENTER));
    cols.push_back(Column(L"ملاحظات", 240, AL_RIGHT));
    cols.push_back(Column(L"الحالة", 110, AL_CENTER));
    log.Set(g_leaveLogTable, cols, S(38), S(34));
    log.rowCount = (int)a.leaves.size();
    log.sel = a.leaveSel;
    log.Clamp();
    DrawTableCard(g, log);
    if (a.leaves.empty()) {
        DrawEmptyRow(g, log, L"لا توجد إجازات مسجلة");
    } else {
        int vis = log.RowsVisible();
        for (int i = log.scroll; i < (int)a.leaves.size() && i < log.scroll + vis; i++) {
            LeaveRec& l = a.leaves[i];
            RowBg(g, log, i, i == a.leaveSel, false);
            Rect c0 = log.CellRect(i, 0), c1 = log.CellRect(i, 1), c2 = log.CellRect(i, 2);
            Rect c3 = log.CellRect(i, 3), c4 = log.CellRect(i, 4), c5 = log.CellRect(i, 5);
            Rect c6 = log.CellRect(i, 6), c7 = log.CellRect(i, 7);
            DrawStr(g, l.empName.empty() ? wstring(L"—") : l.empName, Rect(c0.x + S(10), c0.y, c0.w - S(20), c0.h),
                    a.fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
            DrawStr(g, l.type, Rect(c1.x, c1.y, c1.w, c1.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, l.from, Rect(c2.x, c2.y, c2.w, c2.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, l.to, Rect(c3.x, c3.y, c3.w, c3.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, FormatNum(l.days, 2), Rect(c4.x, c4.y, c4.w, c4.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_CENTER);
            DrawStr(g, FormatInt(l.year), Rect(c5.x, c5.y, c5.w, c5.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, l.note, Rect(c6.x + S(10), c6.y, c6.w - S(20), c6.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
            DrawStr(g, l.cancelled ? L"ملغاة" : L"سارية", Rect(c7.x, c7.y, c7.w, c7.h), a.fSmall,
                    l.cancelled ? C(0xB4, 0x23, 0x18) : C(0x1E, 0x7B, 0x3C), AL_CENTER);
        }
    }
    // keep the main table pointing at the balance table for click mapping
    a.table.Set(g_leaveBalTable, balCols, S(38), S(34));
}

void DrawPermissions(Graphics& g) {
    App& a = A();
    FillRound(g, g_permMonth, S(8), C(0xFF, 0xFF, 0xFF));
    StrokeRound(g, g_permMonth, S(8), C(0xDC, 0xE4, 0xEA), 1.0f);
    int y = _wtoi(a.permMonth.substr(0, 4).c_str());
    int m = _wtoi(a.permMonth.substr(5, 2).c_str());
    DrawStr(g, Fmt(L"%s %d", ArabicMonthName(m).c_str(), y), g_permMonth, a.fBody, C(0x1F, 0x2A, 0x33), AL_CENTER);

    a.table.rowCount = (int)a.permSummary.size();
    a.table.Clamp();
    DrawTableCard(g, a.table);
    if (a.permSummary.empty()) {
        DrawEmptyRow(g, a.table, L"لا يوجد عاملون");
    } else {
        int vis = a.table.RowsVisible();
        for (int i = a.table.scroll; i < (int)a.permSummary.size() && i < a.table.scroll + vis; i++) {
            PermSummaryRow& r = a.permSummary[i];
            RowBg(g, a.table, i, false, false);
            Rect c0 = a.table.CellRect(i, 0), c1 = a.table.CellRect(i, 1), c2 = a.table.CellRect(i, 2);
            Rect c3 = a.table.CellRect(i, 3), c4 = a.table.CellRect(i, 4);
            DrawStr(g, r.empName, Rect(c0.x + S(10), c0.y, c0.w - S(20), c0.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
            DrawStr(g, r.empNo, Rect(c1.x, c1.y, c1.w, c1.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, FormatInt(r.used), Rect(c2.x, c2.y, c2.w, c2.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_CENTER);
            DrawStr(g, FormatInt(r.Remaining()), Rect(c3.x, c3.y, c3.w, c3.h), a.fBold,
                    r.Remaining() <= 0 ? C(0xB4, 0x23, 0x18) : C(0x1E, 0x7B, 0x3C), AL_CENTER);
            wstring dates;
            for (size_t k = 0; k < r.dates.size(); k++) {
                if (k) dates += L" · ";
                dates += r.dates[k];
            }
            DrawStr(g, dates, Rect(c4.x + S(10), c4.y, c4.w - S(20), c4.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
        }
    }

    Table& log = g_permLog;
    log = Table();
    vector<Column> cols;
    cols.push_back(Column(L"العامل", 260, AL_RIGHT));
    cols.push_back(Column(L"التاريخ", 140, AL_CENTER));
    cols.push_back(Column(L"ملاحظات", 400, AL_RIGHT));
    cols.push_back(Column(L"الحالة", 120, AL_CENTER));
    log.Set(g_permLogTable, cols, S(38), S(34));
    log.rowCount = (int)a.perms.size();
    log.sel = a.permSel;
    log.Clamp();
    DrawTableCard(g, log);
    if (a.perms.empty()) {
        DrawEmptyRow(g, log, L"لا توجد أذونات في هذا الشهر");
    } else {
        int vis = log.RowsVisible();
        for (int i = log.scroll; i < (int)a.perms.size() && i < log.scroll + vis; i++) {
            PermRec& p = a.perms[i];
            RowBg(g, log, i, i == a.permSel, false);
            Rect c0 = log.CellRect(i, 0), c1 = log.CellRect(i, 1), c2 = log.CellRect(i, 2), c3 = log.CellRect(i, 3);
            DrawStr(g, p.empName.empty() ? wstring(L"—") : p.empName, Rect(c0.x + S(10), c0.y, c0.w - S(20), c0.h),
                    a.fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
            DrawStr(g, p.date, Rect(c1.x, c1.y, c1.w, c1.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, p.note, Rect(c2.x + S(10), c2.y, c2.w - S(20), c2.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
            DrawStr(g, p.cancelled ? L"ملغى" : L"ساري", Rect(c3.x, c3.y, c3.w, c3.h), a.fSmall,
                    p.cancelled ? C(0xB4, 0x23, 0x18) : C(0x1E, 0x7B, 0x3C), AL_CENTER);
        }
    }
}

void DrawReports(Graphics& g) {
    App& a = A();
    static const wchar_t* kinds[5] = { L"كشف الحضور الجماعي", L"تقرير الغياب", L"تقرير الإجازات",
                                       L"تقرير الأذونات", L"بيان عامل" };
    FillRound(g, g_repKind, S(8), C(0xFF, 0xFF, 0xFF));
    StrokeRound(g, g_repKind, S(8), C(0xDC, 0xE4, 0xEA), 1.0f);
    DrawPill(g, g_repKind, kinds[a.repKind < 0 || a.repKind > 4 ? 0 : a.repKind], true);
    FillRound(g, g_repFrom, S(8), C(0xFF, 0xFF, 0xFF));
    StrokeRound(g, g_repFrom, S(8), C(0xDC, 0xE4, 0xEA), 1.0f);
    FillRound(g, g_repTo, S(8), C(0xFF, 0xFF, 0xFF));
    StrokeRound(g, g_repTo, S(8), C(0xDC, 0xE4, 0xEA), 1.0f);
    DrawStr(g, L"من", Rect(g_repFrom.x - S(30), g_repFrom.y, S(28), g_repFrom.h), a.fSmall,
            C(0x5B, 0x6B, 0x7A), AL_LEFT);
    DrawStr(g, L"إلى", Rect(g_repTo.x - S(34), g_repTo.y, S(32), g_repTo.h), a.fSmall,
            C(0x5B, 0x6B, 0x7A), AL_LEFT);
    wstring empName = L"كل العاملين";
    if (!a.repEmpId.empty()) {
        for (size_t i = 0; i < a.employees.size(); i++) {
            if (a.employees[i].id == a.repEmpId) { empName = a.employees[i].name; break; }
        }
    }
    DrawPill(g, g_repEmp, empName, !a.repEmpId.empty());

    a.table.rowCount = (int)a.report.rows.size();
    a.table.Clamp();
    DrawTableCard(g, a.table);
    if (a.report.rows.empty()) {
        DrawEmptyRow(g, a.table, L"لا توجد بيانات — اختر الفترة واضغط «عرض»");
    } else {
        int vis = a.table.RowsVisible();
        int ncol = (int)a.report.headers.size();
        for (int i = a.table.scroll; i < (int)a.report.rows.size() && i < a.table.scroll + vis; i++) {
            RowBg(g, a.table, i, false, false);
            for (int c = 0; c < ncol; c++) {
                Rect cell = a.table.CellRect(i, c);
                wstring v = c < (int)a.report.rows[i].cells.size() ? a.report.rows[i].cells[c] : wstring();
                DrawStr(g, v, Rect(cell.x + S(8), cell.y, cell.w - S(16), cell.h), a.fBody,
                        C(0x1F, 0x2A, 0x33), a.table.cols[c].align);
            }
        }
    }
    if (!a.report.footer.empty()) {
        DrawStr(g, a.report.footer, Rect(a.table.area.x, a.table.area.y - S(26), a.table.area.w - S(16), S(20)),
                a.fSmall, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
    }
}

void DrawBackup(Graphics& g) {
    App& a = A();
    const wchar_t* labels[4] = { L"العاملون", L"سجلات الحضور", L"الإجازات", L"الأذونات" };
    int vals[4] = { a.countEmployees, a.countAttendance, a.countLeaves, a.countPerms };
    for (int i = 0; i < 4; i++) {
        Rect card = g_bkCards[i];
        FillRound(g, card, S(10), C(0xFF, 0xFF, 0xFF));
        DrawStr(g, labels[i], Rect(card.x + S(16), card.y + S(12), card.w - S(32), S(20)), a.fSmall,
                C(0x5B, 0x6B, 0x7A), AL_RIGHT);
        DrawStr(g, FormatInt(vals[i]), Rect(card.x + S(16), card.y + S(34), card.w - S(32), S(32)),
                a.fNum, C(0x1F, 0x2A, 0x33), AL_RIGHT);
    }
    a.table.rowCount = (int)a.audit.size();
    a.table.Clamp();
    DrawTableCard(g, a.table);
    if (a.audit.empty()) {
        DrawEmptyRow(g, a.table, L"سجل العمليات فارغ");
    } else {
        int vis = a.table.RowsVisible();
        for (int i = a.table.scroll; i < (int)a.audit.size() && i < a.table.scroll + vis; i++) {
            AuditEntry& e = a.audit[i];
            RowBg(g, a.table, i, false, false);
            Rect c0 = a.table.CellRect(i, 0), c1 = a.table.CellRect(i, 1), c2 = a.table.CellRect(i, 2);
            DrawStr(g, e.at, Rect(c0.x, c0.y, c0.w, c0.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_CENTER);
            DrawStr(g, e.action, Rect(c1.x + S(10), c1.y, c1.w - S(20), c1.h), a.fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
            DrawStr(g, e.detail, Rect(c2.x + S(10), c2.y, c2.w - S(20), c2.h), a.fSmall, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
        }
    }
}

// ---------------- interaction ----------------
void OnMouseMove(int x, int y) {
    App& a = A();
    int hot = -1;
    for (size_t i = 0; i < a.buttons.size(); i++) {
        if (a.buttons[i].enabled && a.buttons[i].r.Has(x, y)) { hot = a.buttons[i].id; break; }
    }
    bool changed = hot != a.hotButton;
    a.hotButton = hot;
    int row = a.table.RowAt(x, y);
    if (row != a.table.hover) { a.table.hover = row; changed = true; }
    if (changed) InvalidateRect(a.hwnd, nullptr, FALSE);
}

void OnWheel(int delta) {
    App& a = A();
    if (a.table.rowCount <= a.table.RowsVisible()) return;
    a.table.scroll -= (delta > 0 ? 1 : -1) * 3;
    a.table.Clamp();
    InvalidateRect(a.hwnd, nullptr, FALSE);
}

void OnDoubleClick(int x, int y) {
    App& a = A();
    int row = a.table.RowAt(x, y);
    if (row < 0) return;
    if (a.screen == SC_EMPLOYEES && row < (int)g_empView.size()) {
        a.empSel = row;
        ActEmployeeEdit();
    } else if (a.screen == SC_ATTENDANCE && row < (int)g_attView.size()) {
        // toggle status quickly on double click
        AttRow* r = g_attView[row];
        vector<wstring> statuses = AllAttendanceStatuses();
        int idx = 0;
        for (size_t i = 0; i < statuses.size(); i++) if (statuses[i] == r->status) idx = (int)i;
        idx = (idx + 1) % (int)statuses.size();
        r->status = statuses[idx];
        if (r->status != kAttLeave) r->leaveType.clear();
        r->dirty = true;
        InvalidateRect(a.hwnd, nullptr, FALSE);
    }
}

void OnClick(int x, int y, bool right) {
    App& a = A();
    (void)right;
    int tab = TabAt(x, y);
    if (tab >= 0) { Navigate(tab); return; }
    for (size_t i = 0; i < a.buttons.size(); i++) {
        if (a.buttons[i].enabled && a.buttons[i].r.Has(x, y)) {
            RunCommand(a.buttons[i].id);
            return;
        }
    }
    int row = a.table.RowAt(x, y);
    int col = a.table.ColAt(x, y);
    if (row < 0) return;
    switch (a.screen) {
    case SC_EMPLOYEES:
        if (row < (int)g_empView.size()) { a.empSel = row; InvalidateRect(a.hwnd, nullptr, FALSE); }
        break;
    case SC_ATTENDANCE: {
        if (row >= (int)g_attView.size()) break;
        AttRow* r = g_attView[row];
        a.attSel = row;
        if (col == 2) {
            vector<wstring> items = AllAttendanceStatuses();
            int cur = 0;
            for (size_t i = 0; i < items.size(); i++) if (items[i] == r->status) cur = (int)i;
            Rect anchor = a.table.CellRect(row, 2);
            ShowDropdown(anchor, items, cur, [r](int idx) {
                vector<wstring> st = AllAttendanceStatuses();
                if (idx < 0 || idx >= (int)st.size()) return;
                r->status = st[idx];
                if (r->status != kAttLeave) r->leaveType.clear();
                r->dirty = true;
                InvalidateRect(A().hwnd, nullptr, FALSE);
            });
        } else if (col == 3 && r->status == kAttLeave) {
            vector<wstring> items = AllLeaveTypes();
            int cur = 0;
            for (size_t i = 0; i < items.size(); i++) if (items[i] == r->leaveType) cur = (int)i;
            Rect anchor = a.table.CellRect(row, 3);
            ShowDropdown(anchor, items, cur, [r](int idx) {
                vector<wstring> lt = AllLeaveTypes();
                if (idx < 0 || idx >= (int)lt.size()) return;
                r->leaveType = lt[idx];
                r->dirty = true;
                InvalidateRect(A().hwnd, nullptr, FALSE);
            });
        } else if (col == 4) {
            wstring v = r->note;
            if (ShowInputBox(a.hwnd, L"ملاحظات", v)) {
                r->note = v;
                r->dirty = true;
                InvalidateRect(a.hwnd, nullptr, FALSE);
            }
        }
        InvalidateRect(a.hwnd, nullptr, FALSE);
        break;
    }
    case SC_LEAVES: {
        int lr = g_leaveLog.RowAt(x, y);
        if (lr >= 0 && lr < (int)a.leaves.size()) { a.leaveSel = lr; InvalidateRect(a.hwnd, nullptr, FALSE); }
        break;
    }
    case SC_PERMISSIONS: {
        int pr = g_permLog.RowAt(x, y);
        if (pr >= 0 && pr < (int)a.perms.size()) { a.permSel = pr; InvalidateRect(a.hwnd, nullptr, FALSE); }
        break;
    }
    default: break;
    }
}

}  // namespace ui
