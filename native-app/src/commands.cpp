#include "ui.h"

using namespace Gdiplus;

namespace ui {

// forward decls from ui.cpp
int TabAt(int x, int y);
extern Rect g_leaveLogRect;
extern Rect g_permLogRect;

static int CurrentYear() { return A().year; }

void ActEmployeeAdd() {
    App& a = A();
    vector<FormField> f;
    FormField f1; f1.id = 1; f1.label = L"رقم العامل"; f1.type = 0; f.push_back(f1);
    FormField f2; f2.id = 2; f2.label = L"الاسم"; f2.type = 0; f.push_back(f2);
    FormField f3; f3.id = 3; f3.label = L"الوظيفة"; f3.type = 0; f.push_back(f3);
    FormField f4; f4.id = 4; f4.label = L"الدرجة"; f4.type = 0; f.push_back(f4);
    FormField f5; f5.id = 5; f5.label = L"حالة الخدمة"; f5.type = 1;
    f5.items = AllServiceStatuses(); f5.value = kSvcActive; f.push_back(f5);
    FormField f6; f6.id = 6; f6.label = L"رصيد الإجازات الاعتيادية"; f6.type = 3; f6.value = L"21"; f.push_back(f6);
    wstring errMsg;
    if (!ShowFormDialog(a.hwnd, L"إضافة عامل", f, errMsg)) return;
    Employee e;
    e.no = Trim(f[0].value);
    e.name = Trim(f[1].value);
    e.job = Trim(f[2].value);
    e.grade = Trim(f[3].value);
    e.status = f[4].value.empty() ? wstring(kSvcActive) : f[4].value;
    e.annualDays = _wtoi(f[5].value.c_str());
    if (e.no.empty() || e.name.empty()) { ErrorBox(L"رقم العامل والاسم مطلوبان."); return; }
    wstring err;
    if (a.db.EmpNoTaken(e.no, L"", err)) { ErrorBox(L"رقم العامل مستخدم بالفعل."); return; }
    if (!a.db.InsertEmployee(e, CurrentYear(), err)) { ErrorBox(err); return; }
    if (!a.db.AddAudit(L"إضافة عامل", e.no + L" — " + e.name, err)) { ErrorBox(err); return; }
    SetStatus(L"تمت إضافة العامل " + e.name);
    LoadEmployees();
    InvalidateRect(a.hwnd, nullptr, FALSE);
}

void ActEmployeeEdit() {
    App& a = A();
    if (a.empSel < 0 || a.empSel >= (int)a.employees.size()) { ErrorBox(L"اختر عاملًا أولًا."); return; }
    Employee cur = a.employees[a.empSel];
    vector<FormField> f;
    FormField f1; f1.id = 1; f1.label = L"رقم العامل"; f1.type = 0; f1.value = cur.no; f.push_back(f1);
    FormField f2; f2.id = 2; f2.label = L"الاسم"; f2.type = 0; f2.value = cur.name; f.push_back(f2);
    FormField f3; f3.id = 3; f3.label = L"الوظيفة"; f3.type = 0; f3.value = cur.job; f.push_back(f3);
    FormField f4; f4.id = 4; f4.label = L"الدرجة"; f4.type = 0; f4.value = cur.grade; f.push_back(f4);
    FormField f5; f5.id = 5; f5.label = L"حالة الخدمة"; f5.type = 1;
    f5.items = AllServiceStatuses(); f5.value = cur.status; f.push_back(f5);
    FormField f6; f6.id = 6; f6.label = L"رصيد الإجازات الاعتيادية"; f6.type = 3;
    f6.value = FormatInt(cur.annualDays); f.push_back(f6);
    wstring errMsg;
    if (!ShowFormDialog(a.hwnd, L"تعديل بيانات عامل", f, errMsg)) return;
    Employee e = cur;
    e.no = Trim(f[0].value);
    e.name = Trim(f[1].value);
    e.job = Trim(f[2].value);
    e.grade = Trim(f[3].value);
    e.status = f[4].value;
    e.annualDays = _wtoi(f[5].value.c_str());
    if (e.no.empty() || e.name.empty()) { ErrorBox(L"رقم العامل والاسم مطلوبان."); return; }
    wstring err;
    if (a.db.EmpNoTaken(e.no, e.id, err)) { ErrorBox(L"رقم العامل مستخدم بالفعل."); return; }
    if (!a.db.UpdateEmployee(e, CurrentYear(), err)) { ErrorBox(err); return; }
    a.db.AddAudit(L"تعديل عامل", e.no + L" — " + e.name, err);
    SetStatus(L"تم تحديث بيانات " + e.name);
    LoadEmployees();
    InvalidateRect(a.hwnd, nullptr, FALSE);
}

void ActEmployeeDelete() {
    App& a = A();
    if (a.empSel < 0 || a.empSel >= (int)a.employees.size()) { ErrorBox(L"اختر عاملًا أولًا."); return; }
    Employee e = a.employees[a.empSel];
    if (!AskBox(L"حذف العامل «" + e.name + L"»؟ سجلاته التاريخية تبقى محفوظة.")) return;
    wstring err;
    if (!a.db.DeleteEmployee(e.id, err)) { ErrorBox(err); return; }
    a.db.AddAudit(L"حذف عامل", e.no + L" — " + e.name, err);
    a.empSel = -1;
    SetStatus(L"تم حذف العامل " + e.name);
    LoadEmployees();
    InvalidateRect(a.hwnd, nullptr, FALSE);
}

void ActEmployeeStatement() {
    App& a = A();
    if (a.empSel < 0 || a.empSel >= (int)a.employees.size()) { ErrorBox(L"اختر عاملًا أولًا."); return; }
    a.repEmpId = a.employees[a.empSel].id;
    a.repKind = 4;
    a.repFrom = Fmt(L"%04d-01-01", a.year);
    a.repTo = TodayIso();
    Navigate(SC_REPORTS);
}

void ActAttendanceSave() {
    App& a = A();
    if (a.attRows.empty()) { ErrorBox(L"لا يوجد عاملون لتسجيل حضورهم."); return; }
    wstring err, msg;
    if (!biz::SaveAttendance(a.db, a.attDate, a.attRows, CurrentYear(), err, msg)) {
        ErrorBox(err.empty() ? msg : err);
        return;
    }
    SetStatus(msg);
    LoadAttendance();
    LoadHome();
    InvalidateRect(a.hwnd, nullptr, FALSE);
    InfoBox(msg);
}

void ActAttendanceAllPresent() {
    App& a = A();
    for (size_t i = 0; i < a.attRows.size(); i++) {
        a.attRows[i].status = kAttPresent;
        a.attRows[i].leaveType.clear();
        a.attRows[i].dirty = true;
    }
    SetStatus(L"تم تعيين الكل «حاضر» — اضغط حفظ لتثبيت التغييرات.");
    InvalidateRect(a.hwnd, nullptr, FALSE);
}

void ActAttendanceWeeklyRest() {
    App& a = A();
    wstring err, msg;
    if (!biz::ApplyWeeklyRest(a.db, a.attDate, a.attRows, err, msg)) {
        ErrorBox(err.empty() ? msg : err);
        return;
    }
    SetStatus(msg);
    LoadAttendance();
    InvalidateRect(a.hwnd, nullptr, FALSE);
    InfoBox(msg);
}

void ActLeaveAdd() {
    App& a = A();
    if (a.employees.empty()) { ErrorBox(L"أضف عاملين أولًا."); return; }
    vector<FormField> f;
    FormField f1; f1.id = 1; f1.label = L"العامل"; f1.type = 1;
    for (size_t i = 0; i < a.employees.size(); i++) {
        f1.items.push_back(a.employees[i].name);
        f1.keys.push_back(a.employees[i].id);
    }
    f1.value = f1.items.empty() ? wstring() : f1.items[0];
    f.push_back(f1);
    FormField f2; f2.id = 2; f2.label = L"نوع الإجازة"; f2.type = 1;
    f2.items = AllLeaveTypes(); f2.value = kLeaveAnnual; f.push_back(f2);
    FormField f3; f3.id = 3; f3.label = L"من تاريخ"; f3.type = 2; f3.value = TodayIso(); f.push_back(f3);
    FormField f4; f4.id = 4; f4.label = L"إلى تاريخ"; f4.type = 2; f4.value = TodayIso(); f.push_back(f4);
    FormField f5; f5.id = 5; f5.label = L"ملاحظات"; f5.type = 0; f.push_back(f5);
    wstring errMsg;
    if (!ShowFormDialog(a.hwnd, L"تسجيل إجازة", f, errMsg)) return;
    LeaveRec l;
    l.empId = f[0].keys.empty() ? wstring() : f[0].keys[0];
    for (size_t i = 0; i < f[0].items.size(); i++) if (f[0].items[i] == f[0].value) l.empId = f[0].keys[i];
    for (size_t i = 0; i < a.employees.size(); i++) if (a.employees[i].id == l.empId) l.empName = a.employees[i].name;
    l.type = f[1].value;
    l.from = Trim(f[2].value);
    l.to = Trim(f[3].value);
    l.note = f[4].value;
    wstring err, msg;
    if (!biz::RecordLeave(a.db, l, err, msg)) { ErrorBox(err.empty() ? msg : err); return; }
    SetStatus(msg);
    LoadLeaves();
    InvalidateRect(a.hwnd, nullptr, FALSE);
    InfoBox(msg);
}

void ActLeaveCancel() {
    App& a = A();
    if (a.leaveSel < 0 || a.leaveSel >= (int)a.leaves.size()) { ErrorBox(L"اختر إجازة من السجل."); return; }
    LeaveRec l = a.leaves[a.leaveSel];
    if (l.cancelled) { ErrorBox(L"هذه الإجازة ملغاة بالفعل."); return; }
    if (!AskBox(L"إلغاء إجازة «" + l.empName + L"» من " + l.from + L" إلى " + l.to + L"؟")) return;
    wstring err, msg;
    if (!biz::CancelLeave(a.db, l.id, err, msg)) { ErrorBox(err.empty() ? msg : err); return; }
    a.leaveSel = -1;
    SetStatus(msg);
    LoadLeaves();
    InvalidateRect(a.hwnd, nullptr, FALSE);
}

void ActPermAdd() {
    App& a = A();
    if (a.employees.empty()) { ErrorBox(L"أضف عاملين أولًا."); return; }
    vector<FormField> f;
    FormField f1; f1.id = 1; f1.label = L"العامل"; f1.type = 1;
    for (size_t i = 0; i < a.employees.size(); i++) {
        f1.items.push_back(a.employees[i].name);
        f1.keys.push_back(a.employees[i].id);
    }
    f1.value = f1.items.empty() ? wstring() : f1.items[0];
    f.push_back(f1);
    FormField f2; f2.id = 2; f2.label = L"التاريخ"; f2.type = 2; f2.value = TodayIso(); f.push_back(f2);
    FormField f3; f3.id = 3; f3.label = L"ملاحظات"; f3.type = 0; f.push_back(f3);
    wstring errMsg;
    if (!ShowFormDialog(a.hwnd, L"تسجيل إذن", f, errMsg)) return;
    PermRec p;
    for (size_t i = 0; i < f[0].items.size(); i++) if (f[0].items[i] == f[0].value) p.empId = f[0].keys[i];
    for (size_t i = 0; i < a.employees.size(); i++) if (a.employees[i].id == p.empId) p.empName = a.employees[i].name;
    p.date = Trim(f[1].value);
    p.note = f[2].value;
    wstring err, msg;
    if (!biz::RecordPermission(a.db, p, err, msg)) { ErrorBox(err.empty() ? msg : err); return; }
    SetStatus(msg);
    LoadPermissions();
    InvalidateRect(a.hwnd, nullptr, FALSE);
    InfoBox(msg);
}

void ActPermCancel() {
    App& a = A();
    if (a.permSel < 0 || a.permSel >= (int)a.perms.size()) { ErrorBox(L"اختر إذنًا من السجل."); return; }
    PermRec p = a.perms[a.permSel];
    if (p.cancelled) { ErrorBox(L"هذا الإذن ملغى بالفعل."); return; }
    if (!AskBox(L"إلغاء إذن «" + p.empName + L"» بتاريخ " + p.date + L"؟")) return;
    wstring err, msg;
    if (!biz::CancelPermission(a.db, p.id, err, msg)) { ErrorBox(err.empty() ? msg : err); return; }
    a.permSel = -1;
    SetStatus(msg);
    LoadPermissions();
    InvalidateRect(a.hwnd, nullptr, FALSE);
}

void ActReportShow() {
    App& a = A();
    a.repFrom = Trim(FieldValue(ID_REP_FROM));
    a.repTo = Trim(FieldValue(ID_REP_TO));
    if (!IsIsoDate(a.repFrom) || !IsIsoDate(a.repTo)) { ErrorBox(L"أدخل التواريخ بصيغة YYYY-MM-DD."); return; }
    if (a.repFrom > a.repTo) { ErrorBox(L"تاريخ البداية بعد تاريخ النهاية."); return; }
    if (a.repKind == 4 && a.repEmpId.empty()) { ErrorBox(L"اختر عاملًا لتقرير «بيان عامل»."); return; }
    LoadReports();
    LayoutScreen(SC_REPORTS);
    InvalidateRect(a.hwnd, nullptr, FALSE);
}

static wstring WriteTempReport() {
    App& a = A();
    wstring html = biz::BuildReportHtml(a.report);
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    wstring path = JoinPath(tmp, Fmt(L"Attendance_Report_%d.html", (int)GetTickCount()));
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return wstring();
    std::string bytes = WToUtf8(html);
    std::string withBom;
    withBom.push_back((char)0xEF); withBom.push_back((char)0xBB); withBom.push_back((char)0xBF);
    withBom += bytes;
    DWORD written = 0;
    WriteFile(h, withBom.data(), (DWORD)withBom.size(), &written, nullptr);
    CloseHandle(h);
    return path;
}

void ActReportPrint() {
    App& a = A();
    if (a.report.rows.empty()) { ErrorBox(L"اعرض التقرير أولًا."); return; }
    wstring path = WriteTempReport();
    if (path.empty()) { ErrorBox(L"تعذر إنشاء ملف التقرير."); return; }
    wstring err;
    if (!biz::OpenInBrowser(path, err)) { ErrorBox(err); return; }
    SetStatus(L"تم فتح التقرير في المتصفح — اطبع أو احفظ PDF من هناك.");
}

void ActReportCsv() {
    App& a = A();
    if (a.report.rows.empty()) { ErrorBox(L"اعرض التقرير أولًا."); return; }
    wstring path;
    wstring def = Fmt(L"Attendance_Report_%s.csv", TodayIso().c_str());
    if (!SaveFileDialog(a.hwnd, L"تصدير CSV", def, L"CSV Files\0*.csv\0All Files\0*.*\0", path)) return;
    wstring err;
    if (!biz::ExportCsv(path, a.report, err)) { ErrorBox(err); return; }
    a.db.AddAudit(L"تصدير تقرير CSV", a.report.title, err);
    SetStatus(L"تم التصدير: " + path);
    InfoBox(L"تم تصدير الملف:\n" + path);
}

void ActBackupExport() {
    App& a = A();
    wstring path;
    wstring def = Fmt(L"GIS_Backup_%s.json", TodayIso().c_str());
    if (!SaveFileDialog(a.hwnd, L"تصدير نسخة احتياطية", def, L"JSON Files\0*.json\0All Files\0*.*\0", path)) return;
    wstring err;
    if (!biz::ExportBackup(a.db, path, err)) { ErrorBox(err); return; }
    a.db.AddAudit(L"تصدير نسخة احتياطية", path, err);
    SetStatus(L"تم تصدير النسخة: " + path);
    LoadBackup();
    InvalidateRect(a.hwnd, nullptr, FALSE);
    InfoBox(L"تم إنشاء النسخة الاحتياطية:\n" + path);
}

void ActBackupRestore() {
    App& a = A();
    wstring path;
    if (!OpenFileDialog(a.hwnd, L"اختر نسخة احتياطية", L"JSON Files\0*.json\0All Files\0*.*\0", path)) return;
    if (!AskBox(L"الاستعادة تستبدل كل البيانات الحالية. متابعة؟")) return;
    wstring err, msg;
    if (!biz::RestoreBackup(a.db, path, err, msg)) { ErrorBox(err); return; }
    SetStatus(msg);
    LoadBackup();
    LoadEmployees();
    InvalidateRect(a.hwnd, nullptr, FALSE);
    InfoBox(msg);
}

void RunCommand(int id) {
    App& a = A();
    if (id >= ID_TAB0 && id < ID_TAB0 + SC_COUNT) { Navigate(id - ID_TAB0); return; }
    switch (id) {
    case ID_HOME_GOTO_ATT: Navigate(SC_ATTENDANCE); break;
    case ID_HOME_GOTO_EMP: Navigate(SC_EMPLOYEES); break;
    case ID_HOME_GOTO_REP: Navigate(SC_REPORTS); break;
    case ID_EMP_ADD: ActEmployeeAdd(); break;
    case ID_EMP_EDIT: ActEmployeeEdit(); break;
    case ID_EMP_DELETE: ActEmployeeDelete(); break;
    case ID_EMP_STATEMENT: ActEmployeeStatement(); break;
    case ID_EMP_STATUS: {
        vector<wstring> items;
        items.push_back(L"كل الحالات");
        vector<wstring> st = AllServiceStatuses();
        for (size_t i = 0; i < st.size(); i++) items.push_back(st[i]);
        ShowDropdown(Rect(a.buttons.empty() ? Rect(0, 0, 0, 0) : Rect(0, 0, 0, 0)), items,
                     a.empStatusFilter, [](int idx) {
                         A().empStatusFilter = idx;
                         A().empSel = -1;
                         InvalidateRect(A().hwnd, nullptr, FALSE);
                     });
        break;
    }
    case ID_ATT_PREV: a.attDate = AddDaysIso(a.attDate, -1); SetFieldValue(ID_ATT_DATE, a.attDate);
        LoadAttendance(); LayoutScreen(SC_ATTENDANCE); InvalidateRect(a.hwnd, nullptr, FALSE); break;
    case ID_ATT_NEXT: a.attDate = AddDaysIso(a.attDate, 1); SetFieldValue(ID_ATT_DATE, a.attDate);
        LoadAttendance(); LayoutScreen(SC_ATTENDANCE); InvalidateRect(a.hwnd, nullptr, FALSE); break;
    case ID_ATT_TODAY: a.attDate = TodayIso(); SetFieldValue(ID_ATT_DATE, a.attDate);
        LoadAttendance(); LayoutScreen(SC_ATTENDANCE); InvalidateRect(a.hwnd, nullptr, FALSE); break;
    case ID_ATT_SAVE: ActAttendanceSave(); break;
    case ID_ATT_ALL: ActAttendanceAllPresent(); break;
    case ID_ATT_REST: ActAttendanceWeeklyRest(); break;
    case ID_LEAVE_ADD: ActLeaveAdd(); break;
    case ID_LEAVE_CANCEL: ActLeaveCancel(); break;
    case ID_PERM_ADD: ActPermAdd(); break;
    case ID_PERM_CANCEL: ActPermCancel(); break;
    case ID_PERM_PREV: a.permMonth = AddMonthsYm(a.permMonth, -1); LoadPermissions();
        InvalidateRect(a.hwnd, nullptr, FALSE); break;
    case ID_PERM_NEXT: a.permMonth = AddMonthsYm(a.permMonth, 1); LoadPermissions();
        InvalidateRect(a.hwnd, nullptr, FALSE); break;
    case ID_REP_KIND: {
        vector<wstring> items;
        items.push_back(L"كشف الحضور الجماعي");
        items.push_back(L"تقرير الغياب");
        items.push_back(L"تقرير الإجازات");
        items.push_back(L"تقرير الأذونات");
        items.push_back(L"بيان عامل");
        ShowDropdown(Rect(0, 0, 0, 0), items, a.repKind, [](int idx) {
            A().repKind = idx;
            LoadReports();
            LayoutScreen(SC_REPORTS);
            InvalidateRect(A().hwnd, nullptr, FALSE);
        });
        break;
    }
    case ID_REP_EMP: {
        vector<wstring> items;
        items.push_back(L"كل العاملين");
        for (size_t i = 0; i < a.employees.size(); i++) items.push_back(a.employees[i].name);
        int cur = 0;
        for (size_t i = 0; i < a.employees.size(); i++) if (a.employees[i].id == a.repEmpId) cur = (int)i + 1;
        ShowDropdown(Rect(0, 0, 0, 0), items, cur, [](int idx) {
            App& ap = A();
            if (idx <= 0) ap.repEmpId.clear();
            else if (idx - 1 < (int)ap.employees.size()) ap.repEmpId = ap.employees[idx - 1].id;
            LoadReports();
            LayoutScreen(SC_REPORTS);
            InvalidateRect(ap.hwnd, nullptr, FALSE);
        });
        break;
    }
    case ID_REP_SHOW: ActReportShow(); break;
    case ID_REP_PRINT: ActReportPrint(); break;
    case ID_REP_CSV: ActReportCsv(); break;
    case ID_BK_EXPORT: ActBackupExport(); break;
    case ID_BK_RESTORE: ActBackupRestore(); break;
    default: break;
    }
}

}  // namespace ui
