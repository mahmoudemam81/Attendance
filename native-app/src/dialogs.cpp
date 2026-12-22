#include "ui.h"

using namespace Gdiplus;

namespace ui {

namespace {

struct DropState {
    vector<wstring> items;
    int cur;
    int hover;
    int rowH;
    HWND hwnd;
    std::function<void(int)> cb;
    DropState() : cur(-1), hover(-1), rowH(30), hwnd(nullptr) {}
};

DropState g_drop;
bool g_dropClassReady = false;

void DropPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mem, bmp);
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        FillRect(g, Rect(0, 0, rc.right, rc.bottom), C(0xFF, 0xFF, 0xFF));
        for (int i = 0; i < (int)g_drop.items.size(); i++) {
            Rect r(0, i * g_drop.rowH, rc.right, g_drop.rowH);
            if (i == g_drop.hover) FillRect(g, r, C(0xEA, 0xF3, 0xFA));
            else if (i == g_drop.cur) FillRect(g, r, C(0xF7, 0xFA, 0xFC));
            DrawStr(g, g_drop.items[i], Rect(r.x + S(10), r.y, r.w - S(20), r.h), A().fBody,
                    C(0x1F, 0x2A, 0x33), AL_RIGHT);
        }
    }
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

LRESULT CALLBACK DropProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: DropPaint(hwnd); return 0;
    case WM_MOUSEMOVE: {
        int y = GET_Y_LPARAM(lp);
        int idx = y / g_drop.rowH;
        if (idx != g_drop.hover) { g_drop.hover = idx; InvalidateRect(hwnd, nullptr, FALSE); }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int y = GET_Y_LPARAM(lp);
        int x = GET_X_LPARAM(lp);
        RECT rc;
        GetClientRect(hwnd, &rc);
        int idx = y / g_drop.rowH;
        if (x < 0 || y < 0 || x >= rc.right || y >= rc.bottom) idx = -1;
        if (idx >= 0 && idx < (int)g_drop.items.size()) {
            std::function<void(int)> cb = g_drop.cb;
            g_drop.cb = nullptr;
            DestroyWindow(hwnd);
            if (cb) cb(idx);
        } else {
            DestroyWindow(hwnd);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) DestroyWindow(hwnd);
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

void ShowDropdown(const Rect& anchor, const vector<wstring>& items, int current,
                  std::function<void(int)> cb) {
    if (items.empty()) return;
    App& a = A();
    if (!g_dropClassReady) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = DropProc;
        wc.hInstance = a.inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"AttendanceDrop";
        RegisterClassExW(&wc);
        g_dropClassReady = true;
    }
    g_drop.items = items;
    g_drop.cur = current;
    g_drop.hover = -1;
    g_drop.rowH = S(32);
    g_drop.cb = cb;

    POINT pt;
    GetCursorPos(&pt);
    int w = anchor.w > 0 ? anchor.w : S(220);
    int h = (int)items.size() * g_drop.rowH + S(2);
    int x = pt.x - w;
    int y = pt.y;
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    if (x < wa.left) x = wa.left;
    if (y + h > wa.bottom) y = pt.y - h;
    if (y < wa.top) y = wa.top;
    HWND pop = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"AttendanceDrop", L"",
                               WS_POPUP | WS_BORDER, x, y, w, h, a.hwnd, nullptr, a.inst, nullptr);
    if (!pop) return;
    g_drop.hwnd = pop;
    ShowWindow(pop, SW_SHOWNA);
    SetForegroundWindow(pop);
    SetCapture(pop);
    InvalidateRect(pop, nullptr, FALSE);
    MSG msg;
    while (IsWindow(pop) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    ReleaseCapture();
    g_drop.hwnd = nullptr;
}

// ---------------- form dialog ----------------
namespace {

struct FormState {
    vector<FormField>* fields;
    Rect okRect, cancelRect;
    HWND hwnd;
    int hoverBtn;
    bool done;
    bool ok;
    FormState() : fields(nullptr), hwnd(nullptr), hoverBtn(0), done(false), ok(false) {}
};

FormState g_form;
bool g_formClassReady = false;

int FormFieldH() { return S(66); }

void FormLayout(HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int pad = S(22);
    int y = S(18);
    for (size_t i = 0; i < g_form.fields->size(); i++) {
        FormField& f = (*g_form.fields)[i];
        f.labelRect = Rect(pad, y, rc.right - pad * 2, S(20));
        f.boxRect = Rect(pad, y + S(22), rc.right - pad * 2, S(34));
        if (f.hwnd) MoveWindow(f.hwnd, f.boxRect.x + S(8), f.boxRect.y + S(6),
                               f.boxRect.w - S(16), f.boxRect.h - S(12), TRUE);
        y += FormFieldH();
    }
    int by = rc.bottom - S(58);
    g_form.okRect = Rect(pad, by, (rc.right - pad * 2 - S(12)) / 2, S(38));
    g_form.cancelRect = Rect(pad + g_form.okRect.w + S(12), by, g_form.okRect.w, S(38));
}

void FormPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mem, bmp);
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        FillRect(g, Rect(0, 0, rc.right, rc.bottom), C(0xF3, 0xF6, 0xF8));
        for (size_t i = 0; i < g_form.fields->size(); i++) {
            FormField& f = (*g_form.fields)[i];
            DrawStr(g, f.label, f.labelRect, A().fSmall, C(0x5B, 0x6B, 0x7A), AL_RIGHT);
            if (f.type == 1) {
                FillRound(g, f.boxRect, S(8), C(0xFF, 0xFF, 0xFF));
                StrokeRound(g, f.boxRect, S(8), C(0xDC, 0xE4, 0xEA), 1.0f);
                DrawStr(g, f.value, Rect(f.boxRect.x + S(12), f.boxRect.y, f.boxRect.w - S(40), f.boxRect.h),
                        A().fBody, C(0x1F, 0x2A, 0x33), AL_RIGHT);
                int cx = f.boxRect.x + S(18), cy = f.boxRect.y + f.boxRect.h / 2;
                Pen pen(C(0x5B, 0x6B, 0x7A), 1.6f);
                g.DrawLine(&pen, cx - S(4), cy - S(2), cx, cy + S(3));
                g.DrawLine(&pen, cx, cy + S(3), cx + S(4), cy - S(2));
            } else {
                FillRound(g, f.boxRect, S(8), C(0xFF, 0xFF, 0xFF));
                StrokeRound(g, f.boxRect, S(8), C(0xDC, 0xE4, 0xEA), 1.0f);
            }
        }
        Button ok; ok.id = 1; ok.r = g_form.okRect; ok.label = L"حفظ"; ok.kind = 0; ok.enabled = true;
        Button cancel; cancel.id = 2; cancel.r = g_form.cancelRect; cancel.label = L"إلغاء"; cancel.kind = 1;
        cancel.enabled = true;
        DrawButton(g, ok, g_form.hoverBtn == 1);
        DrawButton(g, cancel, g_form.hoverBtn == 2);
    }
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

void FormAccept(HWND hwnd) {
    for (size_t i = 0; i < g_form.fields->size(); i++) {
        FormField& f = (*g_form.fields)[i];
        if (f.type != 1 && f.hwnd) {
            wchar_t buf[1024];
            buf[0] = 0;
            GetWindowTextW(f.hwnd, buf, 1023);
            f.value = buf;
        }
    }
    g_form.ok = true;
    DestroyWindow(hwnd);
}

LRESULT CALLBACK FormProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: FormPaint(hwnd); return 0;
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        int hb = 0;
        if (g_form.okRect.Has(x, y)) hb = 1;
        else if (g_form.cancelRect.Has(x, y)) hb = 2;
        if (hb != g_form.hoverBtn) { g_form.hoverBtn = hb; InvalidateRect(hwnd, nullptr, FALSE); }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (g_form.okRect.Has(x, y)) { FormAccept(hwnd); return 0; }
        if (g_form.cancelRect.Has(x, y)) { DestroyWindow(hwnd); return 0; }
        for (size_t i = 0; i < g_form.fields->size(); i++) {
            FormField& f = (*g_form.fields)[i];
            if (f.type == 1 && f.boxRect.Has(x, y)) {
                vector<wstring> items = f.items;
                int cur = 0;
                for (size_t k = 0; k < items.size(); k++) if (items[k] == f.value) cur = (int)k;
                size_t idx = i;
                ShowDropdown(f.boxRect, items, cur, [idx](int sel) {
                    if (idx < g_form.fields->size()) {
                        FormField& ff = (*g_form.fields)[idx];
                        if (sel >= 0 && sel < (int)ff.items.size()) {
                            ff.value = ff.items[sel];
                            InvalidateRect(g_form.hwnd, nullptr, FALSE);
                        }
                    }
                });
                return 0;
            }
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) DestroyWindow(hwnd);
        else if (wp == VK_RETURN) FormAccept(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

bool ShowFormDialog(HWND parent, const wstring& title, vector<FormField>& fields, wstring& errMsg) {
    (void)errMsg;
    App& a = A();
    if (!g_formClassReady) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = FormProc;
        wc.hInstance = a.inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"AttendanceForm";
        RegisterClassExW(&wc);
        g_formClassReady = true;
    }
    g_form.fields = &fields;
    g_form.ok = false;
    g_form.hoverBtn = 0;
    int w = S(470);
    int h = S(18) + (int)fields.size() * FormFieldH() + S(70);
    RECT pr;
    GetWindowRect(parent, &pr);
    int x = pr.left + ((pr.right - pr.left) - w) / 2;
    int y = pr.top + ((pr.bottom - pr.top) - h) / 2;
    HWND hwnd = CreateWindowExW(0, L"AttendanceForm", title.c_str(),
                                WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, w, h,
                                parent, nullptr, a.inst, nullptr);
    if (!hwnd) return false;
    g_form.hwnd = hwnd;
    RECT crc;
    GetClientRect(hwnd, &crc);
    for (size_t i = 0; i < fields.size(); i++) {
        FormField& f = fields[i];
        if (f.type == 1) continue;
        HWND h = CreateWindowExW(WS_EX_RTLREADING, L"EDIT", f.value.c_str(),
                                 WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_RIGHT,
                                 0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)(100 + i), a.inst, nullptr);
        if (h) {
            SendMessageW(h, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
            f.hwnd = h;
        }
    }
    FormLayout(hwnd);
    EnableWindow(parent, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    MSG msg;
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);
    return g_form.ok;
}

bool ShowInputBox(HWND parent, const wstring& title, wstring& value) {
    vector<FormField> f;
    FormField f1;
    f1.id = 1;
    f1.label = title;
    f1.type = 0;
    f1.value = value;
    f.push_back(f1);
    wstring err;
    if (!ShowFormDialog(parent, title, f, err)) return false;
    value = f[0].value;
    return true;
}

}  // namespace ui
