#include "ui.h"

using namespace ui;

static void SeedDemoData() {
    App& a = A();
    wstring err;
    vector<Employee> existing;
    a.db.LoadEmployees(a.year, existing, err);
    if (!existing.empty()) return;
    struct Demo { const wchar_t* no; const wchar_t* name; const wchar_t* job; const wchar_t* grade; int annual; };
    Demo demo[] = {
        { L"1001", L"محمد إبراهيم السيد", L"مهندس شبكات", L"الثانية", 21 },
        { L"1002", L"أحمد سامي عبد الله", L"فني كهرباء", L"الثالثة", 21 },
        { L"1003", L"مصطفى كامل حسن", L"مراقب أمن", L"الرابعة", 18 },
        { L"1004", L"كريم فؤاد محمود", L"محاسب", L"الثانية", 21 },
        { L"1005", L"ياسمين عادل رشاد", L"سكرتير تنفيذي", L"الثالثة", 21 },
        { L"1006", L"عمرو طارق زكي", L"مهندس صيانة", L"الأولى", 24 },
    };
    for (int i = 0; i < 6; i++) {
        Employee e;
        e.no = demo[i].no;
        e.name = demo[i].name;
        e.job = demo[i].job;
        e.grade = demo[i].grade;
        e.status = kSvcActive;
        e.annualDays = demo[i].annual;
        a.db.InsertEmployee(e, a.year, err);
    }
    a.db.LoadEmployees(a.year, existing, err);
    for (size_t i = 0; i < existing.size() && i < 6; i++) {
        wstring id = NewId();
        wstring status = kAttPresent;
        wstring leaveType;
        wstring note;
        if (i == 1) { status = kAttAbsent; note = L"بدون إخطار"; }
        if (i == 2) { status = kAttLeave; leaveType = kLeaveAnnual; note = L"إجازة سنوية"; }
        if (i == 3) { status = kAttPermission; note = L"إذن ساعتين"; }
        if (i == 4) { status = kAttMission; note = L"مأمورية خارجية"; }
        a.db.InsertAttendance(id, existing[i].id, TodayIso(), status, leaveType, note, false, err);
    }
    // one leave and one permission so the logs have rows in the diagnostic shots
    if (existing.size() > 2) {
        LeaveRec lv;
        lv.empId = existing[2].id;
        lv.empName = existing[2].name;
        lv.type = kLeaveAnnual;
        lv.from = AddDaysIso(TodayIso(), -2);
        lv.to = AddDaysIso(TodayIso(), 2);
        lv.note = L"إجازة سنوية";
        wstring lerr, lmsg;
        biz::RecordLeave(a.db, lv, lerr, lmsg);
    }
    if (existing.size() > 3) {
        PermRec pm;
        pm.empId = existing[3].id;
        pm.empName = existing[3].name;
        pm.date = TodayIso();
        pm.note = L"إذن ساعتين";
        wstring perr, pmsg;
        biz::RecordPermission(a.db, pm, perr, pmsg);
        PermRec pm2;
        pm2.empId = existing[3].id;
        pm2.empName = existing[3].name;
        pm2.date = AddDaysIso(TodayIso(), -1);
        pm2.note = L"إذن ساعة";
        biz::RecordPermission(a.db, pm2, perr, pmsg);
    }
    a.db.AddAudit(L"تهيئة بيانات تجريبية", L"تشغيل وضع لقطات الشاشة", err);
}

static void RunScreenshots(const wstring& folder) {
    App& a = A();
    SeedDemoData();
    a.empSearch.clear();
    a.attSearch.clear();
    a.repKind = 0;
    a.repFrom = Fmt(L"%04d-01-01", a.year);
    a.repTo = TodayIso();
    SaveScreenshots(folder);
    // one more shot of the daily sheet at a date that is not today, so the build proves
    // the date field, its weekday label and the header date all follow the selection
    wstring other = AddDaysIso(TodayIso(), -4);
    while (IsWeekendIso(other)) other = AddDaysIso(other, -1);
    a.attDate = other;
    Navigate(SC_ATTENDANCE);
    LoadAttendance();
    LayoutScreen(SC_ATTENDANCE);
    RenderScreenToPng(JoinPath(folder, L"screen-3-date.png"));
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, LPWSTR lpCmdLine, int nCmdShow) {
    (void)hPrev; (void)lpCmdLine; (void)nCmdShow;
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"AttendanceNativeWin32_SingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr, L"التطبيق مفتوح بالفعل.", L"إدارة الحضور", MB_OK | MB_ICONINFORMATION);
        return 0;
    }

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    wstring shotFolder;
    wstring themeName;
    wstring windowShotPath;
    wstring attDateArg;
    bool shotMode = false;
    for (int i = 1; i < argc; i++) {
        if (lstrcmpiW(argv[i], L"--screenshots") == 0 && i + 1 < argc) {
            shotMode = true;
            shotFolder = argv[i + 1];
            i++;
        } else if (lstrcmpiW(argv[i], L"--windowshot") == 0 && i + 1 < argc) {
            windowShotPath = argv[i + 1];
            i++;
        } else if (lstrcmpiW(argv[i], L"--theme") == 0 && i + 1 < argc) {
            themeName = argv[i + 1];
            i++;
        } else if (lstrcmpiW(argv[i], L"--attdate") == 0 && i + 1 < argc) {
            attDateArg = argv[i + 1];
            i++;
        }
    }

    int themeIndex = ATT_THEME_DEFAULT;
    if (!themeName.empty()) {
        int found = ThemeIndexFromName(themeName);
        if (found >= 0) themeIndex = found;
    }
    ApplyTheme(themeIndex);

    App& a = A();
    wstring folder = ExeFolder();
    wstring dataFolder = JoinPath(folder, L"data");
    if (!EnsureFolder(dataFolder)) {
        MessageBoxW(nullptr, L"تعذر إنشاء مجلد البيانات data بجوار البرنامج.\nتأكد أن المجلد قابل للكتابة.",
                    L"إدارة الحضور", MB_OK | MB_ICONERROR);
        return 1;
    }
    a.dbPath = JoinPath(dataFolder, L"attendance.db");
    wstring err;
    wstring openNotice;
    if (!a.db.Open(a.dbPath, err, openNotice)) {
        MessageBoxW(nullptr, (L"تعذر فتح قاعدة البيانات:\n" + err).c_str(), L"إدارة الحضور", MB_OK | MB_ICONERROR);
        return 1;
    }

    if (!Start(hInst, dataFolder, !shotMode)) {
        MessageBoxW(nullptr, L"تعذر بدء الواجهة.", L"إدارة الحضور", MB_OK | MB_ICONERROR);
        return 1;
    }

    if (!openNotice.empty() && !shotMode && windowShotPath.empty()) {
        MessageBoxW(a.hwnd, openNotice.c_str(), L"إدارة الحضور", MB_OK | MB_ICONINFORMATION);
    }

    if (!attDateArg.empty() && IsIsoDate(attDateArg)) {
        a.attDate = attDateArg;
        Navigate(SC_ATTENDANCE);
        LoadAttendance();
        LayoutScreen(SC_ATTENDANCE);
        InvalidateRect(a.hwnd, nullptr, FALSE);
    }

    int rc = 0;
    if (!windowShotPath.empty()) {
        DWORD until = GetTickCount() + 700;
        MSG m;
        while (GetTickCount() < until) {
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
            Sleep(20);
        }
        CaptureWindow(windowShotPath);
    } else if (shotMode) {
        RunScreenshots(shotFolder);
    } else {
        rc = RunMessageLoop();
    }
    Shutdown();
    if (mutex) CloseHandle(mutex);
    return rc;
}
