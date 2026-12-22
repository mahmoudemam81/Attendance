#pragma once
#include "app.h"
#include "models.h"

struct sqlite3;

// Thin, transaction-aware wrapper around the bundled SQLite amalgamation.
class Db {
public:
    Db() {}
    ~Db() { Close(); }

    bool Open(const wstring& path, wstring& err, wstring& notice);
    const wstring& Path() const { return path_; }
    void Close();
    bool IsOpen() const { return db_ != nullptr; }
    sqlite3* raw() { return db_; }
    wstring LastError() const;
    bool Exec(const char* sql, wstring& err);
    bool TableExists(const char* name);
    bool Begin(wstring& err);
    bool Commit(wstring& err);
    void Rollback();

    // ---- employees
    bool LoadEmployees(int year, vector<Employee>& out, wstring& err);
    bool GetEmployee(const wstring& id, int year, Employee& out, bool& found, wstring& err);
    bool EmpNoTaken(const wstring& no, const wstring& exceptId, wstring& err);
    bool InsertEmployee(Employee& e, int year, wstring& err);
    bool UpdateEmployee(const Employee& e, int year, wstring& err);
    bool DeleteEmployee(const wstring& id, wstring& err);

    // ---- attendance
    bool LoadAttendance(const wstring& date, vector<AttRow>& out, wstring& err);
    bool GetAttendanceRow(const wstring& empId, const wstring& date, AttRow& out, bool& found, wstring& err);
    bool AttendanceHasRecord(const wstring& empId, const wstring& date, bool& found, wstring& statusOut, wstring& err);
    bool InsertAttendance(const wstring& id, const wstring& empId, const wstring& date,
                          const wstring& status, const wstring& leaveType, const wstring& note,
                          bool autoRest, wstring& err);
    bool UpdateAttendance(const wstring& id, const wstring& status, const wstring& leaveType,
                          const wstring& note, bool autoRest, wstring& err);
    bool GetAttendanceLinks(const wstring& attId, wstring& leaveId, wstring& permId, wstring& err);
    bool SetAttendanceSource(const wstring& attId, bool isLeave, const wstring& linkedId, wstring& err);
    bool AttendanceSummary(const wstring& date, int& present, int& absent, int& onLeave, wstring& err);
    bool RecentAttendance(const wstring& date, int limit, vector<AttRow>& out, wstring& err);

    // ---- leaves
    bool LoadLeaves(int year, vector<LeaveRec>& out, wstring& err);       // year=0 -> all
    bool GetLeave(const wstring& id, LeaveRec& out, bool& found, wstring& err);
    bool InsertLeave(LeaveRec& l, wstring& err);
    bool UpdateLeave(const LeaveRec& l, wstring& err);
    bool SetLeaveCancelled(const wstring& id, bool cancelled, wstring& err);
    bool UsedLeaveDays(const wstring& empId, int year, const wstring& type,
                       const wstring& exceptId, double& out, wstring& err);
    bool SickTotal(const wstring& from, const wstring& to, double& out, wstring& err);

    // ---- permissions
    bool LoadPermissions(const wstring& month, vector<PermRec>& out, wstring& err);
    bool GetPermission(const wstring& id, PermRec& out, bool& found, wstring& err);
    bool InsertPermission(PermRec& p, wstring& err);
    bool SetPermissionCancelled(const wstring& id, bool cancelled, wstring& err);
    bool CountPermissions(const wstring& empId, const wstring& month,
                          const wstring& exceptId, int& out, wstring& err);

    // ---- audit + settings
    bool AddAudit(const wstring& action, const wstring& detail, wstring& err);
    bool LoadAudit(int limit, vector<AuditEntry>& out, wstring& err);
    bool GetSetting(const wstring& key, wstring& value, bool& found, wstring& err);
    bool SetSetting(const wstring& key, const wstring& value, wstring& err);

    // ---- generic read helper used by reports and the backup exporter
    bool QueryRows(const std::string& sql, vector<vector<wstring> >& out, wstring& err);

    // ---- raw counts (backup screen)
    bool CountRows(const char* table, int& out, wstring& err);

private:
    sqlite3* db_ = nullptr;
    wstring path_;
    bool QuickCheck(wstring& msg);
    bool SettingExistsRaw(const wstring& key, bool& found);
    bool SettingValueRaw(const wstring& key, wstring& value, bool& found);
    bool EnsureColumn(const char* table, const char* column, const char* decl, wstring& err);
    bool EnsureSchemaExtras(wstring& err);
};
