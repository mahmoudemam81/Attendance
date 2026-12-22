#include "ui.h"
#include "resource.h"

using namespace Gdiplus;

namespace ui {

// ---------------- palette (all values come from theme.h) ----------------

const Theme* T = &kThemeHighContrast;
Color kBg, kCard, kText, kMuted, kPrimary, kPrimaryHover, kBorder, kFieldBorder;
Color kRowSep, kHover, kSel, kAltRow, kHeaderBg, kHeaderText, kHeaderSub;
Color kTableHeadBg, kTableHeadText, kStatusText, kDisabledBg, kDisabledText;
Color kGreen, kRed, kHintBg, kHintText, kGhostHover, kDangerSoftBg, kDangerSoftBorder;

void ApplyTheme(int index) {
    if (index < 0 || index >= kThemeCount) index = ATT_THEME_DEFAULT;
    T = kThemes[index];
    kBg = T->bg; kCard = T->card; kText = T->text; kMuted = T->muted;
    kPrimary = T->primary; kPrimaryHover = T->primaryHover; kBorder = T->border;
    kFieldBorder = T->fieldBorder; kRowSep = T->rowSep; kHover = T->hover;
    kSel = T->sel; kAltRow = T->altRow; kHeaderBg = T->headerBg;
    kHeaderText = T->headerText; kHeaderSub = T->headerSub;
    kTableHeadBg = T->tableHeadBg; kTableHeadText = T->tableHeadText;
    kStatusText = T->statusText; kDisabledBg = T->disabledBg;
    kDisabledText = T->disabledText; kGreen = T->green; kRed = T->red;
    kHintBg = T->hintBg; kHintText = T->hintText; kGhostHover = T->ghostHover;
    kDangerSoftBg = T->dangerSoftBg; kDangerSoftBorder = T->dangerSoftBorder;
}

int ThemeIndexFromName(const wstring& name) {
    for (int i = 0; i < kThemeCount; i++) {
        if (EqualsNoCase(name, kThemes[i]->id) || EqualsNoCase(name, kThemes[i]->label)) return i;
    }
    return -1;
}

wstring ThemeName(int index) {
    if (index < 0 || index >= kThemeCount) return wstring();
    return wstring(kThemes[index]->id);
}

static App* g_app = nullptr;
static Rect g_tabRects[7];
static int g_headerH, g_tabsH, g_statusH;
static ULONG_PTR g_gdiplusToken = 0;
static HFONT g_uiFont = nullptr;

App::App()
    : hwnd(nullptr), inst(nullptr), dpi(96), scale(1.0), width(1280), height(820),
      screen(SC_HOME), year(2026), fBody(nullptr), fSmall(nullptr), fBold(nullptr),
      fTitle(nullptr), fNum(nullptr), fTab(nullptr), fHuge(nullptr), hotButton(-1),
      restHintVisible(false), empStatusFilter(0), empSel(-1), attSel(-1),
      statPresent(0), statAbsent(0), statLeave(0), leaveSel(-1), permSel(-1),
      repKind(0), countEmployees(0), countAttendance(0), countLeaves(0), countPerms(0) {}

App& A() {
    static App inst;
    return inst;
}

int S(int v) { return (int)(v * A().scale + 0.5); }
Color C(int r, int g, int b) { return Color(255, (BYTE)r, (BYTE)g, (BYTE)b); }
Color CA(int r, int g, int b, int a) { return Color((BYTE)a, (BYTE)r, (BYTE)g, (BYTE)b); }

bool HasArabic(const wstring& s) {
    for (size_t i = 0; i < s.size(); i++) {
        wchar_t c = s[i];
        if ((c >= 0x0600 && c <= 0x06FF) || (c >= 0x0750 && c <= 0x077F) || (c >= 0xFB50 && c <= 0xFEFF)) return true;
    }
    return false;
}

// ---------------- table ----------------
void Table::Set(const Rect& r, const vector<Column>& c, int hh, int rh) {
    area = r; cols = c; headerH = hh; rowH = rh;
}
int Table::RowsVisible() const {
    int body = area.h - headerH;
    if (rowH <= 0) return 0;
    int n = body / rowH;
    return n < 0 ? 0 : n;
}
int Table::ColW(int col) const {
    if (col < 0 || col >= (int)cols.size()) return 0;
    return S(cols[col].width);
}
int Table::ColX(int col) const {
    int x = area.right();
    for (int i = 0; i < col; i++) x -= ColW(i);
    return x - ColW(col);
}
Rect Table::HeaderRect() const { return Rect(area.x, area.y, area.w, headerH); }
Rect Table::RowRect(int row) const {
    int y = area.y + headerH + (row - scroll) * rowH;
    return Rect(area.x, y, area.w, rowH);
}
Rect Table::CellRect(int row, int col) const {
    Rect rr = RowRect(row);
    return Rect(ColX(col), rr.y, ColW(col), rr.h);
}
int Table::RowAt(int px, int py) const {
    if (!area.Has(px, py)) return -1;
    if (py < area.y + headerH) return -1;
    int idx = scroll + (py - area.y - headerH) / rowH;
    if (idx < 0 || idx >= rowCount) return -1;
    return idx;
}
int Table::ColAt(int px, int py) const {
    if (!area.Has(px, py)) return -1;
    for (int i = 0; i < (int)cols.size(); i++) {
        if (px >= ColX(i) && px < ColX(i) + ColW(i)) return i;
    }
    return -1;
}
void Table::Clamp() {
    if (scroll < 0) scroll = 0;
    int vis = RowsVisible();
    int maxScroll = rowCount - vis;
    if (maxScroll < 0) maxScroll = 0;
    if (scroll > maxScroll) scroll = maxScroll;
}

// ---------------- drawing ----------------
void FillRect(Graphics& g, const Rect& r, const Color& c) {
    SolidBrush b(c);
    g.FillRectangle(&b, r.x, r.y, r.w, r.h);
}

static void BuildRoundPath(GraphicsPath& p, const Rect& r, int radius) {
    int d = radius * 2;
    if (d > r.w) d = r.w;
    if (d > r.h) d = r.h;
    if (d < 2) { p.AddRectangle(RectF((REAL)r.x, (REAL)r.y, (REAL)r.w, (REAL)r.h)); return; }
    p.AddArc(r.x, r.y, d, d, 180, 90);
    p.AddArc(r.x + r.w - d, r.y, d, d, 270, 90);
    p.AddArc(r.x + r.w - d, r.y + r.h - d, d, d, 0, 90);
    p.AddArc(r.x, r.y + r.h - d, d, d, 90, 90);
    p.CloseFigure();
}

void FillRound(Graphics& g, const Rect& r, int radius, const Color& c) {
    GraphicsPath p(FillModeAlternate);
    BuildRoundPath(p, r, radius);
    SolidBrush b(c);
    g.FillPath(&b, &p);
}

void StrokeRound(Graphics& g, const Rect& r, int radius, const Color& c, float width) {
    GraphicsPath p(FillModeAlternate);
    BuildRoundPath(p, r, radius);
    Pen pen(c, width);
    g.DrawPath(&pen, &p);
}

void DrawStr(Graphics& g, const wstring& s, const Rect& r, Font* f, const Color& c,
             int align, int valign) {
    if (!f || s.empty()) return;
    StringFormat sf;
    sf.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsNoClip);
    if (HasArabic(s)) sf.SetFormatFlags(sf.GetFormatFlags() | StringFormatFlagsDirectionRightToLeft);
    sf.SetTrimming(StringTrimmingEllipsisCharacter);
    sf.SetLineAlignment(valign == VA_TOP ? StringAlignmentNear : StringAlignmentCenter);
    switch (align) {
    case AL_RIGHT: sf.SetAlignment(StringAlignmentNear); break;
    case AL_LEFT: sf.SetAlignment(StringAlignmentFar); break;
    default: sf.SetAlignment(StringAlignmentCenter); break;
    }
    SolidBrush b(c);
    RectF rf((REAL)r.x, (REAL)r.y, (REAL)r.w, (REAL)r.h);
    g.DrawString(s.c_str(), (INT)s.size(), f, rf, &sf, &b);
}

static void BadgeColors(const wstring& status, Color& bg, Color& fg) {
    if (status == kAttPresent) { bg = T->bPresentBg; fg = T->bPresentFg; }
    else if (status == kAttAbsent) { bg = T->bAbsentBg; fg = T->bAbsentFg; }
    else if (status == kAttLeave) { bg = T->bLeaveBg; fg = T->bLeaveFg; }
    else if (status == kAttPermission) { bg = T->bPermBg; fg = T->bPermFg; }
    else if (status == kAttMission) { bg = T->bMissionBg; fg = T->bMissionFg; }
    else if (status == kAttHoliday) { bg = T->bHolidayBg; fg = T->bHolidayFg; }
    else { bg = T->bDefaultBg; fg = T->bDefaultFg; }
}

void DrawBadge(Graphics& g, const Rect& cell, const wstring& status) {
    if (status.empty()) return;
    Color bg, fg;
    BadgeColors(status, bg, fg);
    int h = S(24);
    int w = S(84);
    if (w > cell.w - S(8)) w = cell.w - S(8);
    int x = cell.x + cell.w - w - S(10);
    int y = cell.y + (cell.h - h) / 2;
    Rect pill(x, y, w, h);
    FillRound(g, pill, h / 2, bg);
    DrawStr(g, status, Rect(pill.x, pill.y, pill.w, pill.h), A().fSmall, fg, AL_CENTER);
}

void DrawTableCard(Graphics& g, const Table& t) {
    FillRound(g, t.area, S(10), kCard);
    Rect head = t.HeaderRect();
    GraphicsPath hp;
    SolidBrush hb(kTableHeadBg);
    Rect headInner(t.area.x, t.area.y, t.area.w, t.headerH + S(8));
    FillRound(g, headInner, S(10), kTableHeadBg);
    FillRect(g, Rect(t.area.x, t.area.y + t.headerH - S(1), t.area.w, S(1)), kBorder);
    for (size_t i = 0; i < t.cols.size(); i++) {
        Rect c(t.ColX((int)i), head.y, t.ColW((int)i), head.h);
        DrawStr(g, t.cols[i].title, Rect(c.x + S(10), c.y, c.w - S(20), c.h), A().fSmall, kTableHeadText,
                t.cols[i].align);
    }
}

void DrawEmptyRow(Graphics& g, const Table& t, const wstring& text) {
    Rect r(t.area.x, t.area.y + t.headerH, t.area.w, t.rowH * 2);
    DrawStr(g, text, r, A().fBody, kMuted, AL_CENTER);
}

int TabAt(int x, int y) {
    for (int i = 0; i < SC_COUNT; i++) if (g_tabRects[i].Has(x, y)) return i;
    return -1;
}

void DrawButton(Graphics& g, const Button& b, bool hot) {
    if (b.kind == 4) return;
    Color fill, text, border;
    if (b.kind == 0) {
        fill = b.enabled ? (hot ? kPrimaryHover : kPrimary) : kDisabledBg;
        text = C(0xFF, 0xFF, 0xFF);
        border = fill;
    } else if (b.kind == 2) {
        fill = hot ? kDangerSoftBg : kCard;
        text = b.enabled ? kRed : kDisabledText;
        border = kDangerSoftBorder;
    } else if (b.kind == 3) {
        fill = hot ? kGhostHover : kCard;
        text = b.enabled ? kPrimary : kDisabledText;
        border = kBorder;
    } else {
        fill = hot ? kHover : kCard;
        text = b.enabled ? kText : kDisabledText;
        border = kBorder;
    }
    FillRound(g, b.r, S(8), fill);
    StrokeRound(g, b.r, S(8), border, 1.0f);
    DrawStr(g, b.label, b.r, A().fBold, text, AL_CENTER);
}

// ---------------- widget management ----------------
void ClearWidgets() {
    App& a = A();
    a.buttons.clear();
    DestroyFields();
    a.hotButton = -1;
}

void DestroyFields() {
    App& a = A();
    for (size_t i = 0; i < a.fields.size(); i++) {
        if (a.fields[i].hwnd) DestroyWindow(a.fields[i].hwnd);
    }
    a.fields.clear();
}

void AddButton(int id, const Rect& r, const wstring& label, int kind, bool enabled) {
    App& a = A();
    Button b;
    b.id = id; b.r = r; b.label = label; b.kind = kind; b.enabled = enabled;
    a.buttons.push_back(b);
}

void AddField(int id, const Rect& r, const wstring& value, bool password) {
    App& a = A();
    for (size_t i = 0; i < a.fields.size(); i++) {
        if (a.fields[i].id == id) {
            a.fields[i].r = r;
            MoveWindow(a.fields[i].hwnd, r.x, r.y, r.w, r.h, TRUE);
            return;
        }
    }
    DWORD style = WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_RIGHT;
    if (password) style |= ES_PASSWORD;
    HWND h = CreateWindowExW(WS_EX_RTLREADING | WS_EX_NOPARENTNOTIFY, L"EDIT", value.c_str(),
                             style, r.x, r.y, r.w, r.h, a.hwnd, (HMENU)(INT_PTR)id, a.inst, nullptr);
    if (!h) return;
    if (g_uiFont) SendMessageW(h, WM_SETFONT, (WPARAM)g_uiFont, TRUE);
    SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(S(6), S(6)));
    Field f;
    f.id = id; f.hwnd = h; f.r = r; f.value = value;
    a.fields.push_back(f);
}

wstring FieldValue(int id) {
    App& a = A();
    for (size_t i = 0; i < a.fields.size(); i++) {
        if (a.fields[i].id == id) {
            wchar_t buf[1024];
            buf[0] = 0;
            GetWindowTextW(a.fields[i].hwnd, buf, 1023);
            return wstring(buf);
        }
    }
    return wstring();
}

void SetFieldValue(int id, const wstring& v) {
    App& a = A();
    for (size_t i = 0; i < a.fields.size(); i++) {
        if (a.fields[i].id == id) {
            SetWindowTextW(a.fields[i].hwnd, v.c_str());
            a.fields[i].value = v;
            return;
        }
    }
}

// ---------------- frame ----------------
static const wchar_t* kTabTitles[SC_COUNT] = {
    L"الرئيسية", L"ملفات العاملين", L"الحضور اليومي", L"الإجازات والأرصدة",
    L"الأذونات", L"التقارير", L"النسخ الاحتياطي"
};
static const int kTabWidths[SC_COUNT] = { 92, 118, 112, 128, 92, 88, 120 };


static void ComputeFrame() {
    App& a = A();
    g_headerH = S(64);
    g_tabsH = S(46);
    g_statusH = S(28);
    int x = a.width - S(20);
    for (int i = 0; i < SC_COUNT; i++) {
        int w = S(kTabWidths[i]);
        x -= w;
        g_tabRects[i] = Rect(x, g_headerH, w, g_tabsH);
    }
}

void DrawFrame(Graphics& g) {
    App& a = A();
    ComputeFrame();
    FillRect(g, Rect(0, 0, a.width, a.height), kBg);
    // header
    FillRect(g, Rect(0, 0, a.width, g_headerH), kHeaderBg);
    FillRect(g, Rect(0, g_headerH - S(1), a.width, S(1)), kBorder);
    int pad = S(20);
    // right side: title
    Rect titleR(a.width - pad - S(420), S(10), S(420), S(26));
    DrawStr(g, L"إدارة الحضور", titleR, a.fTitle, kHeaderText, AL_RIGHT);
    Rect subR(a.width - pad - S(420), S(34), S(420), S(20));
    DrawStr(g, L"نظام تسجيل حضور العاملين — نسخة سطح المكتب", subR, a.fSmall, kHeaderSub, AL_RIGHT);
    // left side: the date in context — the selected attendance date on that screen,
    // today everywhere else
    wstring headerDate = (a.screen == SC_ATTENDANCE && IsIsoDate(a.attDate)) ? a.attDate : TodayIso();
    Rect dateR(pad, S(16), S(320), S(18));
    DrawStr(g, ArabicLongDate(headerDate), dateR, a.fBold, kHeaderText, AL_LEFT);
    Rect dateSub(pad, S(34), S(320), S(18));
    DrawStr(g, DateWithDay(headerDate), dateSub, a.fSmall, kHeaderSub, AL_LEFT);

    // tabs
    FillRect(g, Rect(0, g_headerH, a.width, g_tabsH), kCard);
    FillRect(g, Rect(0, g_headerH + g_tabsH - S(1), a.width, S(1)), kBorder);
    for (int i = 0; i < SC_COUNT; i++) {
        bool active = (a.screen == i);
        Rect r = g_tabRects[i];
        DrawStr(g, kTabTitles[i], r, a.fTab, active ? kPrimary : kMuted, AL_CENTER);
        if (active) FillRect(g, Rect(r.x + S(14), r.bottom() - S(3), r.w - S(28), S(3)), kPrimary);
    }

    // status bar
    FillRect(g, Rect(0, a.height - g_statusH, a.width, g_statusH), kCard);
    FillRect(g, Rect(0, a.height - g_statusH, a.width, S(1)), kBorder);
    wstring status = a.statusMsg.empty() ? (L"قاعدة البيانات: " + a.dbPath) : a.statusMsg;
    DrawStr(g, status, Rect(pad, a.height - g_statusH, a.width - pad * 2, g_statusH), a.fSmall,
            kMuted, AL_RIGHT);
    DrawStr(g, L"Attendance · native Win32", Rect(pad, a.height - g_statusH, S(260), g_statusH),
            a.fSmall, kStatusText, AL_LEFT);
}

void DrawContent(Graphics& g) {
    App& a = A();
    int top = g_headerH + g_tabsH;
    int bottom = a.height - g_statusH;
    GraphicsState st = g.Save();
    g.SetClip(Gdiplus::Rect(0, top, a.width, bottom - top));
    switch (a.screen) {
    case SC_HOME: DrawHome(g); break;
    case SC_EMPLOYEES: DrawEmployees(g); break;
    case SC_ATTENDANCE: DrawAttendance(g); break;
    case SC_LEAVES: DrawLeaves(g); break;
    case SC_PERMISSIONS: DrawPermissions(g); break;
    case SC_REPORTS: DrawReports(g); break;
    case SC_BACKUP: DrawBackup(g); break;
    default: break;
    }
    g.Restore(st);
    for (size_t i = 0; i < a.buttons.size(); i++) {
        if (a.buttons[i].kind == 4) continue;
        DrawButton(g, a.buttons[i], a.buttons[i].id == a.hotButton);
    }
}

void Paint(HWND hwnd) {
    App& a = A();
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) { EndPaint(hwnd, &ps); return; }
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(memDC, bmp);
    {
        Graphics g(memDC);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        a.width = w;
        a.height = h;
        DrawFrame(g);
        DrawContent(g);
    }
    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, old);
    DeleteObject(bmp);
    DeleteDC(memDC);
    EndPaint(hwnd, &ps);
}

// ---------------- message loop / window ----------------
static void CreateFonts() {
    App& a = A();
    float base = 9.0f * (float)a.scale;
    a.fBody = new Font(L"Tahoma", base, FontStyleRegular, UnitPoint);
    a.fSmall = new Font(L"Tahoma", base * 0.9f, FontStyleRegular, UnitPoint);
    a.fBold = new Font(L"Tahoma", base, FontStyleBold, UnitPoint);
    a.fTab = new Font(L"Tahoma", base, FontStyleBold, UnitPoint);
    a.fTitle = new Font(L"Tahoma", base * 1.55f, FontStyleBold, UnitPoint);
    a.fNum = new Font(L"Tahoma", base * 1.7f, FontStyleBold, UnitPoint);
    a.fHuge = new Font(L"Tahoma", base * 2.0f, FontStyleBold, UnitPoint);
    LOGFONTW lf;
    ZeroMemory(&lf, sizeof(lf));
    lf.lfHeight = -(LONG)(base * a.dpi / 72.0);
    lf.lfWeight = FW_NORMAL;
    lstrcpyW(lf.lfFaceName, L"Tahoma");
    g_uiFont = CreateFontIndirectW(&lf);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

bool Start(HINSTANCE inst, const wstring& dataFolder, bool showWindow) {
    App& a = A();
    a.inst = inst;
    a.dataFolder = dataFolder;

    GdiplusStartupInput gsi;
    if (GdiplusStartup(&g_gdiplusToken, &gsi, nullptr) != Ok) return false;

    HDC screen = GetDC(nullptr);
    a.dpi = GetDeviceCaps(screen, LOGPIXELSY);
    ReleaseDC(nullptr, screen);
    if (a.dpi <= 0) a.dpi = 96;
    a.scale = (double)a.dpi / 96.0;
    CreateFonts();

    SYSTEMTIME st;
    GetLocalTime(&st);
    a.year = st.wYear;
    a.attDate = TodayIso();
    a.permMonth = TodayIso().substr(0, 7);
    a.repFrom = Fmt(L"%04d-01-01", a.year);
    a.repTo = TodayIso();
    a.repKind = 0;

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON, S(32), S(32), LR_DEFAULTCOLOR);
    wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON, S(16), S(16), LR_DEFAULTCOLOR);
    wc.lpszClassName = L"AttendanceNativeMain";
    if (!RegisterClassExW(&wc)) return false;

    int w = S(1280), h = S(820);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    if (w > sw - S(40)) w = sw - S(40);
    if (h > sh - S(60)) h = sh - S(60);
    if (w < S(900)) w = S(900);
    if (h < S(620)) h = S(620);

    a.hwnd = CreateWindowExW(0, L"AttendanceNativeMain", L"إدارة الحضور — Attendance",
                             WS_OVERLAPPEDWINDOW, (sw - w) / 2, (sh - h) / 2, w, h,
                             nullptr, nullptr, inst, nullptr);
    if (!a.hwnd) return false;
    if (showWindow) { ShowWindow(a.hwnd, SW_SHOW); UpdateWindow(a.hwnd); }
    return true;
}

int RunMessageLoop() {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}

void Shutdown() {
    DestroyFields();
    App& a = A();
    delete a.fBody; delete a.fSmall; delete a.fBold; delete a.fTitle;
    delete a.fNum; delete a.fTab; delete a.fHuge;
    a.fBody = a.fSmall = a.fBold = a.fTitle = a.fNum = a.fTab = a.fHuge = nullptr;
    if (g_uiFont) { DeleteObject(g_uiFont); g_uiFont = nullptr; }
    a.db.Close();
    if (g_gdiplusToken) { GdiplusShutdown(g_gdiplusToken); g_gdiplusToken = 0; }
}

static int GetEncoderClsid(const WCHAR* format, CLSID* pClsid);

// ---------------- window capture (proves the title bar icon) ----------------
bool CaptureWindow(const wstring& path) {
    App& a = A();
    if (!a.hwnd) return false;
    RECT rc;
    GetWindowRect(a.hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return false;
    HDC hdc = GetWindowDC(a.hwnd);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    BOOL ok = PrintWindow(a.hwnd, mem, 2);   // 2 = PW_RENDERFULLCONTENT (child fields too)
    if (!ok) ok = PrintWindow(a.hwnd, mem, 0);
    SelectObject(mem, old);
    Bitmap* gbmp = Bitmap::FromHBITMAP(bmp, nullptr);
    CLSID pngClsid;
    bool saved = false;
    if (gbmp && GetEncoderClsid(L"image/png", &pngClsid) >= 0) {
        saved = (gbmp->Save(path.c_str(), &pngClsid, nullptr) == Ok);
    }
    delete gbmp;
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(a.hwnd, hdc);
    return ok && saved;
}

// ---------------- screenshots (used by CI smoke test) ----------------
static int GetEncoderClsid(const WCHAR* format, CLSID* pClsid) {
    UINT num = 0, size = 0;
    GetImageEncodersSize(&num, &size);
    if (size == 0) return -1;
    ImageCodecInfo* pInfo = (ImageCodecInfo*)malloc(size);
    if (!pInfo) return -1;
    GetImageEncoders(num, size, pInfo);
    int res = -1;
    for (UINT i = 0; i < num; i++) {
        if (wcscmp(pInfo[i].MimeType, format) == 0) { *pClsid = pInfo[i].Clsid; res = (int)i; break; }
    }
    free(pInfo);
    return res;
}

// Render whatever screen is current into a PNG at the reference size.
void RenderScreenToPng(const wstring& path) {
    App& a = A();
    CLSID pngClsid;
    if (GetEncoderClsid(L"image/png", &pngClsid) < 0) return;
    int w = S(1280), h = S(820);
    a.width = w;
    a.height = h;
    Bitmap bmp(w, h, PixelFormat32bppARGB);
    {
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        DrawFrame(g);
        DrawContent(g);
    }
    bmp.Save(path.c_str(), &pngClsid, nullptr);
}

void SaveScreenshots(const wstring& folder) {
    App& a = A();
    EnsureFolder(folder);
    for (int i = 0; i < SC_COUNT; i++) {
        Navigate(i);
        // select the first log row so the diagnostic shot shows the selection
        if (i == SC_LEAVES && a.leaveSel < 0 && !a.leaves.empty()) {
            a.leaveSel = 0;
            LayoutScreen(SC_LEAVES);
        }
        if (i == SC_PERMISSIONS && a.permSel < 0 && !a.perms.empty()) {
            a.permSel = 0;
            LayoutScreen(SC_PERMISSIONS);
        }
        RenderScreenToPng(JoinPath(folder, Fmt(L"screen-%d.png", i + 1)));
    }
}

// ---------------- navigation / commands ----------------
void SetStatus(const wstring& msg) {
    A().statusMsg = msg;
    InvalidateRect(A().hwnd, nullptr, FALSE);
}

void Navigate(int screen) {
    App& a = A();
    a.screen = screen;
    a.statusMsg.clear();
    ClearWidgets();
    ReloadCurrent();
    LayoutScreen(screen);
    if (a.hwnd) InvalidateRect(a.hwnd, nullptr, FALSE);
}

void ReloadCurrent() {
    App& a = A();
    switch (a.screen) {
    case SC_HOME: LoadHome(); break;
    case SC_EMPLOYEES: LoadEmployees(); break;
    case SC_ATTENDANCE: LoadAttendance(); break;
    case SC_LEAVES: LoadLeaves(); break;
    case SC_PERMISSIONS: LoadPermissions(); break;
    case SC_REPORTS: LoadReports(); break;
    case SC_BACKUP: LoadBackup(); break;
    default: break;
    }
}

// ---------------- file dialogs / message boxes ----------------
bool SaveFileDialog(HWND owner, const wstring& title, const wstring& defaultName,
                    const wchar_t* filter, wstring& outPath) {
    wchar_t buf[MAX_PATH * 2];
    lstrcpynW(buf, defaultName.c_str(), MAX_PATH * 2);
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrTitle = title.c_str();
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrDefExt = L"";
    if (!GetSaveFileNameW(&ofn)) return false;
    outPath = buf;
    return true;
}

bool OpenFileDialog(HWND owner, const wstring& title, const wchar_t* filter, wstring& outPath) {
    wchar_t buf[MAX_PATH * 2];
    buf[0] = 0;
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrTitle = title.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return false;
    outPath = buf;
    return true;
}

void InfoBox(const wstring& text) {
    MessageBoxW(A().hwnd, text.c_str(), L"إدارة الحضور", MB_OK | MB_ICONINFORMATION);
}

void ErrorBox(const wstring& text) {
    MessageBoxW(A().hwnd, text.c_str(), L"إدارة الحضور", MB_OK | MB_ICONERROR);
}

bool AskBox(const wstring& text) {
    return MessageBoxW(A().hwnd, text.c_str(), L"تأكيد", MB_YESNO | MB_ICONQUESTION) == IDYES;
}

// ---------------- window procedure ----------------
// The native EDIT controls must follow the theme: without this they are painted
// with the default white system colours inside the dark window.
static COLORREF ToColorRef(const Color& c) { return RGB(c.GetR(), c.GetG(), c.GetB()); }

static HBRUSH FieldBrush() {
    static HBRUSH brush = nullptr;
    static COLORREF made = 0xFFFFFFFF;
    COLORREF want = ToColorRef(kCard);
    if (!brush || made != want) {
        if (brush) DeleteObject(brush);
        brush = CreateSolidBrush(want);
        made = want;
    }
    return brush;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    App& a = A();
    switch (msg) {
    case WM_CREATE: {
        a.hwnd = hwnd;
        HICON icoBig = (HICON)LoadImageW(a.inst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON, S(32), S(32), LR_DEFAULTCOLOR);
        HICON icoSmall = (HICON)LoadImageW(a.inst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON, S(16), S(16), LR_DEFAULTCOLOR);
        if (icoBig) SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)icoBig);
        if (icoSmall) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)icoSmall);
        Navigate(SC_HOME);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        SetTextColor(hdc, ToColorRef(kText));
        SetBkColor(hdc, ToColorRef(kCard));
        return (LRESULT)FieldBrush();
    }
    case WM_PAINT:
        Paint(hwnd);
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            a.width = LOWORD(lp);
            a.height = HIWORD(lp);
            LayoutScreen(a.screen);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mmi = (MINMAXINFO*)lp;
        mmi->ptMinTrackSize.x = S(980);
        mmi->ptMinTrackSize.y = S(680);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        TRACKMOUSEEVENT tme;
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd;
        TrackMouseEvent(&tme);
        OnMouseMove(x, y);
        return 0;
    }
    case WM_MOUSELEAVE:
        OnMouseMove(-1, -1);
        return 0;
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        OnClick(x, y, false);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        OnDoubleClick(x, y);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        OnWheel(GET_WHEEL_DELTA_WPARAM(wp));
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (code == EN_CHANGE) {
            // keep stored value in sync
            wstring v = FieldValue(id);
            for (size_t i = 0; i < a.fields.size(); i++) if (a.fields[i].id == id) a.fields[i].value = v;
            if (id == ID_EMP_SEARCH) { a.empSearch = v; a.empSel = -1; InvalidateRect(hwnd, nullptr, FALSE); }
            else if (id == ID_ATT_SEARCH) { a.attSearch = v; a.attSel = -1; InvalidateRect(hwnd, nullptr, FALSE); }
            else if (id == ID_ATT_DATE) { if (IsIsoDate(v) && v != a.attDate) { a.attDate = v; LoadAttendance(); LayoutScreen(SC_ATTENDANCE); InvalidateRect(hwnd, nullptr, FALSE); } }
            return 0;
        }
        if (code == 0) { RunCommand(id); return 0; }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace ui
