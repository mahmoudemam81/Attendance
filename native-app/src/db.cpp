#include "db.h"
#include "sqlite3.h"

namespace {

class Stmt {
public:
    Stmt(sqlite3* db, const char* sql) : db_(db), st_(nullptr) {
        if (sqlite3_prepare_v2(db, sql, -1, &st_, nullptr) != SQLITE_OK) st_ = nullptr;
    }
    ~Stmt() { if (st_) sqlite3_finalize(st_); }
    bool ok() const { return st_ != nullptr; }
    void Text(int i, const wstring& v) {
        std::string u = WToUtf8(v);
        sqlite3_bind_text(st_, i, u.c_str(), (int)u.size(), SQLITE_TRANSIENT);
    }
    void NullableText(int i, const wstring& v) {
        if (v.empty()) sqlite3_bind_null(st_, i);
        else Text(i, v);
    }
    void Int(int i, int v) { sqlite3_bind_int(st_, i, v); }
    void Dbl(int i, double v) { sqlite3_bind_double(st_, i, v); }
    bool Row() { return sqlite3_step(st_) == SQLITE_ROW; }
    bool Done() { return sqlite3_step(st_) == SQLITE_DONE; }
    wstring T(int c) {
        const unsigned char* p = sqlite3_column_text(st_, c);
        if (!p) return wstring();
        return Utf8ToW(std::string((const char*)p, (size_t)sqlite3_column_bytes(st_, c)));
    }
    int I(int c) { return sqlite3_column_int(st_, c); }
    double D(int c) { return sqlite3_column_double(st_, c); }
    bool IsNull(int c) { return sqlite3_column_type(st_, c) == SQLITE_NULL; }
    int Cols() { return sqlite3_column_count(st_); }
private:
    sqlite3* db_;
    sqlite3_stmt* st_;
};

wstring SqlErr(sqlite3* db, const char* prefix) {
    wstring e = Utf8ToW(prefix ? prefix : "");
    if (db) { e += L": "; e += Utf8ToW(sqlite3_errmsg(db)); }
    return e;
}

// Arabic literals are written as UTF-8 byte escapes so the schema is identical
// no matter which code page the compiler was started with.
const char* kSchema =
    "PRAGMA foreign_keys=ON;"
    "CREATE TABLE IF NOT EXISTS Settings (Key TEXT PRIMARY KEY, Value TEXT NOT NULL);"
    "CREATE TABLE IF NOT EXISTS Employees ("
    "  Id TEXT PRIMARY KEY, EmpNo TEXT NOT NULL UNIQUE, Name TEXT NOT NULL, Job TEXT, Grade TEXT,"
    "  Status TEXT NOT NULL DEFAULT '\xd8\xb9\xd9\x84\xd9\x89 \xd8\xb1\xd8\xa3\xd8\xb3 \xd8\xa7\xd9\x84\xd8\xb9\xd9\x85\xd9\x84',"
    "  IsDeleted INTEGER NOT NULL DEFAULT 0, CreatedAt TEXT, UpdatedAt TEXT);"
    "CREATE TABLE IF NOT EXISTS EmployeeAnnualBalances ("
    "  EmpId TEXT NOT NULL REFERENCES Employees(Id), Year INTEGER NOT NULL, Days REAL NOT NULL DEFAULT 0,"
    "  PRIMARY KEY (EmpId, Year));"
    "CREATE TABLE IF NOT EXISTS Attendance ("
    "  Id TEXT PRIMARY KEY, EmpId TEXT NOT NULL REFERENCES Employees(Id), AttDate TEXT NOT NULL,"
    "  Status TEXT NOT NULL, LeaveType TEXT, Note TEXT, IsAutoWeeklyRest INTEGER NOT NULL DEFAULT 0,"
    "  SourceLeaveId TEXT, SourcePermissionId TEXT, CreatedAt TEXT, UpdatedAt TEXT);"
    "CREATE UNIQUE INDEX IF NOT EXISTS UX_Attendance_Emp_Date ON Attendance(EmpId, AttDate);"
    "CREATE INDEX IF NOT EXISTS IX_Attendance_Date ON Attendance(AttDate);"
    "CREATE TABLE IF NOT EXISTS Leaves ("
    "  Id TEXT PRIMARY KEY, EmpId TEXT NOT NULL REFERENCES Employees(Id), LeaveType TEXT NOT NULL,"
    "  FromDate TEXT NOT NULL, ToDate TEXT NOT NULL, Days REAL NOT NULL, LeaveYear INTEGER NOT NULL,"
    "  Note TEXT, IsCancelled INTEGER NOT NULL DEFAULT 0, SourceAttendanceId TEXT,"
    "  CreatedAt TEXT, UpdatedAt TEXT);"
    "CREATE INDEX IF NOT EXISTS IX_Leaves_Emp_Year ON Leaves(EmpId, LeaveYear);"
    "CREATE INDEX IF NOT EXISTS IX_Leaves_From ON Leaves(FromDate);"
    "CREATE TABLE IF NOT EXISTS Permissions ("
    "  Id TEXT PRIMARY KEY, EmpId TEXT NOT NULL REFERENCES Employees(Id), PermDate TEXT NOT NULL,"
    "  Note TEXT, IsCancelled INTEGER NOT NULL DEFAULT 0, SourceAttendanceId TEXT,"
    "  CreatedAt TEXT, UpdatedAt TEXT);"
    "CREATE INDEX IF NOT EXISTS IX_Perm_Emp_Month ON Permissions(EmpId, PermDate);"
    "CREATE TABLE IF NOT EXISTS AuditLog (Id INTEGER PRIMARY KEY AUTOINCREMENT, CreatedAt TEXT NOT NULL,"
    "  Action TEXT NOT NULL, Detail TEXT);"
    "CREATE VIEW IF NOT EXISTS vLeaveUsage AS SELECT EmpId, LeaveYear, LeaveType, SUM(Days) AS UsedDays"
    "  FROM Leaves WHERE IsCancelled = 0 GROUP BY EmpId, LeaveYear, LeaveType;";

// Bump this only when an additive schema change is added to EnsureSchemaExtras.
// A file written by an older version gets a fresh safety copy before the change.
static const wchar_t* kSchemaVersion = L"1";

}  // namespace

static bool FileExistsW(const wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static wstring StampForFile() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return Fmt(L"%04d%02d%02d-%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}

static wstring ParentFolder(const wstring& p) {
    size_t pos = p.find_last_of(L"\\/");
    return pos == wstring::npos ? wstring() : p.substr(0, pos);
}

bool Db::QuickCheck(wstring& msg) {
    msg.clear();
    if (!db_) { msg = L"no connection"; return false; }
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db_, "PRAGMA quick_check;", -1, &st, nullptr) != SQLITE_OK) {
        msg = Utf8ToW(sqlite3_errmsg(db_));
        if (st) sqlite3_finalize(st);
        return false;
    }
    bool ok = false;
    if (sqlite3_step(st) == SQLITE_ROW) {
        const unsigned char* t = sqlite3_column_text(st, 0);
        ok = (t != nullptr) && (std::string((const char*)t) == "ok");
        if (!ok && t) msg = Utf8ToW((const char*)t);
    } else {
        msg = Utf8ToW(sqlite3_errmsg(db_));
    }
    sqlite3_finalize(st);
    return ok;
}

bool Db::SettingExistsRaw(const wstring& key, bool& found) {
    found = false;
    if (!db_) return false;
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db_, "SELECT 1 FROM Settings WHERE Key=?1", -1, &st, nullptr) != SQLITE_OK) {
        if (st) sqlite3_finalize(st);
        return false;   // older file without a Settings table: treated as "not done yet"
    }
    std::string k = WToUtf8(key);
    sqlite3_bind_text(st, 1, k.c_str(), (int)k.size(), SQLITE_TRANSIENT);
    found = (sqlite3_step(st) == SQLITE_ROW);
    sqlite3_finalize(st);
    return true;
}

bool Db::SettingValueRaw(const wstring& key, wstring& value, bool& found) {
    value.clear();
    found = false;
    if (!db_) return false;
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(db_, "SELECT Value FROM Settings WHERE Key=?1", -1, &st, nullptr) != SQLITE_OK) {
        if (st) sqlite3_finalize(st);
        return false;   // older file without a Settings table: treated as "no version stored"
    }
    std::string k = WToUtf8(key);
    sqlite3_bind_text(st, 1, k.c_str(), (int)k.size(), SQLITE_TRANSIENT);
    if (sqlite3_step(st) == SQLITE_ROW) {
        const unsigned char* t = sqlite3_column_text(st, 0);
        if (t) value = Utf8ToW((const char*)t);
        found = true;
    }
    sqlite3_finalize(st);
    return true;
}

bool Db::EnsureColumn(const char* table, const char* column, const char* decl, wstring& err) {
    if (!TableExists(table)) return true;
    vector<vector<wstring> > rows;
    std::string sql = "PRAGMA table_info(";
    sql += table;
    sql += ")";
    if (!QueryRows(sql, rows, err)) return false;
    for (size_t i = 0; i < rows.size(); i++) {
        if (rows[i].size() > 1 && rows[i][1] == Utf8ToW(column)) return true;
    }
    std::string alter = "ALTER TABLE ";
    alter += table;
    alter += " ADD COLUMN ";
    alter += column;
    alter += " ";
    alter += decl;
    return Exec(alter.c_str(), err);
}

// Additive-only schema upgrades: missing tables come from kSchema, missing columns
// are added with ALTER TABLE. Nothing is ever dropped, renamed or rebuilt.
bool Db::EnsureSchemaExtras(wstring& err) {
    struct Col { const char* table; const char* column; const char* decl; };
    static const Col cols[] = {
        { "Employees", "Job", "TEXT" },
        { "Employees", "Grade", "TEXT" },
        { "Employees", "Status", "TEXT NOT NULL DEFAULT 'على رأس العمل'" },
        { "Employees", "IsDeleted", "INTEGER NOT NULL DEFAULT 0" },
        { "Employees", "CreatedAt", "TEXT" },
        { "Employees", "UpdatedAt", "TEXT" },
        { "EmployeeAnnualBalances", "Days", "REAL NOT NULL DEFAULT 0" },
        { "Attendance", "LeaveType", "TEXT" },
        { "Attendance", "Note", "TEXT" },
        { "Attendance", "IsAutoWeeklyRest", "INTEGER NOT NULL DEFAULT 0" },
        { "Attendance", "SourceLeaveId", "TEXT" },
        { "Attendance", "SourcePermissionId", "TEXT" },
        { "Attendance", "CreatedAt", "TEXT" },
        { "Attendance", "UpdatedAt", "TEXT" },
        { "Leaves", "Note", "TEXT" },
        { "Leaves", "IsCancelled", "INTEGER NOT NULL DEFAULT 0" },
        { "Leaves", "SourceAttendanceId", "TEXT" },
        { "Leaves", "CreatedAt", "TEXT" },
        { "Leaves", "UpdatedAt", "TEXT" },
        { "Permissions", "Note", "TEXT" },
        { "Permissions", "IsCancelled", "INTEGER NOT NULL DEFAULT 0" },
        { "Permissions", "SourceAttendanceId", "TEXT" },
        { "Permissions", "CreatedAt", "TEXT" },
        { "Permissions", "UpdatedAt", "TEXT" },
        { "AuditLog", "Detail", "TEXT" }
    };
    const int count = (int)(sizeof(cols) / sizeof(cols[0]));
    for (int i = 0; i < count; i++) {
        if (!EnsureColumn(cols[i].table, cols[i].column, cols[i].decl, err)) return false;
    }
    return true;
}

bool Db::Open(const wstring& path, wstring& err, wstring& notice) {
    Close();
    path_ = path;
    notice.clear();
    bool existed = FileExistsW(path);

    int rc = sqlite3_open_v2(WToUtf8(path).c_str(), &db_,
                             SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    if (rc != SQLITE_OK) {
        err = SqlErr(db_, "تعذر فتح قاعدة البيانات");
        Close();
        return false;
    }
    sqlite3_busy_timeout(db_, 4000);

    // An existing database is only ever opened. If it cannot be read it is moved
    // aside (never deleted) and a fresh one is created.
    if (existed) {
        wstring checkMsg;
        if (!QuickCheck(checkMsg)) {
            Close();
            wstring aside = path + L".corrupt-" + StampForFile();
            if (!MoveFileW(path.c_str(), aside.c_str())) {
                err = L"قاعدة البيانات غير قابلة للقراءة، وتعذر تحريكها جانبًا.";
                return false;
            }
            notice = L"ملف قاعدة البيانات كان تالفًا، فتم تحريكه جانبًا باسم:\n" + aside +
                     L"\nوتم إنشاء قاعدة بيانات جديدة فارغة.";
            rc = sqlite3_open_v2(WToUtf8(path).c_str(), &db_,
                                 SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
            if (rc != SQLITE_OK) {
                err = SqlErr(db_, "تعذر إنشاء قاعدة بيانات جديدة");
                Close();
                return false;
            }
            sqlite3_busy_timeout(db_, 4000);
            existed = false;
        }
    }

    wstring pragmaErr;
    Exec("PRAGMA journal_mode=DELETE;", pragmaErr);
    Exec("PRAGMA synchronous=FULL;", pragmaErr);
    Exec("PRAGMA foreign_keys=ON;", pragmaErr);

    // Safety copy of an existing database, taken before any schema work: on the
    // first open of an existing file, and again whenever the file was written by
    // an older schema version, so an upgrade can never run without a copy.
    if (existed) {
        bool done = false;
        SettingExistsRaw(L"FirstRunBackupDone", done);
        wstring fileVersion;
        bool hasVersion = false;
        SettingValueRaw(L"SchemaVersion", fileVersion, hasVersion);
        bool versionUpgrade = !hasVersion || fileVersion != kSchemaVersion;
        if (!done || versionUpgrade) {
            wstring bdir = JoinPath(ParentFolder(path), L"backups");
            if (EnsureFolder(bdir)) {
                wstring target = JoinPath(bdir, L"attendance-" + StampForFile() + L".db");
                if (CopyFileW(path.c_str(), target.c_str(), TRUE)) {
                    if (notice.empty()) notice = L"تم أخذ نسخة احتياطية تلقائية قبل أي تعديل:\n" + target;
                    else notice += L"\n\nونسخة احتياطية: " + target;
                }
            }
        }
    }

    if (!Exec(kSchema, err)) return false;
    if (!EnsureSchemaExtras(err)) return false;

    wstring v;
    bool found = false;
    if (!GetSetting(L"SchemaVersion", v, found, err)) return false;
    if (!found) {
        if (!SetSetting(L"SchemaVersion", kSchemaVersion, err)) return false;
    }
    if (existed) SetSetting(L"FirstRunBackupDone", NowStamp(), err);
    return true;
}

void Db::Close() {
    if (db_) { sqlite3_close(db_); db_ = nullptr; }
}

wstring Db::LastError() const { return db_ ? Utf8ToW(sqlite3_errmsg(db_)) : wstring(); }

bool Db::Exec(const char* sql, wstring& err) {
    char* msg = nullptr;
    if (sqlite3_exec(db_, sql, nullptr, nullptr, &msg) != SQLITE_OK) {
        err = msg ? Utf8ToW(msg) : LastError();
        if (msg) sqlite3_free(msg);
        return false;
    }
    if (msg) sqlite3_free(msg);
    return true;
}

bool Db::TableExists(const char* name) {
    Stmt s(db_, "SELECT 1 FROM sqlite_master WHERE name=?1");
    if (!s.ok()) return false;
    s.Text(1, Utf8ToW(name));
    return s.Row();
}

bool Db::Begin(wstring& err) { return Exec("BEGIN IMMEDIATE;", err); }
bool Db::Commit(wstring& err) { return Exec("COMMIT;", err); }
void Db::Rollback() { wstring e; Exec("ROLLBACK;", e); }

// ---------------- employees ----------------
bool Db::LoadEmployees(int year, vector<Employee>& out, wstring& err) {
    out.clear();
    Stmt s(db_,
        "SELECT e.Id, e.EmpNo, e.Name, COALESCE(e.Job,''), COALESCE(e.Grade,''), e.Status,"
        " COALESCE(b.Days,0)"
        " FROM Employees e LEFT JOIN EmployeeAnnualBalances b ON b.EmpId=e.Id AND b.Year=?1"
        " WHERE e.IsDeleted=0 ORDER BY e.EmpNo");
    if (!s.ok()) { err = LastError(); return false; }
    s.Int(1, year);
    while (s.Row()) {
        Employee e;
        e.id = s.T(0); e.no = s.T(1); e.name = s.T(2); e.job = s.T(3); e.grade = s.T(4);
        e.status = s.T(5); e.annualDays = (int)s.D(6);
        out.push_back(e);
    }
    return true;
}

bool Db::GetEmployee(const wstring& id, int year, Employee& out, bool& found, wstring& err) {
    found = false;
    Stmt s(db_,
        "SELECT e.Id, e.EmpNo, e.Name, COALESCE(e.Job,''), COALESCE(e.Grade,''), e.Status,"
        " COALESCE(b.Days,0) FROM Employees e"
        " LEFT JOIN EmployeeAnnualBalances b ON b.EmpId=e.Id AND b.Year=?2 WHERE e.Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, id); s.Int(2, year);
    if (!s.Row()) return true;
    out.id = s.T(0); out.no = s.T(1); out.name = s.T(2); out.job = s.T(3);
    out.grade = s.T(4); out.status = s.T(5); out.annualDays = (int)s.D(6);
    found = true;
    return true;
}

bool Db::EmpNoTaken(const wstring& no, const wstring& exceptId, wstring& err) {
    Stmt s(db_, "SELECT 1 FROM Employees WHERE EmpNo=?1 AND Id<>?2 LIMIT 1");
    if (!s.ok()) { err = LastError(); return true; }
    s.Text(1, no); s.Text(2, exceptId);
    return s.Row();
}

bool Db::InsertEmployee(Employee& e, int year, wstring& err) {
    if (e.id.empty()) e.id = NewId();
    Stmt s(db_, "INSERT INTO Employees (Id,EmpNo,Name,Job,Grade,Status,IsDeleted,CreatedAt,UpdatedAt)"
                " VALUES (?1,?2,?3,?4,?5,?6,0,?7,?7)");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, e.id); s.Text(2, e.no); s.Text(3, e.name); s.Text(4, e.job);
    s.Text(5, e.grade); s.Text(6, e.status); s.Text(7, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    Stmt b(db_, "INSERT OR REPLACE INTO EmployeeAnnualBalances (EmpId,Year,Days) VALUES (?1,?2,?3)");
    if (!b.ok()) { err = LastError(); return false; }
    b.Text(1, e.id); b.Int(2, year); b.Dbl(3, (double)e.annualDays);
    if (!b.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::UpdateEmployee(const Employee& e, int year, wstring& err) {
    Stmt s(db_, "UPDATE Employees SET EmpNo=?2, Name=?3, Job=?4, Grade=?5, Status=?6, UpdatedAt=?7 WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, e.id); s.Text(2, e.no); s.Text(3, e.name); s.Text(4, e.job);
    s.Text(5, e.grade); s.Text(6, e.status); s.Text(7, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    Stmt b(db_, "INSERT OR REPLACE INTO EmployeeAnnualBalances (EmpId,Year,Days) VALUES (?1,?2,?3)");
    if (!b.ok()) { err = LastError(); return false; }
    b.Text(1, e.id); b.Int(2, year); b.Dbl(3, (double)e.annualDays);
    if (!b.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::DeleteEmployee(const wstring& id, wstring& err) {
    Stmt s(db_, "UPDATE Employees SET IsDeleted=1, UpdatedAt=?2 WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, id); s.Text(2, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

// ---------------- attendance ----------------
bool Db::LoadAttendance(const wstring& date, vector<AttRow>& out, wstring& err) {
    out.clear();
    Stmt s(db_,
        "SELECT e.Id, e.EmpNo, e.Name, COALESCE(e.Job,''),"
        " COALESCE(a.Id,''), COALESCE(a.Status,''), COALESCE(a.LeaveType,''), COALESCE(a.Note,''),"
        " COALESCE(a.IsAutoWeeklyRest,0)"
        " FROM Employees e LEFT JOIN Attendance a ON a.EmpId=e.Id AND a.AttDate=?1"
        " WHERE e.IsDeleted=0 ORDER BY e.EmpNo");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, date);
    while (s.Row()) {
        AttRow r;
        r.empId = s.T(0); r.empNo = s.T(1); r.empName = s.T(2); r.job = s.T(3);
        r.existingId = s.T(4); r.status = s.T(5); r.leaveType = s.T(6); r.note = s.T(7);
        r.isAutoWeeklyRest = s.I(8) != 0;
        out.push_back(r);
    }
    return true;
}

bool Db::GetAttendanceRow(const wstring& empId, const wstring& date, AttRow& out, bool& found, wstring& err) {
    found = false;
    Stmt s(db_, "SELECT Id, Status, COALESCE(LeaveType,''), COALESCE(Note,''), IsAutoWeeklyRest"
                " FROM Attendance WHERE EmpId=?1 AND AttDate=?2");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, empId); s.Text(2, date);
    if (!s.Row()) return true;
    out.existingId = s.T(0); out.status = s.T(1); out.leaveType = s.T(2);
    out.note = s.T(3); out.isAutoWeeklyRest = s.I(4) != 0;
    out.empId = empId;
    found = true;
    return true;
}

bool Db::AttendanceHasRecord(const wstring& empId, const wstring& date, bool& found, wstring& statusOut, wstring& err) {
    found = false;
    Stmt s(db_, "SELECT Status FROM Attendance WHERE EmpId=?1 AND AttDate=?2");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, empId); s.Text(2, date);
    if (!s.Row()) return true;
    statusOut = s.T(0);
    found = true;
    return true;
}

bool Db::InsertAttendance(const wstring& id, const wstring& empId, const wstring& date,
                          const wstring& status, const wstring& leaveType, const wstring& note,
                          bool autoRest, wstring& err) {
    Stmt s(db_, "INSERT INTO Attendance (Id,EmpId,AttDate,Status,LeaveType,Note,IsAutoWeeklyRest,CreatedAt,UpdatedAt)"
                " VALUES (?1,?2,?3,?4,?5,?6,?7,?8,?8)");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, id); s.Text(2, empId); s.Text(3, date); s.Text(4, status);
    s.NullableText(5, leaveType); s.NullableText(6, note); s.Int(7, autoRest ? 1 : 0);
    s.Text(8, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::UpdateAttendance(const wstring& id, const wstring& status, const wstring& leaveType,
                          const wstring& note, bool autoRest, wstring& err) {
    Stmt s(db_, "UPDATE Attendance SET Status=?2, LeaveType=?3, Note=?4, IsAutoWeeklyRest=?5, UpdatedAt=?6 WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, id); s.Text(2, status); s.NullableText(3, leaveType); s.NullableText(4, note);
    s.Int(5, autoRest ? 1 : 0); s.Text(6, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

// The forward links stored on the attendance row itself: the leave / permission the
// day belongs to. These are the primary links; the reverse column on the leave row
// (Leaves.SourceAttendanceId) is only a fallback for older rows.
bool Db::GetAttendanceLinks(const wstring& attId, wstring& leaveId, wstring& permId, wstring& err) {
    leaveId.clear();
    permId.clear();
    if (attId.empty()) return true;
    Stmt s(db_, "SELECT COALESCE(SourceLeaveId,''), COALESCE(SourcePermissionId,'')"
                " FROM Attendance WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, attId);
    if (!s.Row()) return true;
    leaveId = s.T(0);
    permId = s.T(1);
    return true;
}

// Keep the forward link in step with the leave / permission row behind the day.
// An empty id clears the link.
bool Db::SetAttendanceSource(const wstring& attId, bool isLeave, const wstring& linkedId, wstring& err) {
    if (attId.empty()) return true;
    Stmt s(db_, isLeave ? "UPDATE Attendance SET SourceLeaveId=?2, UpdatedAt=?3 WHERE Id=?1"
                        : "UPDATE Attendance SET SourcePermissionId=?2, UpdatedAt=?3 WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, attId);
    s.NullableText(2, linkedId);
    s.Text(3, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::AttendanceSummary(const wstring& date, int& present, int& absent, int& onLeave, wstring& err) {
    present = absent = onLeave = 0;
    Stmt s(db_, "SELECT Status, COUNT(*) FROM Attendance WHERE AttDate=?1 GROUP BY Status");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, date);
    while (s.Row()) {
        wstring st = s.T(0);
        int n = s.I(1);
        if (st == kAttPresent) present += n;
        else if (st == kAttAbsent) absent += n;
        else if (st == kAttLeave) onLeave += n;
    }
    return true;
}

bool Db::RecentAttendance(const wstring& date, int limit, vector<AttRow>& out, wstring& err) {
    out.clear();
    Stmt s(db_,
        "SELECT e.Id, e.EmpNo, e.Name, COALESCE(e.Job,''), a.Id, a.Status,"
        " COALESCE(a.LeaveType,''), COALESCE(a.Note,''), a.IsAutoWeeklyRest"
        " FROM Attendance a JOIN Employees e ON e.Id=a.EmpId"
        " WHERE a.AttDate=?1 ORDER BY a.UpdatedAt DESC LIMIT ?2");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, date); s.Int(2, limit);
    while (s.Row()) {
        AttRow r;
        r.empId = s.T(0); r.empNo = s.T(1); r.empName = s.T(2); r.job = s.T(3);
        r.existingId = s.T(4); r.status = s.T(5); r.leaveType = s.T(6); r.note = s.T(7);
        r.isAutoWeeklyRest = s.I(8) != 0;
        out.push_back(r);
    }
    return true;
}

// ---------------- leaves ----------------
bool Db::LoadLeaves(int year, vector<LeaveRec>& out, wstring& err) {
    out.clear();
    const char* sql = (year > 0)
        ? "SELECT l.Id, l.EmpId, COALESCE(e.Name,''), l.LeaveType, l.FromDate, l.ToDate, l.Days,"
          " l.LeaveYear, COALESCE(l.Note,''), l.IsCancelled, COALESCE(l.SourceAttendanceId,'')"
          " FROM Leaves l LEFT JOIN Employees e ON e.Id=l.EmpId WHERE l.LeaveYear=?1"
          " ORDER BY l.FromDate DESC"
        : "SELECT l.Id, l.EmpId, COALESCE(e.Name,''), l.LeaveType, l.FromDate, l.ToDate, l.Days,"
          " l.LeaveYear, COALESCE(l.Note,''), l.IsCancelled, COALESCE(l.SourceAttendanceId,'')"
          " FROM Leaves l LEFT JOIN Employees e ON e.Id=l.EmpId ORDER BY l.FromDate DESC";
    Stmt s(db_, sql);
    if (!s.ok()) { err = LastError(); return false; }
    if (year > 0) s.Int(1, year);
    while (s.Row()) {
        LeaveRec l;
        l.id = s.T(0); l.empId = s.T(1); l.empName = s.T(2); l.type = s.T(3);
        l.from = s.T(4); l.to = s.T(5); l.days = s.D(6); l.year = s.I(7);
        l.note = s.T(8); l.cancelled = s.I(9) != 0; l.srcAttId = s.T(10);
        out.push_back(l);
    }
    return true;
}

bool Db::GetLeave(const wstring& id, LeaveRec& out, bool& found, wstring& err) {
    found = false;
    Stmt s(db_, "SELECT Id, EmpId, LeaveType, FromDate, ToDate, Days, LeaveYear, COALESCE(Note,''),"
                " IsCancelled, COALESCE(SourceAttendanceId,'') FROM Leaves WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, id);
    if (!s.Row()) return true;
    out.id = s.T(0); out.empId = s.T(1); out.type = s.T(2); out.from = s.T(3); out.to = s.T(4);
    out.days = s.D(5); out.year = s.I(6); out.note = s.T(7); out.cancelled = s.I(8) != 0;
    out.srcAttId = s.T(9);
    found = true;
    return true;
}

bool Db::InsertLeave(LeaveRec& l, wstring& err) {
    if (l.id.empty()) l.id = NewId();
    Stmt s(db_, "INSERT INTO Leaves (Id,EmpId,LeaveType,FromDate,ToDate,Days,LeaveYear,Note,IsCancelled,"
                "SourceAttendanceId,CreatedAt,UpdatedAt) VALUES (?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11,?11)");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, l.id); s.Text(2, l.empId); s.Text(3, l.type); s.Text(4, l.from); s.Text(5, l.to);
    s.Dbl(6, l.days); s.Int(7, l.year); s.NullableText(8, l.note);
    s.Int(9, l.cancelled ? 1 : 0); s.NullableText(10, l.srcAttId); s.Text(11, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::UpdateLeave(const LeaveRec& l, wstring& err) {
    Stmt s(db_, "UPDATE Leaves SET LeaveType=?2, FromDate=?3, ToDate=?4, Days=?5, LeaveYear=?6,"
                " Note=?7, IsCancelled=?8, SourceAttendanceId=?9, UpdatedAt=?10 WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, l.id); s.Text(2, l.type); s.Text(3, l.from); s.Text(4, l.to); s.Dbl(5, l.days);
    s.Int(6, l.year); s.NullableText(7, l.note); s.Int(8, l.cancelled ? 1 : 0);
    s.NullableText(9, l.srcAttId); s.Text(10, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::SetLeaveCancelled(const wstring& id, bool cancelled, wstring& err) {
    Stmt s(db_, "UPDATE Leaves SET IsCancelled=?2, UpdatedAt=?3 WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, id); s.Int(2, cancelled ? 1 : 0); s.Text(3, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::UsedLeaveDays(const wstring& empId, int year, const wstring& type,
                       const wstring& exceptId, double& out, wstring& err) {
    out = 0;
    Stmt s(db_, "SELECT COALESCE(SUM(Days),0) FROM Leaves WHERE EmpId=?1 AND LeaveYear=?2 AND LeaveType=?3"
                " AND IsCancelled=0 AND Id<>?4");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, empId); s.Int(2, year); s.Text(3, type); s.Text(4, exceptId);
    if (s.Row()) out = s.D(0);
    return true;
}

bool Db::SickTotal(const wstring& from, const wstring& to, double& out, wstring& err) {
    out = 0;
    Stmt s(db_, "SELECT COALESCE(SUM(Days),0) FROM Leaves WHERE LeaveType=?3 AND IsCancelled=0"
                " AND FromDate>=?1 AND FromDate<=?2");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, from); s.Text(2, to); s.Text(3, kLeaveSick);
    if (s.Row()) out = s.D(0);
    return true;
}

// ---------------- permissions ----------------
bool Db::LoadPermissions(const wstring& month, vector<PermRec>& out, wstring& err) {
    out.clear();
    Stmt s(db_, "SELECT p.Id, p.EmpId, COALESCE(e.Name,''), p.PermDate, COALESCE(p.Note,''),"
                " p.IsCancelled, COALESCE(p.SourceAttendanceId,'')"
                " FROM Permissions p LEFT JOIN Employees e ON e.Id=p.EmpId"
                " WHERE substr(p.PermDate,1,7)=?1 ORDER BY p.PermDate DESC");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, month);
    while (s.Row()) {
        PermRec p;
        p.id = s.T(0); p.empId = s.T(1); p.empName = s.T(2); p.date = s.T(3);
        p.note = s.T(4); p.cancelled = s.I(5) != 0; p.srcAttId = s.T(6);
        out.push_back(p);
    }
    return true;
}

bool Db::GetPermission(const wstring& id, PermRec& out, bool& found, wstring& err) {
    found = false;
    Stmt s(db_, "SELECT Id, EmpId, PermDate, COALESCE(Note,''), IsCancelled,"
                " COALESCE(SourceAttendanceId,'') FROM Permissions WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, id);
    if (!s.Row()) return true;
    out.id = s.T(0); out.empId = s.T(1); out.date = s.T(2); out.note = s.T(3);
    out.cancelled = s.I(4) != 0; out.srcAttId = s.T(5);
    found = true;
    return true;
}

bool Db::InsertPermission(PermRec& p, wstring& err) {
    if (p.id.empty()) p.id = NewId();
    Stmt s(db_, "INSERT INTO Permissions (Id,EmpId,PermDate,Note,IsCancelled,SourceAttendanceId,CreatedAt,UpdatedAt)"
                " VALUES (?1,?2,?3,?4,?5,?6,?7,?7)");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, p.id); s.Text(2, p.empId); s.Text(3, p.date); s.NullableText(4, p.note);
    s.Int(5, p.cancelled ? 1 : 0); s.NullableText(6, p.srcAttId); s.Text(7, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::SetPermissionCancelled(const wstring& id, bool cancelled, wstring& err) {
    Stmt s(db_, "UPDATE Permissions SET IsCancelled=?2, UpdatedAt=?3 WHERE Id=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, id); s.Int(2, cancelled ? 1 : 0); s.Text(3, NowStamp());
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::CountPermissions(const wstring& empId, const wstring& month,
                          const wstring& exceptId, int& out, wstring& err) {
    out = 0;
    Stmt s(db_, "SELECT COUNT(*) FROM Permissions WHERE EmpId=?1 AND substr(PermDate,1,7)=?2"
                " AND IsCancelled=0 AND Id<>?3");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, empId); s.Text(2, month); s.Text(3, exceptId);
    if (s.Row()) out = s.I(0);
    return true;
}

// ---------------- audit + settings ----------------
bool Db::AddAudit(const wstring& action, const wstring& detail, wstring& err) {
    Stmt s(db_, "INSERT INTO AuditLog (CreatedAt,Action,Detail) VALUES (?1,?2,?3)");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, NowStamp()); s.Text(2, action); s.NullableText(3, detail);
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::LoadAudit(int limit, vector<AuditEntry>& out, wstring& err) {
    out.clear();
    Stmt s(db_, "SELECT CreatedAt, Action, COALESCE(Detail,'') FROM AuditLog ORDER BY Id DESC LIMIT ?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Int(1, limit);
    while (s.Row()) {
        AuditEntry a;
        a.at = s.T(0); a.action = s.T(1); a.detail = s.T(2);
        out.push_back(a);
    }
    return true;
}

bool Db::GetSetting(const wstring& key, wstring& value, bool& found, wstring& err) {
    found = false;
    Stmt s(db_, "SELECT Value FROM Settings WHERE Key=?1");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, key);
    if (!s.Row()) return true;
    value = s.T(0);
    found = true;
    return true;
}

bool Db::SetSetting(const wstring& key, const wstring& value, wstring& err) {
    Stmt s(db_, "INSERT OR REPLACE INTO Settings (Key,Value) VALUES (?1,?2)");
    if (!s.ok()) { err = LastError(); return false; }
    s.Text(1, key); s.Text(2, value);
    if (!s.Done()) { err = LastError(); return false; }
    return true;
}

bool Db::QueryRows(const std::string& sql, vector<vector<wstring> >& out, wstring& err) {
    out.clear();
    Stmt s(db_, sql.c_str());
    if (!s.ok()) { err = LastError(); return false; }
    int n = s.Cols();
    while (s.Row()) {
        vector<wstring> row;
        for (int i = 0; i < n; i++) row.push_back(s.T(i));
        out.push_back(row);
    }
    return true;
}

bool Db::CountRows(const char* table, int& out, wstring& err) {
    out = 0;
    std::string sql = "SELECT COUNT(*) FROM ";
    sql += table;
    Stmt s(db_, sql.c_str());
    if (!s.ok()) { err = LastError(); return false; }
    if (s.Row()) out = s.I(0);
    return true;
}
