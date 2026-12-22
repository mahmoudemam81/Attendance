#include "business.h"
#include <cstdlib>

namespace {

wstring HtmlEscape(const wstring& s) {
    wstring o;
    for (size_t i = 0; i < s.size(); i++) {
        wchar_t c = s[i];
        if (c == L'&') o += L"&amp;";
        else if (c == L'<') o += L"&lt;";
        else if (c == L'>') o += L"&gt;";
        else if (c == L'"') o += L"&quot;";
        else o += c;
    }
    return o;
}

bool WriteUtf8File(const wstring& path, const std::string& bytes, wstring& err) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        err = Fmt(L"تعذر إنشاء الملف: %s", path.c_str());
        return false;
    }
    DWORD written = 0;
    BOOL ok = WriteFile(h, bytes.data(), (DWORD)bytes.size(), &written, nullptr);
    CloseHandle(h);
    if (!ok || written != bytes.size()) {
        err = Fmt(L"تعذر الكتابة في الملف: %s", path.c_str());
        return false;
    }
    return true;
}

std::string WithBom(const std::string& s) {
    std::string out;
    out.push_back((char)0xEF); out.push_back((char)0xBB); out.push_back((char)0xBF);
    out += s;
    return out;
}

}  // namespace

bool biz::BuildReport(Db& db, int kind, const wstring& from, const wstring& to,
                      const wstring& empId, ReportData& out, wstring& err) {
    out = ReportData();
    vector<vector<wstring> > rows;
    std::string sql;
    std::string empFilter;
    if (!empId.empty()) empFilter = " AND a.EmpId=" + WToUtf8(SqlQuote(empId));

    switch (kind) {
    case 0: {  // كشف الحضور الجماعي
        out.title = L"كشف الحضور الجماعي";
        out.headers.push_back(L"التاريخ");
        out.headers.push_back(L"العامل");
        out.headers.push_back(L"الحالة");
        out.headers.push_back(L"نوع الإجازة");
        out.headers.push_back(L"ملاحظات");
        sql = "SELECT a.AttDate, COALESCE(e.Name,'—'), a.Status, COALESCE(a.LeaveType,''),"
              " COALESCE(a.Note,'') FROM Attendance a LEFT JOIN Employees e ON e.Id=a.EmpId"
              " WHERE a.AttDate>=" + WToUtf8(SqlQuote(from)) + " AND a.AttDate<=" + WToUtf8(SqlQuote(to)) +
              " AND a.Status<>" + WToUtf8(SqlQuote(kAttWeeklyRest)) + empFilter +
              " ORDER BY a.AttDate, e.EmpNo";
        break;
    }
    case 1: {  // تقرير الغياب
        out.title = L"تقرير الغياب";
        out.headers.push_back(L"التاريخ");
        out.headers.push_back(L"العامل");
        out.headers.push_back(L"الوظيفة");
        out.headers.push_back(L"ملاحظات");
        sql = "SELECT a.AttDate, COALESCE(e.Name,'—'), COALESCE(e.Job,''), COALESCE(a.Note,'')"
              " FROM Attendance a LEFT JOIN Employees e ON e.Id=a.EmpId"
              " WHERE a.AttDate>=" + WToUtf8(SqlQuote(from)) + " AND a.AttDate<=" + WToUtf8(SqlQuote(to)) +
              " AND a.Status=" + WToUtf8(SqlQuote(kAttAbsent)) + empFilter +
              " ORDER BY a.AttDate, e.EmpNo";
        break;
    }
    case 2: {  // تقرير الإجازات
        out.title = L"تقرير الإجازات";
        out.headers.push_back(L"العامل");
        out.headers.push_back(L"النوع");
        out.headers.push_back(L"من");
        out.headers.push_back(L"إلى");
        out.headers.push_back(L"الأيام");
        out.headers.push_back(L"ملاحظات");
        std::string ef;
        if (!empId.empty()) ef = " AND l.EmpId=" + WToUtf8(SqlQuote(empId));
        sql = "SELECT COALESCE(e.Name,'—'), l.LeaveType, l.FromDate, l.ToDate, l.Days, COALESCE(l.Note,'')"
              " FROM Leaves l LEFT JOIN Employees e ON e.Id=l.EmpId"
              " WHERE l.IsCancelled=0 AND l.FromDate>=" + WToUtf8(SqlQuote(from)) +
              " AND l.FromDate<=" + WToUtf8(SqlQuote(to)) +
              " AND l.LeaveType<>" + WToUtf8(SqlQuote(kLeaveSick)) + ef +
              " ORDER BY l.FromDate";
        break;
    }
    case 3: {  // تقرير الأذونات
        out.title = L"تقرير الأذونات";
        out.headers.push_back(L"العامل");
        out.headers.push_back(L"التاريخ");
        out.headers.push_back(L"ملاحظات");
        std::string ef;
        if (!empId.empty()) ef = " AND p.EmpId=" + WToUtf8(SqlQuote(empId));
        sql = "SELECT COALESCE(e.Name,'—'), p.PermDate, COALESCE(p.Note,'')"
              " FROM Permissions p LEFT JOIN Employees e ON e.Id=p.EmpId"
              " WHERE p.IsCancelled=0 AND p.PermDate>=" + WToUtf8(SqlQuote(from)) +
              " AND p.PermDate<=" + WToUtf8(SqlQuote(to)) + ef +
              " ORDER BY p.PermDate";
        break;
    }
    default: {  // بيان عامل
        out.title = L"بيان عامل";
        out.headers.push_back(L"البيان");
        out.headers.push_back(L"القيمة");
        Employee emp;
        bool found = false;
        int year = _wtoi(YearOfIso(to).c_str());
        if (!db.GetEmployee(empId, year, emp, found, err)) return false;
        if (!found) { err = L"العامل غير موجود."; return false; }
        double annualUsed = 0, casualUsed = 0, sickUsed = 0;
        if (!db.UsedLeaveDays(empId, year, kLeaveAnnual, L"", annualUsed, err)) return false;
        if (!db.UsedLeaveDays(empId, year, kLeaveCasual, L"", casualUsed, err)) return false;
        if (!db.UsedLeaveDays(empId, year, kLeaveSick, L"", sickUsed, err)) return false;
        vector<vector<wstring> > cnt;
        std::string base = " FROM Attendance WHERE EmpId=" + WToUtf8(SqlQuote(empId)) +
                           " AND AttDate>=" + WToUtf8(SqlQuote(from)) + " AND AttDate<=" + WToUtf8(SqlQuote(to));
        if (!db.QueryRows("SELECT Status, COUNT(*)" + base + " GROUP BY Status", cnt, err)) return false;
        int present = 0, absent = 0, leave = 0, mission = 0, perm = 0;
        for (size_t i = 0; i < cnt.size(); i++) {
            if (cnt[i].size() < 2) continue;
            int n = _wtoi(cnt[i][1].c_str());
            if (cnt[i][0] == kAttPresent) present = n;
            else if (cnt[i][0] == kAttAbsent) absent = n;
            else if (cnt[i][0] == kAttLeave) leave = n;
            else if (cnt[i][0] == kAttMission) mission = n;
            else if (cnt[i][0] == kAttPermission) perm = n;
        }
        vector<vector<wstring> > pc;
        std::string psql = "SELECT COUNT(*) FROM Permissions WHERE IsCancelled=0 AND EmpId=" +
                           WToUtf8(SqlQuote(empId)) + " AND PermDate>=" + WToUtf8(SqlQuote(from)) +
                           " AND PermDate<=" + WToUtf8(SqlQuote(to));
        if (!db.QueryRows(psql, pc, err)) return false;
        int permCount = (!pc.empty() && pc[0].size() > 0) ? _wtoi(pc[0][0].c_str()) : 0;

        ReportRow r;
        r.cells.push_back(L"رقم العامل"); r.cells.push_back(emp.no); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"الاسم"); r.cells.push_back(emp.name); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"الوظيفة"); r.cells.push_back(emp.job); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"الدرجة"); r.cells.push_back(emp.grade); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"حالة الخدمة"); r.cells.push_back(emp.status); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(Fmt(L"إجازة اعتيادية %d", year));
        r.cells.push_back(Fmt(L"مستحق %d / مستخدم %s / متبقي %s", emp.annualDays,
                              FormatNum(annualUsed, 2).c_str(),
                              FormatNum(emp.annualDays - annualUsed, 2).c_str()));
        out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"إجازة عارضة");
        r.cells.push_back(Fmt(L"مستحق %d / مستخدم %s / متبقي %s", kCasualDaysPerYear,
                              FormatNum(casualUsed, 2).c_str(),
                              FormatNum(kCasualDaysPerYear - casualUsed, 2).c_str()));
        out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"إجازة مرضية (مستخدمة)");
        r.cells.push_back(FormatNum(sickUsed, 2));
        out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"أيام الحضور في الفترة"); r.cells.push_back(FormatInt(present)); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"أيام الغياب في الفترة"); r.cells.push_back(FormatInt(absent)); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"أيام الإجازة في الفترة"); r.cells.push_back(FormatInt(leave)); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"أيام المأموريات في الفترة"); r.cells.push_back(FormatInt(mission)); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"أيام الأذونات في الفترة"); r.cells.push_back(FormatInt(perm)); out.rows.push_back(r); r.cells.clear();
        r.cells.push_back(L"عدد الأذونات المسجلة"); r.cells.push_back(FormatInt(permCount)); out.rows.push_back(r); r.cells.clear();
        out.subtitle = emp.name;
        out.footer = Fmt(L"الفترة من %s إلى %s", DateWithDay(from).c_str(), DateWithDay(to).c_str());
        return true;
    }
    }

    if (!db.QueryRows(sql, rows, err)) return false;
    for (size_t i = 0; i < rows.size(); i++) {
        ReportRow r;
        for (size_t c = 0; c < rows[i].size(); c++) {
            wstring v = rows[i][c];
            if (c == 4 && kind == 2) v = FormatNum(_wtof(v.c_str()), 2);
            else if ((kind == 0 && c == 0) || (kind == 1 && c == 0) || (kind == 3 && c == 1) ||
                     (kind == 2 && (c == 2 || c == 3))) v = DateWithDay(v);
            r.cells.push_back(v);
        }
        out.rows.push_back(r);
    }
    out.subtitle = Fmt(L"من %s إلى %s", DateWithDay(from).c_str(), DateWithDay(to).c_str());
    if (kind == 2) {
        double sick = 0;
        if (!db.SickTotal(from, to, sick, err)) return false;
        out.footer = Fmt(L"إجمالي الإجازات المرضية في الفترة: %s يوم", FormatNum(sick, 2).c_str());
    } else {
        out.footer = Fmt(L"عدد السجلات: %d", (int)out.rows.size());
    }
    return true;
}

bool biz::ExportCsv(const wstring& path, const ReportData& data, wstring& err) {
    std::string s;
    s += WToUtf8(data.title) + "\r\n";
    for (size_t i = 0; i < data.headers.size(); i++) {
        if (i) s += ",";
        s += "\"" + WToUtf8(data.headers[i]) + "\"";
    }
    s += "\r\n";
    for (size_t r = 0; r < data.rows.size(); r++) {
        for (size_t c = 0; c < data.rows[r].cells.size(); c++) {
            if (c) s += ",";
            wstring v = data.rows[r].cells[c];
            std::string u = WToUtf8(v);
            std::string quoted;
            for (size_t k = 0; k < u.size(); k++) {
                if (u[k] == '"') quoted += "\"\"";
                else quoted += u[k];
            }
            s += "\"" + quoted + "\"";
        }
        s += "\r\n";
    }
    if (!data.footer.empty()) s += "\"" + WToUtf8(data.footer) + "\"\r\n";
    return WriteUtf8File(path, WithBom(s), err);
}

wstring biz::BuildReportHtml(const ReportData& data) {
    wstring h;
    h += L"<!DOCTYPE html><html dir=\"rtl\" lang=\"ar\"><head><meta charset=\"utf-8\">";
    h += L"<title>" + HtmlEscape(data.title) + L"</title><style>";
    h += L"body{font-family:Tahoma,Arial,sans-serif;background:#F3F6F8;color:#1F2A33;margin:0;padding:24px;}";
    h += L".sheet{background:#fff;border-radius:12px;padding:24px;max-width:1000px;margin:0 auto;";
    h += L"box-shadow:0 1px 4px rgba(0,0,0,.08);}";
    h += L"h1{font-size:20px;margin:0 0 4px;} .sub{color:#5B6B7A;font-size:13px;margin-bottom:16px;}";
    h += L"table{width:100%;border-collapse:collapse;font-size:13px;}";
    h += L"th{background:#F3F6F8;color:#3C4A57;text-align:right;padding:9px 10px;border-bottom:2px solid #DCE4EA;}";
    h += L"td{padding:8px 10px;border-bottom:1px solid #EEF2F5;}";
    h += L".foot{margin-top:14px;color:#5B6B7A;font-size:12px;}";
    h += L".bar{margin:0 auto 14px;max-width:1000px;text-align:left;}";
    h += L"button{background:#1B6FA8;color:#fff;border:0;border-radius:8px;padding:10px 18px;font:inherit;cursor:pointer;}";
    h += L"@media print{body{background:#fff;padding:0}.bar{display:none}.sheet{box-shadow:none;border-radius:0}}";
    h += L"</style></head><body>";
    h += L"<div class=\"bar\"><button onclick=\"window.print()\">طباعة / حفظ PDF</button></div>";
    h += L"<div class=\"sheet\"><h1>" + HtmlEscape(data.title) + L"</h1>";
    h += L"<div class=\"sub\">" + HtmlEscape(data.subtitle) + L"</div>";
    h += L"<table><thead><tr>";
    for (size_t i = 0; i < data.headers.size(); i++) h += L"<th>" + HtmlEscape(data.headers[i]) + L"</th>";
    h += L"</tr></thead><tbody>";
    for (size_t r = 0; r < data.rows.size(); r++) {
        h += L"<tr>";
        for (size_t c = 0; c < data.rows[r].cells.size(); c++) {
            h += L"<td>" + HtmlEscape(data.rows[r].cells[c]) + L"</td>";
        }
        h += L"</tr>";
    }
    if (data.rows.empty()) {
        h += L"<tr><td colspan=\"9\" style=\"text-align:center;color:#8895A2\">لا توجد بيانات في الفترة المحددة</td></tr>";
    }
    h += L"</tbody></table>";
    if (!data.footer.empty()) h += L"<div class=\"foot\">" + HtmlEscape(data.footer) + L"</div>";
    h += L"</div></body></html>";
    return h;
}

bool biz::OpenInBrowser(const wstring& htmlPath, wstring& err) {
    HINSTANCE r = ShellExecuteW(nullptr, L"open", htmlPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if ((INT_PTR)r <= 32) {
        err = L"تعذر فتح المتصفح لعرض التقرير.";
        return false;
    }
    return true;
}
