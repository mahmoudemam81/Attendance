#pragma once
#include "app.h"
#include "models.h"
#include "db.h"
#include "business.h"
#include "theme.h"

namespace ui {

struct Rect {
    int x, y, w, h;
    Rect() : x(0), y(0), w(0), h(0) {}
    Rect(int X, int Y, int W, int H) : x(X), y(Y), w(W), h(H) {}
    bool Has(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    int right() const { return x + w; }
    int bottom() const { return y + h; }
};

enum { AL_RIGHT = 0, AL_CENTER = 1, AL_LEFT = 2 };
enum { VA_CENTER = 0, VA_TOP = 1 };

enum ScreenId {
    SC_HOME = 0, SC_EMPLOYEES, SC_ATTENDANCE, SC_LEAVES,
    SC_PERMISSIONS, SC_REPORTS, SC_BACKUP, SC_COUNT
};

// widget ids
enum {
    ID_TAB0 = 1000,
    ID_EMP_SEARCH = 1100, ID_EMP_STATUS = 1101,
    ID_EMP_ADD = 1110, ID_EMP_EDIT = 1111, ID_EMP_DELETE = 1112, ID_EMP_STATEMENT = 1113,
    ID_ATT_PREV = 1200, ID_ATT_NEXT = 1201, ID_ATT_TODAY = 1202, ID_ATT_DATE = 1203,
    ID_ATT_SEARCH = 1210, ID_ATT_ALL = 1211, ID_ATT_REST = 1212, ID_ATT_SAVE = 1213,
    ID_LEAVE_ADD = 1300, ID_LEAVE_CANCEL = 1301,
    ID_PERM_ADD = 1400, ID_PERM_CANCEL = 1401, ID_PERM_PREV = 1402, ID_PERM_NEXT = 1403,
    ID_REP_KIND = 1500, ID_REP_FROM = 1501, ID_REP_TO = 1502, ID_REP_EMP = 1503,
    ID_REP_SHOW = 1510, ID_REP_PRINT = 1511, ID_REP_CSV = 1512,
    ID_BK_EXPORT = 1600, ID_BK_RESTORE = 1601,
    ID_HOME_GOTO_ATT = 1700, ID_HOME_GOTO_EMP = 1701, ID_HOME_GOTO_REP = 1702
};

struct Button {
    int id;
    Rect r;
    wstring label;
    int kind;      // 0 primary, 1 secondary, 2 danger, 3 ghost
    bool enabled;
    Button() : id(0), kind(0), enabled(true) {}
};

struct Field {
    int id;
    HWND hwnd;
    Rect r;
    wstring value;
    Field() : id(0), hwnd(nullptr) {}
};

struct Column {
    wstring title;
    int width;
    int align;
    Column() : width(100), align(AL_RIGHT) {}
    Column(const wstring& t, int w, int a) : title(t), width(w), align(a) {}
};

struct Table {
    Rect area;
    vector<Column> cols;
    int headerH, rowH, scroll, hover, sel, rowCount;
    Table() : headerH(38), rowH(34), scroll(0), hover(-1), sel(-1), rowCount(0) {}
    void Set(const Rect& r, const vector<Column>& c, int hh, int rh);
    int RowsVisible() const;
    int ColX(int col) const;
    int ColW(int col) const;
    Rect HeaderRect() const;
    Rect RowRect(int row) const;
    Rect CellRect(int row, int col) const;
    int RowAt(int px, int py) const;
    int ColAt(int px, int py) const;
    void Clamp();
};

struct App {
    HWND hwnd;
    HINSTANCE inst;
    int dpi;
    double scale;
    int width, height;
    int screen;
    Db db;
    wstring dbPath;
    wstring dataFolder;
    wstring statusMsg;
    int year;

    // fonts
    Gdiplus::Font* fBody;
    Gdiplus::Font* fSmall;
    Gdiplus::Font* fBold;
    Gdiplus::Font* fTitle;
    Gdiplus::Font* fNum;
    Gdiplus::Font* fTab;
    Gdiplus::Font* fHuge;

    vector<Button> buttons;
    vector<Field> fields;
    int hotButton;
    Table table;
    bool restHintVisible;

    // screen state
    vector<Employee> employees;
    wstring empSearch;
    int empStatusFilter;
    int empSel;

    vector<AttRow> attRows;
    wstring attDate;
    wstring attSearch;
    int attSel;
    int statPresent, statAbsent, statLeave;
    vector<AttRow> recent;

    vector<LeaveRec> leaves;
    vector<BalanceRow> balances;
    int leaveSel;

    wstring permMonth;
    vector<PermRec> perms;
    vector<PermSummaryRow> permSummary;
    int permSel;

    int repKind;
    wstring repFrom, repTo, repEmpId;
    biz::ReportData report;

    vector<AuditEntry> audit;
    int countEmployees, countAttendance, countLeaves, countPerms;

    App();
};

App& A();

// lifecycle
bool Start(HINSTANCE inst, const wstring& dataFolder, bool showWindow = true);
int  RunMessageLoop();
void Shutdown();
void SaveScreenshots(const wstring& folder);
void RenderScreenToPng(const wstring& path);
bool CaptureWindow(const wstring& path);

// painting / layout
void Paint(HWND hwnd);
void LayoutAll();
void DrawFrame(Gdiplus::Graphics& g);
void DrawContent(Gdiplus::Graphics& g);
void LayoutScreen(int screen);
void LoadReports();
bool ShowInputBox(HWND parent, const wstring& title, wstring& value);
int TabAt(int x, int y);

// screens
void DrawHome(Gdiplus::Graphics& g);
void DrawEmployees(Gdiplus::Graphics& g);
void DrawAttendance(Gdiplus::Graphics& g);
void DrawLeaves(Gdiplus::Graphics& g);
void DrawPermissions(Gdiplus::Graphics& g);
void DrawReports(Gdiplus::Graphics& g);
void DrawBackup(Gdiplus::Graphics& g);

// data
void LoadEmployees();
void LoadAttendance();
void LoadLeaves();
void LoadPermissions();
void LoadHome();
void LoadBackup();
void ReloadCurrent();

// interaction
void OnClick(int x, int y, bool right);
void OnDoubleClick(int x, int y);
void OnMouseMove(int x, int y);
void OnWheel(int delta);
void Navigate(int screen);
void RunCommand(int id);
void SetStatus(const wstring& msg);

// widgets
void ClearWidgets();
void AddButton(int id, const Rect& r, const wstring& label, int kind, bool enabled = true);
void AddField(int id, const Rect& r, const wstring& value, bool password = false);
wstring FieldValue(int id);
void SetFieldValue(int id, const wstring& v);
void SyncFields();
void DestroyFields();

// drawing helpers
int S(int v);
Gdiplus::Color C(int r, int g, int b);
Gdiplus::Color CA(int r, int g, int b, int a);
void FillRound(Gdiplus::Graphics& g, const Rect& r, int radius, const Gdiplus::Color& c);
void StrokeRound(Gdiplus::Graphics& g, const Rect& r, int radius, const Gdiplus::Color& c, float width);
void FillRect(Gdiplus::Graphics& g, const Rect& r, const Gdiplus::Color& c);
void DrawStr(Gdiplus::Graphics& g, const wstring& s, const Rect& r, Gdiplus::Font* f,
             const Gdiplus::Color& c, int align, int valign = VA_CENTER);
void DrawBadge(Gdiplus::Graphics& g, const Rect& cell, const wstring& status);
void DrawTableCard(Gdiplus::Graphics& g, const Table& t);
void DrawEmptyRow(Gdiplus::Graphics& g, const Table& t, const wstring& text);
void DrawButton(Gdiplus::Graphics& g, const Button& b, bool hot);
bool HasArabic(const wstring& s);

// dropdown
void ShowDropdown(const Rect& anchor, const vector<wstring>& items, int current,
                  std::function<void(int)> cb);

// dialogs
struct FormField {
    int id;
    wstring label;
    int type;            // 0 text, 1 dropdown, 2 date, 3 number
    wstring value;
    vector<wstring> items;
    vector<wstring> keys;
    Rect labelRect;
    Rect boxRect;
    HWND hwnd;
    FormField() : id(0), type(0), hwnd(nullptr) {}
};
bool ShowFormDialog(HWND parent, const wstring& title, vector<FormField>& fields, wstring& errMsg);

// actions shared between screens and dialogs
void ActEmployeeAdd();
void ActEmployeeEdit();
void ActEmployeeDelete();
void ActEmployeeStatement();
void ActLeaveAdd();
void ActLeaveCancel();
void ActPermAdd();
void ActPermCancel();
void ActAttendanceSave();
void ActAttendanceAllPresent();
void ActAttendanceWeeklyRest();
void ActReportShow();
void ActReportPrint();
void ActReportCsv();
void ActBackupExport();
void ActBackupRestore();

// misc
bool SaveFileDialog(HWND owner, const wstring& title, const wstring& defaultName,
                    const wchar_t* filter, wstring& outPath);
bool OpenFileDialog(HWND owner, const wstring& title, const wchar_t* filter, wstring& outPath);
void InfoBox(const wstring& text);
void ErrorBox(const wstring& text);
bool AskBox(const wstring& text);

}  // namespace ui
