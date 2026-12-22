#include "business.h"

namespace {

wstring Num(double v) { return FormatNum(v, 2); }


// ---------- reverse sync: a stored leave / permission writes the daily sheet ----------
// A day is written only when it is empty or carries a default/auto status
// ("حاضر" or "راحة أسبوعية"). A manual status such as غائب / مأمورية / عطلة رسمية
// is never overwritten, and such a day is not counted as a leave day either.
static bool SyncLeaveToAttendance(Db& db, const LeaveRec& l, wstring& err) {
    wstring d = l.from;
    while (d <= l.to) {
        bool found = false;
        wstring status;
        if (!db.AttendanceHasRecord(l.empId, d, found, status, err)) return false;
        bool counted = (l.type == kLeaveSick) ? true : !IsWeekendIso(d);
        if (!counted && found && status != kAttWeeklyRest) counted = true;
        if (counted) {
            if (!found) {
                wstring attId = NewId();
                if (!db.InsertAttendance(attId, l.empId, d, kAttLeave, l.type, L"", false, err)) return false;
                std::string sql = "UPDATE Attendance SET SourceLeaveId=" + WToUtf8(biz::SqlQuote(l.id)) +
                                  " WHERE Id=" + WToUtf8(biz::SqlQuote(attId));
                if (!db.Exec(sql.c_str(), err)) return false;
            } else if (status == kAttPresent || status == kAttWeeklyRest) {
                AttRow row;
                bool rowFound = false;
                if (!db.GetAttendanceRow(l.empId, d, row, rowFound, err)) return false;
                if (!db.UpdateAttendance(row.existingId, kAttLeave, l.type, row.note, false, err)) return false;
                std::string sql = "UPDATE Attendance SET SourceLeaveId=" + WToUtf8(biz::SqlQuote(l.id)) +
                                  " WHERE Id=" + WToUtf8(biz::SqlQuote(row.existingId));
                if (!db.Exec(sql.c_str(), err)) return false;
            }
        }
        d = AddDaysIso(d, 1);
    }
    return true;
}

static bool SyncPermissionToAttendance(Db& db, const PermRec& p, wstring& err) {
    bool found = false;
    wstring status;
    if (!db.AttendanceHasRecord(p.empId, p.date, found, status, err)) return false;
    if (!found) {
        wstring attId = NewId();
        if (!db.InsertAttendance(attId, p.empId, p.date, kAttPermission, L"", p.note, false, err)) return false;
        std::string sql = "UPDATE Attendance SET SourcePermissionId=" + WToUtf8(biz::SqlQuote(p.id)) +
                          " WHERE Id=" + WToUtf8(biz::SqlQuote(attId));
        return db.Exec(sql.c_str(), err);
    }
    if (status == kAttPresent || status == kAttWeeklyRest) {
        AttRow row;
        bool rowFound = false;
        if (!db.GetAttendanceRow(p.empId, p.date, row, rowFound, err)) return false;
        if (!db.UpdateAttendance(row.existingId, kAttPermission, L"", row.note, false, err)) return false;
        std::string sql = "UPDATE Attendance SET SourcePermissionId=" + WToUtf8(biz::SqlQuote(p.id)) +
                          " WHERE Id=" + WToUtf8(biz::SqlQuote(row.existingId));
        return db.Exec(sql.c_str(), err);
    }
    return true;
}

// Undo the reverse sync: every attendance row that points at this leave / permission
// goes back to the default status for its own date and loses the link.
static bool ClearAttendanceLinks(Db& db, const wchar_t* column, const wstring& id, wstring& err) {
    vector<vector<wstring> > rows;
    std::string sql = "SELECT Id, AttDate FROM Attendance WHERE ";
    sql += WToUtf8(column);
    sql += "=" + WToUtf8(biz::SqlQuote(id));
    if (!db.QueryRows(sql, rows, err)) return false;
    for (size_t i = 0; i < rows.size(); i++) {
        if (rows[i].size() < 2) continue;
        if (!db.UpdateAttendance(rows[i][0], biz::DefaultStatusFor(rows[i][1]), L"", L"", false, err)) return false;
        std::string clear = "UPDATE Attendance SET ";
        clear += WToUtf8(column);
        clear += "=NULL WHERE Id=" + WToUtf8(biz::SqlQuote(rows[i][0]));
        if (!db.Exec(clear.c_str(), err)) return false;
    }
    return true;
}

// The link can live on either side: Attendance.SourceLeaveId (written whenever a day
// is saved as a leave) or Leaves.SourceAttendanceId (written when a leave comes from
// an attendance row). The attendance row is checked first.
bool FetchLinkedLeaveId(Db& db, const wstring& attId, wstring& outId, wstring& err) {
    outId.clear();
    if (attId.empty()) return true;
    wstring fwdLeave, fwdPerm;
    if (!db.GetAttendanceLinks(attId, fwdLeave, fwdPerm, err)) return false;
    if (!fwdLeave.empty()) { outId = fwdLeave; return true; }
    vector<vector<wstring> > rows;
    std::string sql = "SELECT Id FROM Leaves WHERE SourceAttendanceId=" +
                      WToUtf8(biz::SqlQuote(attId)) + " LIMIT 1";
    if (!db.QueryRows(sql, rows, err)) return false;
    if (!rows.empty()) outId = rows[0][0];
    return true;
}

bool FetchLinkedPermissionId(Db& db, const wstring& attId, wstring& outId, wstring& err) {
    outId.clear();
    if (attId.empty()) return true;
    wstring fwdLeave, fwdPerm;
    if (!db.GetAttendanceLinks(attId, fwdLeave, fwdPerm, err)) return false;
    if (!fwdPerm.empty()) { outId = fwdPerm; return true; }
    vector<vector<wstring> > rows;
    std::string sql = "SELECT Id FROM Permissions WHERE SourceAttendanceId=" +
                      WToUtf8(biz::SqlQuote(attId)) + " LIMIT 1";
    if (!db.QueryRows(sql, rows, err)) return false;
    if (!rows.empty()) outId = rows[0][0];
    return true;
}

// Item 5: a new leave may not overlap another live (non-cancelled) leave of the
// same employee. Existing rows are only read here, never changed or removed.
static bool FindOverlappingLeave(Db& db, const wstring& empId, const wstring& from,
                                 const wstring& to, const wstring& exceptId,
                                 LeaveRec& hit, bool& found, wstring& err) {
    found = false;
    std::string sql = "SELECT Id, LeaveType, FromDate, ToDate FROM Leaves WHERE EmpId=" +
                      WToUtf8(biz::SqlQuote(empId)) + " AND IsCancelled=0 AND FromDate<=" +
                      WToUtf8(biz::SqlQuote(to)) + " AND ToDate>=" + WToUtf8(biz::SqlQuote(from));
    if (!exceptId.empty()) sql += " AND Id<>" + WToUtf8(biz::SqlQuote(exceptId));
    sql += " ORDER BY FromDate LIMIT 1";
    vector<vector<wstring> > rows;
    if (!db.QueryRows(sql, rows, err)) return false;
    if (rows.empty() || rows[0].size() < 4) return true;
    hit.id = rows[0][0];
    hit.type = rows[0][1];
    hit.from = rows[0][2];
    hit.to = rows[0][3];
    found = true;
    return true;
}

bool ResetAttendanceToDefault(Db& db, const wstring& attId, wstring& err) {
    if (attId.empty()) return true;
    vector<vector<wstring> > rows;
    std::string sql = "SELECT AttDate FROM Attendance WHERE Id=" + WToUtf8(biz::SqlQuote(attId));
    if (!db.QueryRows(sql, rows, err)) return false;
    if (rows.empty()) return true;
    wstring date = rows[0][0];
    wstring status = biz::DefaultStatusFor(date);
    if (!db.UpdateAttendance(attId, status, L"", L"", false, err)) return false;
    if (!db.SetAttendanceSource(attId, true, L"", err)) return false;
    return db.SetAttendanceSource(attId, false, L"", err);
}

// Behaviour when one day of a leave is changed from the daily sheet.
//   true  = split the leave: the changed day leaves it, the rest of the period stays
//   false = cancel the whole leave
// The user still chooses between the two; this is the current default, one line to flip.
static const bool kSplitLeaveOnDayChange = true;

// Take one day out of a leave. With the split default the days before and after the
// day stay as leaves (this row keeps the first part, the second part becomes a new
// row) and the attendance rows of the second part are re-pointed at it. Nothing is
// deleted, and no other day is touched.
static bool RemoveDayFromLeave(Db& db, LeaveRec& l, const wstring& day, wstring& note, wstring& err) {
    note.clear();
    if (day < l.from || day > l.to) return true;
    if (!kSplitLeaveOnDayChange) {
        if (!db.SetLeaveCancelled(l.id, true, err)) return false;
        l.cancelled = true;
        note = Fmt(L"اتلغت الإجازة كلها (%s إلى %s)", l.from.c_str(), l.to.c_str());
        return true;
    }
    const wstring beforeTo = AddDaysIso(day, -1);
    const wstring afterFrom = AddDaysIso(day, 1);
    const bool hasBefore = (l.from <= beforeTo);
    const bool hasAfter = (afterFrom <= l.to);
    if (!hasBefore && !hasAfter) {
        if (!db.SetLeaveCancelled(l.id, true, err)) return false;
        l.cancelled = true;
        note = L"الإجازة كانت يوم واحد فاتلغت";
        return true;
    }
    if (hasBefore) {
        LeaveRec first = l;
        first.to = beforeTo;
        first.srcAttId.clear();
        first.days = biz::CountLeaveDays(db, l.empId, l.type, first.from, first.to, err);
        if (first.days < 0) return false;
        if (!db.UpdateLeave(first, err)) return false;
    } else {
        if (!db.SetLeaveCancelled(l.id, true, err)) return false;
    }
    if (hasAfter) {
        LeaveRec second;
        second.empId = l.empId;
        second.type = l.type;
        second.from = afterFrom;
        second.to = l.to;
        second.note = l.note;
        second.year = l.year;
        second.days = biz::CountLeaveDays(db, l.empId, l.type, second.from, second.to, err);
        if (second.days < 0) return false;
        if (!db.InsertLeave(second, err)) return false;
        std::string sql = "UPDATE Attendance SET SourceLeaveId=" + WToUtf8(biz::SqlQuote(second.id)) +
                          " WHERE EmpId=" + WToUtf8(biz::SqlQuote(l.empId)) +
                          " AND AttDate>=" + WToUtf8(biz::SqlQuote(second.from)) +
                          " AND AttDate<=" + WToUtf8(biz::SqlQuote(second.to)) +
                          " AND SourceLeaveId=" + WToUtf8(biz::SqlQuote(l.id));
        if (!db.Exec(sql.c_str(), err)) return false;
    }
    if (hasBefore && hasAfter) {
        note = Fmt(L"اتقسمت الإجازة: اليوم خرج منها، وفضلت من %s إلى %s ومن %s إلى %s",
                   l.from.c_str(), beforeTo.c_str(), afterFrom.c_str(), l.to.c_str());
    } else if (hasBefore) {
        note = Fmt(L"اتقصرت الإجازة على ما قبل اليوم: من %s إلى %s", l.from.c_str(), beforeTo.c_str());
    } else {
        note = Fmt(L"اتنقلت بداية الإجازة لبعد اليوم: من %s إلى %s", afterFrom.c_str(), l.to.c_str());
    }
    return true;
}

}  // namespace

wstring biz::SqlQuote(const wstring& v) {
    wstring out = L"'";
    for (size_t i = 0; i < v.size(); i++) {
        if (v[i] == L'\'') out += L"''";
        else out += v[i];
    }
    out += L"'";
    return out;
}

wstring biz::DefaultStatusFor(const wstring& iso) {
    return IsWeekendIso(iso) ? wstring(kAttWeeklyRest) : wstring(kAttPresent);
}

double biz::CountLeaveDays(Db& db, const wstring& empId, const wstring& type,
                           const wstring& from, const wstring& to, wstring& err) {
    if (!IsIsoDate(from) || !IsIsoDate(to) || from > to) return 0;
    if (type == kLeaveSick) {
        double days = 0;
        wstring d = from;
        while (d <= to) { days += 1; d = AddDaysIso(d, 1); }
        return days;
    }
    double days = 0;
    wstring d = from;
    while (d <= to) {
        bool counted = !IsWeekendIso(d);
        if (!counted) {
            bool found = false;
            wstring status;
            if (!db.AttendanceHasRecord(empId, d, found, status, err)) return -1;
            if (found && status != kAttWeeklyRest) counted = true;
        }
        if (counted) days += 1;
        d = AddDaysIso(d, 1);
    }
    return days;
}

bool biz::LoadBalances(Db& db, int year, vector<BalanceRow>& out, wstring& err) {
    out.clear();
    vector<Employee> emps;
    if (!db.LoadEmployees(year, emps, err)) return false;
    for (size_t i = 0; i < emps.size(); i++) {
        BalanceRow b;
        b.empId = emps[i].id;
        b.empNo = emps[i].no;
        b.empName = emps[i].name;
        b.annualEntitled = emps[i].annualDays;
        if (!db.UsedLeaveDays(emps[i].id, year, kLeaveAnnual, L"", b.annualUsed, err)) return false;
        if (!db.UsedLeaveDays(emps[i].id, year, kLeaveCasual, L"", b.casualUsed, err)) return false;
        if (!db.UsedLeaveDays(emps[i].id, year, kLeaveSick, L"", b.sickUsed, err)) return false;
        out.push_back(b);
    }
    return true;
}

bool biz::LoadPermissionSummary(Db& db, const wstring& month, vector<PermSummaryRow>& out, wstring& err) {
    out.clear();
    vector<Employee> emps;
    if (!db.LoadEmployees(_wtoi(month.substr(0, 4).c_str()), emps, err)) return false;
    vector<PermRec> perms;
    if (!db.LoadPermissions(month, perms, err)) return false;
    for (size_t i = 0; i < emps.size(); i++) {
        PermSummaryRow row;
        row.empId = emps[i].id;
        row.empNo = emps[i].no;
        row.empName = emps[i].name;
        for (size_t j = 0; j < perms.size(); j++) {
            if (perms[j].empId == emps[i].id && !perms[j].cancelled) {
                row.used += 1;
                row.dates.push_back(perms[j].date);
            }
        }
        std::sort(row.dates.begin(), row.dates.end());
        out.push_back(row);
    }
    return true;
}

bool biz::SaveAttendance(Db& db, const wstring& date, vector<AttRow>& rows, int year,
                         wstring& err, wstring& msg) {
    wstring txErr;
    if (!db.Begin(txErr)) { err = txErr; return false; }
    const int dateYear = _wtoi(YearOfIso(date).c_str());   // the year the record belongs to
    int saved = 0;
    vector<wstring> notes;                                 // what happened to the linked leaves
    for (size_t i = 0; i < rows.size(); i++) {
        AttRow& r = rows[i];
        wstring status = r.status.empty() ? DefaultStatusFor(date) : r.status;
        wstring leaveType = r.leaveType;
        if (status != kAttLeave) leaveType.clear();

        wstring attId = r.existingId;
        if (attId.empty()) {
            attId = NewId();
            if (!db.InsertAttendance(attId, r.empId, date, status, leaveType, r.note,
                                     status == kAttWeeklyRest, err)) {
                db.Rollback();
                return false;
            }
        } else {
            if (!db.UpdateAttendance(attId, status, leaveType, r.note,
                                     status == kAttWeeklyRest, err)) {
                db.Rollback();
                return false;
            }
        }
        r.existingId = attId;

        wstring linkedLeave, linkedPerm;
        if (!FetchLinkedLeaveId(db, attId, linkedLeave, err)) { db.Rollback(); return false; }
        if (!FetchLinkedPermissionId(db, attId, linkedPerm, err)) { db.Rollback(); return false; }

        // ---- the leave behind this day ---------------------------------------
        // The day may belong to a leave recorded from the leaves screen (forward link
        // on the attendance row) or to one created from an attendance row (reverse
        // link). Either way the same leave row is updated, never duplicated.
        LeaveRec linked;
        bool hasLinked = false;
        if (!linkedLeave.empty()) {
            if (!db.GetLeave(linkedLeave, linked, hasLinked, err)) { db.Rollback(); return false; }
            if (hasLinked && linked.cancelled) hasLinked = false;
            if (hasLinked && (date < linked.from || date > linked.to)) hasLinked = false;
        }
        if (!hasLinked) linkedLeave.clear();

        const wstring wantType = leaveType.empty() ? wstring(kLeaveAnnual) : leaveType;
        bool newLeaveNeeded = false;
        bool removeDay = false;
        if (status == kAttLeave) {
            if (hasLinked && linked.from == linked.to) {
                // the leave is exactly this day: keep the row and take the new type
            } else if (hasLinked && linked.type == wantType) {
                // the day already sits inside a live leave of the same type: nothing to do
            } else {
                newLeaveNeeded = true;
                removeDay = hasLinked;
            }
        } else if (hasLinked) {
            removeDay = true;
        }

        if (newLeaveNeeded && wantType != kLeaveSick) {
            Employee emp;
            bool found = false;
            if (!db.GetEmployee(r.empId, dateYear, emp, found, err)) { db.Rollback(); return false; }
            double entitled = (wantType == kLeaveAnnual) ? (double)emp.annualDays : (double)kCasualDaysPerYear;
            double used = 0;
            if (!db.UsedLeaveDays(r.empId, dateYear, wantType, linkedLeave, used, err)) { db.Rollback(); return false; }
            if (used + 1 > entitled) {
                db.Rollback();
                msg = Fmt(L"الرصيد لا يكفي: %s — %s مستخدم %s من %s",
                          r.empName.c_str(), wantType.c_str(), Num(used).c_str(), Num(entitled).c_str());
                return false;
            }
        }

        if (removeDay && hasLinked) {
            wstring splitNote;
            if (!RemoveDayFromLeave(db, linked, date, splitNote, err)) { db.Rollback(); return false; }
            if (!splitNote.empty()) notes.push_back(r.empName + L": " + splitNote);
            linkedLeave.clear();
            hasLinked = false;
        }

        if (status == kAttLeave) {
            if (hasLinked && linked.from == linked.to) {
                // one-day leave: keep the row and take the new type
                LeaveRec upd = linked;
                upd.from = date;
                upd.to = date;
                upd.type = wantType;
                upd.days = 1;
                upd.note = r.note;
                upd.srcAttId = attId;
                if (!db.UpdateLeave(upd, err)) { db.Rollback(); return false; }
            } else if (!hasLinked) {
                // the day is not inside a live leave yet: give it its own one-day record
                LeaveRec l;
                l.empId = r.empId;
                l.type = wantType;
                l.from = date;
                l.to = date;
                l.days = 1;
                l.year = dateYear;
                l.note = r.note;
                l.srcAttId = attId;
                if (!db.InsertLeave(l, err)) { db.Rollback(); return false; }
                linkedLeave = l.id;
            }
            if (!db.SetAttendanceSource(attId, true, linkedLeave, err)) { db.Rollback(); return false; }
            if (!linkedPerm.empty()) {
                if (!db.SetPermissionCancelled(linkedPerm, true, err)) { db.Rollback(); return false; }
                if (!db.SetAttendanceSource(attId, false, L"", err)) { db.Rollback(); return false; }
            }
        } else if (status == kAttPermission) {
            wstring month = MonthOfIso(date);
            bool hasPerm = false;
            PermRec linkedP;
            if (!linkedPerm.empty()) {
                if (!db.GetPermission(linkedPerm, linkedP, hasPerm, err)) { db.Rollback(); return false; }
                if (hasPerm && (linkedP.cancelled || linkedP.date != date)) hasPerm = false;
            }
            if (!hasPerm) {
                int used = 0;
                if (!db.CountPermissions(r.empId, month, L"", used, err)) { db.Rollback(); return false; }
                if (used + 1 > kPermissionsPerMonth) {
                    db.Rollback();
                    msg = Fmt(L"تجاوز حد الأذونات: %s — مستخدم %d من %d في شهر %s",
                              r.empName.c_str(), used, kPermissionsPerMonth, month.c_str());
                    return false;
                }
                PermRec p;
                p.empId = r.empId;
                p.date = date;
                p.note = r.note;
                p.srcAttId = attId;
                if (!db.InsertPermission(p, err)) { db.Rollback(); return false; }
                linkedPerm = p.id;
            }
            if (!db.SetAttendanceSource(attId, false, linkedPerm, err)) { db.Rollback(); return false; }
        } else {
            if (!linkedPerm.empty()) {
                if (!db.SetPermissionCancelled(linkedPerm, true, err)) { db.Rollback(); return false; }
            }
            if (!db.SetAttendanceSource(attId, true, L"", err)) { db.Rollback(); return false; }
            if (!db.SetAttendanceSource(attId, false, L"", err)) { db.Rollback(); return false; }
        }
        saved++;
    }
    wstring noteText;
    for (size_t k = 0; k < notes.size(); k++) {
        if (!noteText.empty()) noteText += L" | ";
        noteText += notes[k];
    }
    wstring auditDetail = Fmt(L"%s — %d عامل", date.c_str(), saved);
    if (!noteText.empty()) auditDetail += L" — " + noteText;
    if (!db.AddAudit(L"حفظ الحضور اليومي", auditDetail, err)) { db.Rollback(); return false; }
    if (!db.Commit(txErr)) { err = txErr; db.Rollback(); return false; }
    msg = Fmt(L"تم حفظ حضور %s (%d عامل)", date.c_str(), saved);
    if (!noteText.empty()) msg += L"\n" + noteText;
    return true;
}

bool biz::ApplyWeeklyRest(Db& db, const wstring& date, vector<AttRow>& rows,
                          wstring& err, wstring& msg) {
    if (!IsWeekendIso(date)) {
        msg = L"الراحة الأسبوعية تُطبق أيام الجمعة والسبت فقط.";
        return false;
    }
    int changed = 0;
    for (size_t i = 0; i < rows.size(); i++) {
        if (rows[i].existingId.empty()) {
            rows[i].status = kAttWeeklyRest;
            rows[i].isAutoWeeklyRest = true;
            rows[i].dirty = true;
            changed++;
        }
    }
    if (changed == 0) {
        msg = L"كل العاملين لديهم تسجيلات بالفعل في هذا اليوم.";
        return true;
    }
    return SaveAttendance(db, date, rows, _wtoi(YearOfIso(date).c_str()), err, msg);
}

bool biz::RecordLeave(Db& db, LeaveRec& l, wstring& err, wstring& msg) {
    if (l.empId.empty()) { msg = L"اختر العامل."; return false; }
    if (!IsIsoDate(l.from) || !IsIsoDate(l.to)) { msg = L"تواريخ الإجازة غير صحيحة."; return false; }
    if (l.from > l.to) { msg = L"تاريخ البداية بعد تاريخ النهاية."; return false; }
    // Overlap guard. Adjacent periods are accepted. A leave that came from an
    // attendance row (srcAttId) is an update of that row, so it is exempt.
    if (l.srcAttId.empty()) {
        LeaveRec hit;
        bool hitFound = false;
        if (!FindOverlappingLeave(db, l.empId, l.from, l.to, l.id, hit, hitFound, err)) return false;
        if (hitFound) {
            msg = Fmt(L"مرفوض: الفترة من %s إلى %s متداخلة مع إجازة %s للعامل نفسه من %s إلى %s. "
                      L"عدّل الفترة أو ألغِ الإجازة القديمة أولًا.",
                      DateWithDay(l.from).c_str(), DateWithDay(l.to).c_str(), hit.type.c_str(),
                      DateWithDay(hit.from).c_str(), DateWithDay(hit.to).c_str());
            return false;
        }
    }
    if (YearOfIso(l.from) != YearOfIso(l.to)) {
        msg = L"الإجازة لا تعبر رأس السنة — سجّلها على فترتين.";
        return false;
    }
    if (l.type.empty()) l.type = kLeaveAnnual;
    double days = CountLeaveDays(db, l.empId, l.type, l.from, l.to, err);
    if (days < 0) { msg = L"تعذر حساب أيام الإجازة."; return false; }
    if (days <= 0) { msg = L"عدد أيام الإجازة صفر (كل الأيام راحة أسبوعية)."; return false; }
    int year = _wtoi(YearOfIso(l.from).c_str());
    if (l.type != kLeaveSick) {
        Employee emp;
        bool found = false;
        if (!db.GetEmployee(l.empId, year, emp, found, err)) return false;
        if (!found) { msg = L"العامل غير موجود."; return false; }
        double entitled = (l.type == kLeaveAnnual) ? (double)emp.annualDays : (double)kCasualDaysPerYear;
        double used = 0;
        if (!db.UsedLeaveDays(l.empId, year, l.type, l.id, used, err)) return false;
        if (used + days > entitled) {
            msg = Fmt(L"الرصيد لا يكفي: %s مستخدم من %s والمطلوب %s",
                      Num(used).c_str(), Num(entitled).c_str(), Num(days).c_str());
            return false;
        }
    }
    l.days = days;
    l.year = year;
    l.cancelled = false;
    if (!db.Begin(err)) return false;
    if (!db.InsertLeave(l, err)) { db.Rollback(); return false; }
    if (!SyncLeaveToAttendance(db, l, err)) { db.Rollback(); return false; }
    wstring detail = Fmt(L"%s — %s من %s إلى %s (%s يوم)", l.empName.c_str(), l.type.c_str(),
                         l.from.c_str(), l.to.c_str(), Num(days).c_str());
    if (!db.AddAudit(L"تسجيل إجازة", detail, err)) { db.Rollback(); return false; }
    if (!db.Commit(err)) { db.Rollback(); return false; }
    msg = Fmt(L"تم تسجيل إجازة %s يوم", Num(days).c_str());
    return true;
}

bool biz::CancelLeave(Db& db, const wstring& id, wstring& err, wstring& msg) {
    LeaveRec l;
    bool found = false;
    if (!db.GetLeave(id, l, found, err)) return false;
    if (!found) { msg = L"سجل الإجازة غير موجود."; return false; }
    if (!db.Begin(err)) return false;
    if (!db.SetLeaveCancelled(id, true, err)) { db.Rollback(); return false; }
    if (!ClearAttendanceLinks(db, L"SourceLeaveId", id, err)) { db.Rollback(); return false; }
    if (!l.srcAttId.empty()) {
        if (!ResetAttendanceToDefault(db, l.srcAttId, err)) { db.Rollback(); return false; }
    }
    wstring detail = Fmt(L"%s — %s من %s إلى %s", l.empName.c_str(), l.type.c_str(),
                         l.from.c_str(), l.to.c_str());
    if (!db.AddAudit(L"إلغاء إجازة", detail, err)) { db.Rollback(); return false; }
    if (!db.Commit(err)) { db.Rollback(); return false; }
    msg = L"تم إلغاء الإجازة ورجوع الرصيد.";
    return true;
}

bool biz::RecordPermission(Db& db, PermRec& p, wstring& err, wstring& msg) {
    if (p.empId.empty()) { msg = L"اختر العامل."; return false; }
    if (!IsIsoDate(p.date)) { msg = L"التاريخ غير صحيح."; return false; }
    wstring month = MonthOfIso(p.date);
    int used = 0;
    if (!db.CountPermissions(p.empId, month, L"", used, err)) return false;
    if (used + 1 > kPermissionsPerMonth) {
        msg = Fmt(L"تجاوز حد الأذونات لهذا الشهر (مستخدم %d من %d).", used, kPermissionsPerMonth);
        return false;
    }
    if (!db.Begin(err)) return false;
    if (!db.InsertPermission(p, err)) { db.Rollback(); return false; }
    if (!SyncPermissionToAttendance(db, p, err)) { db.Rollback(); return false; }
    wstring detail = Fmt(L"%s — %s", p.empName.c_str(), p.date.c_str());
    if (!db.AddAudit(L"تسجيل إذن", detail, err)) { db.Rollback(); return false; }
    if (!db.Commit(err)) { db.Rollback(); return false; }
    msg = L"تم تسجيل الإذن.";
    return true;
}

bool biz::CancelPermission(Db& db, const wstring& id, wstring& err, wstring& msg) {
    PermRec p;
    bool found = false;
    if (!db.GetPermission(id, p, found, err)) return false;
    if (!found) { msg = L"سجل الإذن غير موجود."; return false; }
    if (!db.Begin(err)) return false;
    if (!db.SetPermissionCancelled(id, true, err)) { db.Rollback(); return false; }
    if (!ClearAttendanceLinks(db, L"SourcePermissionId", id, err)) { db.Rollback(); return false; }
    if (!p.srcAttId.empty()) {
        if (!ResetAttendanceToDefault(db, p.srcAttId, err)) { db.Rollback(); return false; }
    }
    wstring detail = Fmt(L"%s — %s", p.empName.c_str(), p.date.c_str());
    if (!db.AddAudit(L"إلغاء إذن", detail, err)) { db.Rollback(); return false; }
    if (!db.Commit(err)) { db.Rollback(); return false; }
    msg = L"تم إلغاء الإذن.";
    return true;
}
