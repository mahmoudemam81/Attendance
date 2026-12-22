#pragma once
#include "app.h"
#include "models.h"
#include "db.h"

namespace biz {

// ---- attendance defaults / rules
wstring DefaultStatusFor(const wstring& iso);
double CountLeaveDays(Db& db, const wstring& empId, const wstring& type,
                      const wstring& from, const wstring& to, wstring& err);
bool SaveAttendance(Db& db, const wstring& date, vector<AttRow>& rows, int year,
                    wstring& err, wstring& msg);
bool ApplyWeeklyRest(Db& db, const wstring& date, vector<AttRow>& rows,
                     wstring& err, wstring& msg);

// ---- balances
bool LoadBalances(Db& db, int year, vector<BalanceRow>& out, wstring& err);
bool LoadPermissionSummary(Db& db, const wstring& month, vector<PermSummaryRow>& out, wstring& err);

// ---- leaves and permissions
bool RecordLeave(Db& db, LeaveRec& l, wstring& err, wstring& msg);
bool CancelLeave(Db& db, const wstring& id, wstring& err, wstring& msg);
bool RecordPermission(Db& db, PermRec& p, wstring& err, wstring& msg);
bool CancelPermission(Db& db, const wstring& id, wstring& err, wstring& msg);

// ---- reports
struct ReportData {
    wstring title;
    wstring subtitle;
    vector<wstring> headers;
    vector<ReportRow> rows;
    wstring footer;
};

bool BuildReport(Db& db, int kind, const wstring& from, const wstring& to,
                 const wstring& empId, ReportData& out, wstring& err);
bool ExportCsv(const wstring& path, const ReportData& data, wstring& err);
wstring BuildReportHtml(const ReportData& data);
bool OpenInBrowser(const wstring& htmlPath, wstring& err);

// ---- backup
bool ExportBackup(Db& db, const wstring& path, wstring& err);
bool RestoreBackup(Db& db, const wstring& path, wstring& err, wstring& msg);

// ---- helpers
wstring SqlQuote(const wstring& v);

}  // namespace biz
