#include "business.h"

namespace {

// ---------------- tiny JSON reader ----------------
struct JVal {
    int type = 0;   // 0 null, 1 bool, 2 number, 3 string, 4 array, 5 object
    bool b = false;
    double n = 0;
    wstring s;
    vector<JVal> a;
    vector<std::pair<wstring, JVal> > o;

    const JVal* get(const wchar_t* key) const {
        for (size_t i = 0; i < o.size(); i++) if (o[i].first == key) return &o[i].second;
        return nullptr;
    }
    wstring str() const { return type == 3 ? s : wstring(); }
    double num() const { return type == 2 ? n : (type == 3 ? _wtof(s.c_str()) : 0.0); }
    bool boolean() const { return type == 1 ? b : (type == 2 ? n != 0 : false); }
    bool isArray() const { return type == 4; }
    bool isObject() const { return type == 5; }
};

class JParser {
public:
    JParser(const std::string& src) : src_(src), pos_(0) {}
    bool Parse(JVal& out) {
        SkipWs();
        if (!ParseValue(out)) return false;
        SkipWs();
        return true;
    }
    wstring error() const { return error_; }
private:
    const std::string& src_;
    size_t pos_;
    wstring error_;

    void SkipWs() {
        while (pos_ < src_.size()) {
            char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') pos_++;
            else break;
        }
    }
    bool Fail(const wchar_t* m) { error_ = m; return false; }
    bool ParseValue(JVal& v) {
        SkipWs();
        if (pos_ >= src_.size()) return Fail(L"ملف JSON غير مكتمل");
        char c = src_[pos_];
        if (c == '{') return ParseObject(v);
        if (c == '[') return ParseArray(v);
        if (c == '"') { v.type = 3; return ParseString(v.s); }
        if (c == 't' || c == 'f') {
            v.type = 1;
            if (src_.compare(pos_, 4, "true") == 0) { v.b = true; pos_ += 4; return true; }
            if (src_.compare(pos_, 5, "false") == 0) { v.b = false; pos_ += 5; return true; }
            return Fail(L"قيمة منطقية غير صحيحة");
        }
        if (c == 'n') {
            v.type = 0;
            if (src_.compare(pos_, 4, "null") == 0) { pos_ += 4; return true; }
            return Fail(L"قيمة null غير صحيحة");
        }
        size_t start = pos_;
        while (pos_ < src_.size()) {
            char d = src_[pos_];
            if ((d >= '0' && d <= '9') || d == '-' || d == '+' || d == '.' || d == 'e' || d == 'E') pos_++;
            else break;
        }
        if (start == pos_) return Fail(L"رقم غير صحيح");
        v.type = 2;
        v.n = atof(src_.substr(start, pos_ - start).c_str());
        return true;
    }
    bool ParseString(wstring& out) {
        out.clear();
        if (pos_ >= src_.size() || src_[pos_] != '"') return Fail(L"نص غير صحيح");
        pos_++;
        std::string raw;
        while (pos_ < src_.size()) {
            char c = src_[pos_++];
            if (c == '"') { out = Utf8ToW(raw); return true; }
            if (c == '\\') {
                if (pos_ >= src_.size()) break;
                char e = src_[pos_++];
                if (e == 'n') raw += '\n';
                else if (e == 't') raw += '\t';
                else if (e == 'r') raw += '\r';
                else if (e == '"') raw += '"';
                else if (e == '\\') raw += '\\';
                else if (e == '/') raw += '/';
                else if (e == 'u') {
                    if (pos_ + 4 > src_.size()) break;
                    unsigned int cp = (unsigned int)strtoul(src_.substr(pos_, 4).c_str(), nullptr, 16);
                    pos_ += 4;
                    wchar_t wbuf[2];
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        wbuf[0] = (wchar_t)cp;
                        raw += WToUtf8(wstring(wbuf, 1));
                    } else {
                        wbuf[0] = (wchar_t)cp;
                        raw += WToUtf8(wstring(wbuf, 1));
                    }
                } else raw += e;
            } else {
                raw += c;
            }
        }
        return Fail(L"نص JSON غير مكتمل");
    }
    bool ParseArray(JVal& v) {
        v.type = 4;
        pos_++;  // [
        SkipWs();
        if (pos_ < src_.size() && src_[pos_] == ']') { pos_++; return true; }
        while (pos_ < src_.size()) {
            JVal item;
            if (!ParseValue(item)) return false;
            v.a.push_back(item);
            SkipWs();
            if (pos_ < src_.size() && src_[pos_] == ',') { pos_++; continue; }
            if (pos_ < src_.size() && src_[pos_] == ']') { pos_++; return true; }
            return Fail(L"مصفوفة JSON غير صحيحة");
        }
        return Fail(L"مصفوفة JSON غير مكتملة");
    }
    bool ParseObject(JVal& v) {
        v.type = 5;
        pos_++;  // {
        SkipWs();
        if (pos_ < src_.size() && src_[pos_] == '}') { pos_++; return true; }
        while (pos_ < src_.size()) {
            SkipWs();
            wstring key;
            if (!ParseString(key)) return false;
            SkipWs();
            if (pos_ >= src_.size() || src_[pos_] != ':') return Fail(L"كائن JSON غير صحيح");
            pos_++;
            JVal val;
            if (!ParseValue(val)) return false;
            v.o.push_back(std::make_pair(key, val));
            SkipWs();
            if (pos_ < src_.size() && src_[pos_] == ',') { pos_++; continue; }
            if (pos_ < src_.size() && src_[pos_] == '}') { pos_++; return true; }
            return Fail(L"كائن JSON غير صحيح");
        }
        return Fail(L"كائن JSON غير مكتمل");
    }
};

std::string JEsc(const wstring& s) {
    std::string u = WToUtf8(s);
    std::string o;
    for (size_t i = 0; i < u.size(); i++) {
        char c = u[i];
        if (c == '"') o += "\\\"";
        else if (c == '\\') o += "\\\\";
        else if (c == '\n') o += "\\n";
        else if (c == '\r') o += "\\r";
        else if (c == '\t') o += "\\t";
        else o += c;
    }
    return o;
}

std::string JStr(const wstring& s) { return "\"" + JEsc(s) + "\""; }

bool WriteTextFile(const wstring& path, const std::string& bytes, wstring& err) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) { err = L"تعذر إنشاء ملف النسخة الاحتياطية."; return false; }
    DWORD written = 0;
    BOOL ok = WriteFile(h, bytes.data(), (DWORD)bytes.size(), &written, nullptr);
    CloseHandle(h);
    if (!ok) { err = L"تعذر الكتابة في ملف النسخة الاحتياطية."; return false; }
    return true;
}

bool ReadTextFile(const wstring& path, std::string& out, wstring& err) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) { err = L"تعذر فتح ملف النسخة الاحتياطية."; return false; }
    out.clear();
    char buf[8192];
    DWORD got = 0;
    while (ReadFile(h, buf, sizeof(buf), &got, nullptr) && got > 0) out.append(buf, got);
    CloseHandle(h);
    return true;
}

}  // namespace

bool biz::ExportBackup(Db& db, const wstring& path, wstring& err) {
    std::string s;
    s += "{\r\n";
    s += "  \"employees\": [";
    vector<vector<wstring> > emps;
    if (!db.QueryRows("SELECT Id, EmpNo, Name, COALESCE(Job,''), COALESCE(Grade,''), Status"
                      " FROM Employees WHERE IsDeleted=0 ORDER BY EmpNo", emps, err)) return false;
    for (size_t i = 0; i < emps.size(); i++) {
        vector<vector<wstring> > bal;
        std::string bsql = "SELECT Year, Days FROM EmployeeAnnualBalances WHERE EmpId=" +
                           WToUtf8(SqlQuote(emps[i][0])) + " ORDER BY Year";
        if (!db.QueryRows(bsql, bal, err)) return false;
        if (i) s += ",";
        s += "\r\n    {\"id\":" + JStr(emps[i][0]) + ",\"no\":" + JStr(emps[i][1]) +
             ",\"name\":" + JStr(emps[i][2]) + ",\"job\":" + JStr(emps[i][3]) +
             ",\"grade\":" + JStr(emps[i][4]) + ",\"status\":" + JStr(emps[i][5]) + ",\"annual\":{";
        for (size_t k = 0; k < bal.size(); k++) {
            if (k) s += ",";
            s += "\"" + WToUtf8(bal[k][0]) + "\":" + WToUtf8(FormatNum(_wtof(bal[k][1].c_str()), 2));
        }
        s += "}}";
    }
    s += "\r\n  ],\r\n";

    s += "  \"attendance\": [";
    vector<vector<wstring> > att;
    if (!db.QueryRows("SELECT Id, EmpId, AttDate, Status, COALESCE(LeaveType,''), COALESCE(Note,''),"
                      " IsAutoWeeklyRest FROM Attendance ORDER BY AttDate", att, err)) return false;
    for (size_t i = 0; i < att.size(); i++) {
        if (i) s += ",";
        s += "\r\n    {\"id\":" + JStr(att[i][0]) + ",\"empId\":" + JStr(att[i][1]) +
             ",\"date\":" + JStr(att[i][2]) + ",\"status\":" + JStr(att[i][3]) +
             ",\"leaveType\":" + JStr(att[i][4]) + ",\"note\":" + JStr(att[i][5]) +
             ",\"autoWeeklyRest\":" + (att[i][6] == L"1" ? "true" : "false") + "}";
    }
    s += "\r\n  ],\r\n";

    s += "  \"leaves\": [";
    vector<vector<wstring> > lv;
    if (!db.QueryRows("SELECT Id, EmpId, LeaveType, FromDate, ToDate, Days, LeaveYear, COALESCE(Note,''),"
                      " IsCancelled, COALESCE(SourceAttendanceId,'') FROM Leaves ORDER BY FromDate",
                      lv, err)) return false;
    for (size_t i = 0; i < lv.size(); i++) {
        if (i) s += ",";
        s += "\r\n    {\"id\":" + JStr(lv[i][0]) + ",\"empId\":" + JStr(lv[i][1]) +
             ",\"type\":" + JStr(lv[i][2]) + ",\"from\":" + JStr(lv[i][3]) +
             ",\"to\":" + JStr(lv[i][4]) + ",\"days\":" + WToUtf8(FormatNum(_wtof(lv[i][5].c_str()), 2)) +
             ",\"year\":" + JStr(lv[i][6]) + ",\"note\":" + JStr(lv[i][7]) +
             ",\"cancelled\":" + (lv[i][8] == L"1" ? "true" : "false") +
             ",\"sourceAttendanceId\":" + (lv[i][9].empty() ? std::string("null") : JStr(lv[i][9])) + "}";
    }
    s += "\r\n  ],\r\n";

    s += "  \"permissions\": [";
    vector<vector<wstring> > pm;
    if (!db.QueryRows("SELECT Id, EmpId, PermDate, COALESCE(Note,''), IsCancelled,"
                      " COALESCE(SourceAttendanceId,'') FROM Permissions ORDER BY PermDate",
                      pm, err)) return false;
    for (size_t i = 0; i < pm.size(); i++) {
        if (i) s += ",";
        s += "\r\n    {\"id\":" + JStr(pm[i][0]) + ",\"empId\":" + JStr(pm[i][1]) +
             ",\"date\":" + JStr(pm[i][2]) + ",\"note\":" + JStr(pm[i][3]) +
             ",\"cancelled\":" + (pm[i][4] == L"1" ? "true" : "false") +
             ",\"sourceAttendanceId\":" + (pm[i][5].empty() ? std::string("null") : JStr(pm[i][5])) + "}";
    }
    s += "\r\n  ],\r\n";

    s += "  \"annual\": {},\r\n";

    s += "  \"audit\": [";
    vector<vector<wstring> > au;
    if (!db.QueryRows("SELECT CreatedAt, Action, COALESCE(Detail,'') FROM AuditLog ORDER BY Id", au, err)) return false;
    for (size_t i = 0; i < au.size(); i++) {
        if (i) s += ",";
        s += "\r\n    {\"date\":" + JStr(au[i][0]) + ",\"action\":" + JStr(au[i][1]) +
             ",\"detail\":" + JStr(au[i][2]) + "}";
    }
    s += "\r\n  ],\r\n";
    s += "  \"backupCreated\": " + JStr(NowStamp()) + "\r\n}\r\n";

    if (!WriteTextFile(path, s, err)) return false;
    return true;
}

bool biz::RestoreBackup(Db& db, const wstring& path, wstring& err, wstring& msg) {
    std::string text;
    if (!ReadTextFile(path, text, err)) return false;
    // strip UTF-8 BOM if present
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB &&
        (unsigned char)text[2] == 0xBF) text = text.substr(3);

    JParser p(text);
    JVal root;
    if (!p.Parse(root) || !root.isObject()) {
        err = L"ملف النسخة الاحتياطية غير صالح (JSON غير مقروء).";
        return false;
    }
    const JVal* emps = root.get(L"employees");
    const JVal* att = root.get(L"attendance");
    const JVal* leaves = root.get(L"leaves");
    const JVal* perms = root.get(L"permissions");
    if (!emps || !att || !leaves || !perms || !emps->isArray() || !att->isArray() ||
        !leaves->isArray() || !perms->isArray()) {
        err = L"الملف لا يحتوي على المصفوفات الأربع المطلوبة (employees, attendance, leaves, permissions).";
        return false;
    }

    // Safety copy of the current database before the restore replaces it.
    {
        wstring dbPath = db.Path();
        if (!dbPath.empty()) {
            size_t pos = dbPath.find_last_of(L"\\/");
            wstring folder = pos == wstring::npos ? wstring() : dbPath.substr(0, pos);
            wstring bdir = JoinPath(folder, L"backups");
            if (EnsureFolder(bdir)) {
                SYSTEMTIME st;
                GetLocalTime(&st);
                wstring target = JoinPath(bdir, Fmt(L"pre-restore-%04d%02d%02d-%02d%02d%02d.db",
                                                    st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond));
                CopyFileW(dbPath.c_str(), target.c_str(), TRUE);
            }
        }
    }

    if (!db.Begin(err)) return false;
    const char* wipe[] = { "DELETE FROM Attendance;", "DELETE FROM Leaves;", "DELETE FROM Permissions;",
                           "DELETE FROM EmployeeAnnualBalances;", "DELETE FROM Employees;",
                           "DELETE FROM AuditLog;" };
    for (int i = 0; i < 6; i++) {
        if (!db.Exec(wipe[i], err)) { db.Rollback(); return false; }
    }

    for (size_t i = 0; i < emps->a.size(); i++) {
        const JVal& e = emps->a[i];
        const JVal* id = e.get(L"id");
        const JVal* no = e.get(L"no");
        const JVal* name = e.get(L"name");
        if (!id || !no || !name) continue;
        Employee emp;
        emp.id = id->str();
        emp.no = no->str();
        emp.name = name->str();
        const JVal* job = e.get(L"job"); if (job) emp.job = job->str();
        const JVal* grade = e.get(L"grade"); if (grade) emp.grade = grade->str();
        const JVal* st = e.get(L"status"); emp.status = st ? st->str() : wstring(kSvcActive);
        if (emp.id.empty() || emp.no.empty()) continue;
        if (!db.InsertEmployee(emp, 2000, err)) { db.Rollback(); return false; }
        const JVal* ann = e.get(L"annual");
        if (ann && ann->isObject()) {
            for (size_t k = 0; k < ann->o.size(); k++) {
                int year = _wtoi(ann->o[k].first.c_str());
                double days = ann->o[k].second.num();
                if (year <= 0) continue;
                Employee tmp = emp;
                tmp.annualDays = (int)days;
                if (!db.UpdateEmployee(tmp, year, err)) { db.Rollback(); return false; }
            }
        }
    }

    for (size_t i = 0; i < att->a.size(); i++) {
        const JVal& a = att->a[i];
        const JVal* id = a.get(L"id");
        const JVal* empId = a.get(L"empId");
        const JVal* date = a.get(L"date");
        const JVal* status = a.get(L"status");
        if (!id || !empId || !date || !status) continue;
        const JVal* lt = a.get(L"leaveType");
        const JVal* note = a.get(L"note");
        const JVal* rest = a.get(L"autoWeeklyRest");
        if (!db.InsertAttendance(id->str(), empId->str(), date->str(), status->str(),
                                 lt ? lt->str() : wstring(), note ? note->str() : wstring(),
                                 rest ? rest->boolean() : false, err)) {
            db.Rollback();
            return false;
        }
    }

    for (size_t i = 0; i < leaves->a.size(); i++) {
        const JVal& l = leaves->a[i];
        const JVal* id = l.get(L"id");
        const JVal* empId = l.get(L"empId");
        const JVal* type = l.get(L"type");
        const JVal* from = l.get(L"from");
        const JVal* to = l.get(L"to");
        if (!id || !empId || !type || !from || !to) continue;
        LeaveRec rec;
        rec.id = id->str();
        rec.empId = empId->str();
        rec.type = type->str();
        rec.from = from->str();
        rec.to = to->str();
        const JVal* days = l.get(L"days"); rec.days = days ? days->num() : 0;
        const JVal* year = l.get(L"year");
        rec.year = year ? _wtoi(year->str().c_str()) : _wtoi(YearOfIso(rec.from).c_str());
        const JVal* note = l.get(L"note"); if (note) rec.note = note->str();
        const JVal* can = l.get(L"cancelled"); rec.cancelled = can ? can->boolean() : false;
        const JVal* src = l.get(L"sourceAttendanceId"); if (src && src->type == 3) rec.srcAttId = src->str();
        if (!db.InsertLeave(rec, err)) { db.Rollback(); return false; }
    }

    for (size_t i = 0; i < perms->a.size(); i++) {
        const JVal& pv = perms->a[i];
        const JVal* id = pv.get(L"id");
        const JVal* empId = pv.get(L"empId");
        const JVal* date = pv.get(L"date");
        if (!id || !empId || !date) continue;
        PermRec rec;
        rec.id = id->str();
        rec.empId = empId->str();
        rec.date = date->str();
        const JVal* note = pv.get(L"note"); if (note) rec.note = note->str();
        const JVal* can = pv.get(L"cancelled"); rec.cancelled = can ? can->boolean() : false;
        const JVal* src = pv.get(L"sourceAttendanceId"); if (src && src->type == 3) rec.srcAttId = src->str();
        if (!db.InsertPermission(rec, err)) { db.Rollback(); return false; }
    }

    if (!db.AddAudit(L"استعادة نسخة احتياطية", path, err)) { db.Rollback(); return false; }
    if (!db.Commit(err)) { db.Rollback(); return false; }
    msg = Fmt(L"تمت الاستعادة: %d عامل، %d سجل حضور، %d إجازة، %d إذن",
              (int)emps->a.size(), (int)att->a.size(), (int)leaves->a.size(), (int)perms->a.size());
    return true;
}
