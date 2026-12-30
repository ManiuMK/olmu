// Menu pod prawym przyciskiem w wygladzie launchera oraz przyciemniona blokada tla na czas ustawiania overlayow.
// Wlaczany w main.cpp po launcher.h: korzysta z jego ikon.
#pragma once
#include <deque>

// ---------- menu ----------
// Zwykle menu Windows (klawiatura, podmenu i czytniki ekranu dzialaja), tylko rysowane po naszemu.
class DarkMenu {
public:
    enum { CHECK = 1, OFF = 2, HEAD = 4, MAIN = 8 };
    DarkMenu() {
        const HDC s = GetDC(nullptr); k_ = GetDeviceCaps(s, LOGPIXELSY) / 96.0; ReleaseDC(nullptr, s);
        text_ = font(15, FW_MEDIUM, L"Barlow Medium"); bold_ = font(15, FW_SEMIBOLD, L"Barlow SemiBold"); small_ = font(12, FW_SEMIBOLD, L"Barlow SemiBold");
        back_ = CreateSolidBrush(BG);
        Launcher::gdip();
        root = sub(nullptr, nullptr, -1);
    }
    ~DarkMenu() { DestroyMenu(root); for (HFONT f : {text_, bold_, small_}) DeleteObject(f); DeleteObject(back_); now() = nullptr; }
    HMENU root = nullptr;

    HMENU sub(HMENU parent, const wchar_t* text, int icon) {
        const HMENU m = CreatePopupMenu();
        MENUINFO mi{}; mi.cbSize = sizeof mi; mi.fMask = MIM_BACKGROUND | MIM_STYLE; mi.hbrBack = back_; mi.dwStyle = MNS_NOCHECK;
        SetMenuInfo(m, &mi);
        if (parent) push(parent, MF_POPUP, (UINT_PTR)m, text, icon, 0, true);
        return m;
    }
    void add(HMENU m, UINT_PTR id, const wchar_t* text, int flags = 0, int icon = -1) { push(m, flags & (OFF | HEAD) ? MF_DISABLED : 0, flags & (OFF | HEAD) ? 0 : id, text, icon, flags, false); }
    void line(HMENU m) { items_.push_back({}); items_.back().line = true; AppendMenuW(m, MF_OWNERDRAW | MF_DISABLED, 0, (LPCWSTR)&items_.back()); }
    // Zwraca wybrane polecenie albo 0.
    int show(HWND owner) {
        POINT p; GetCursorPos(&p);
        SetForegroundWindow(owner);
        now() = this;
        const int id = TrackPopupMenu(root, TPM_RIGHTBUTTON | TPM_RETURNCMD, p.x, p.y, 0, owner, nullptr);
        PostMessageW(owner, WM_NULL, 0, 0);
        return id;
    }
    static DarkMenu*& now() { static DarkMenu* m = nullptr; return m; }

    void measure(MEASUREITEMSTRUCT& s) const {
        const Item& it = *(const Item*)s.itemData;
        if (it.line) { s.itemWidth = 10; s.itemHeight = X(9); return; }
        const HDC dc = GetDC(nullptr); const HGDIOBJ old = SelectObject(dc, it.flags & HEAD ? small_ : it.flags & MAIN ? bold_ : text_);
        SetTextCharacterExtra(dc, it.flags & HEAD ? X(1) : 0);
        RECT r{}, q{}; DrawTextW(dc, it.text.c_str(), -1, &r, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
        if (!it.key.empty()) DrawTextW(dc, it.key.c_str(), -1, &q, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT);
        SelectObject(dc, old); ReleaseDC(nullptr, dc);
        if (it.flags & HEAD) r.right += (int)it.text.size() * X(1);  // DrawText nie dolicza odstepow miedzy literami
        s.itemWidth = X(44) + r.right + (q.right ? q.right + X(26) : 0) + X(it.popup ? 30 : 14); s.itemHeight = X(it.flags & HEAD ? 30 : 31);
    }
    void draw(const DRAWITEMSTRUCT& s) const {
        const Item& it = *(const Item*)s.itemData; const RECT& r = s.rcItem;
        // Najpierw do bufora, zeby nic nie migalo; koncowka wiersza z systemowa strzalka podmenu zostaje potem wycieta.
        const int w = r.right - r.left, h = r.bottom - r.top;
        const HDC dc = CreateCompatibleDC(s.hDC); const HBITMAP bmp = CreateCompatibleBitmap(s.hDC, w, h); const HGDIOBJ oldB = SelectObject(dc, bmp);
        const RECT all{0, 0, w, h}; FillRect(dc, &all, back_);
        const bool hot = (s.itemState & ODS_SELECTED) && !(it.flags & (OFF | HEAD));
        {
            Gdiplus::Graphics g(dc); g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            if (it.line) { Gdiplus::SolidBrush b(col(RGB(48, 53, 64))); g.FillRectangle(&b, X(12), h / 2, w - X(24), 1); }
            else {
                if (hot) {
                    Gdiplus::SolidBrush b(col(RGB(42, 47, 57))), a(col(g_accent)); Gdiplus::GraphicsPath p; const float d = (float)X(8), x = (float)X(4), y = (float)X(1), ww = w - 2 * x, hh = h - 2 * y;
                    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + ww - d, y, d, d, 270, 90); p.AddArc(x + ww - d, y + hh - d, d, d, 0, 90); p.AddArc(x, y + hh - d, d, d, 90, 90); p.CloseFigure();
                    g.FillPath(&b, &p); g.FillRectangle(&a, x, (float)X(8), (float)X(3), h - (float)X(16));
                }
                if (it.flags & CHECK) icon(g, 13, X(15), (h - X(18)) / 2, X(18), g_accent, 2.3f);
                else if (it.icon >= 0) icon(g, it.icon, X(15), (h - X(18)) / 2, X(18), it.flags & (MAIN | HEAD) || hot ? g_accent : it.flags & OFF ? FAINT : DIM, 1.7f);
                if (it.popup) { Gdiplus::Pen p(col(hot ? g_accent : DIM), 1.8f * (float)k_); const float cx = w - (float)X(17), cy = h / 2.f, q = (float)X(4); g.DrawLine(&p, cx - q / 2, cy - q, cx + q / 2, cy); g.DrawLine(&p, cx + q / 2, cy, cx - q / 2, cy + q); }
            }
        }
        if (!it.line) {
            const HGDIOBJ oldF = SelectObject(dc, it.flags & HEAD ? small_ : it.flags & MAIN ? bold_ : text_);
            SetBkMode(dc, TRANSPARENT); SetTextCharacterExtra(dc, it.flags & HEAD ? X(1) : 0);
            RECT t{X(44), 0, w - X(14), h - 1};
            SetTextColor(dc, it.flags & OFF ? RGB(120, 126, 138) : it.flags & HEAD ? WHITE : hot || it.flags & (MAIN | CHECK) ? WHITE : RGB(206, 211, 221));
            DrawTextW(dc, it.text.c_str(), -1, &t, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_NOCLIP);
            if (!it.key.empty()) { SetTextColor(dc, FAINT); DrawTextW(dc, it.key.c_str(), -1, &t, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_NOCLIP | DT_RIGHT); }
            SelectObject(dc, oldF);
        }
        BitBlt(s.hDC, r.left, r.top, w, h, dc, 0, 0, SRCCOPY);
        SelectObject(dc, oldB); DeleteObject(bmp); DeleteDC(dc);
        if (it.popup) ExcludeClipRect(s.hDC, r.left, r.top, r.right, r.bottom);  // inaczej Windows dorysuje tu swoja czarna strzalke
    }

private:
    static constexpr COLORREF BG = RGB(18, 21, 27);
    struct Item { std::wstring text, key; int icon = -1, flags = 0; bool popup = false, line = false; };
    std::deque<Item> items_;          // deque: adresy zostaja te same
    double k_; HFONT text_, bold_, small_; HBRUSH back_;
    int X(double v) const { return (int)std::floor(v * k_ + .5); }
    HFONT font(int size, int weight, const wchar_t* face) const { return CreateFontW(-X(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, face); }
    static Gdiplus::Color col(COLORREF c) { return Gdiplus::Color(255, GetRValue(c), GetGValue(c), GetBValue(c)); }
    void push(HMENU m, UINT f, UINT_PTR id, const wchar_t* text, int icon, int flags, bool popup) {
        items_.push_back({}); Item& it = items_.back();
        const wchar_t* tab = wcschr(text, L'\t');
        it.text = tab ? std::wstring(text, tab) : text; if (tab) it.key = tab + 1;
        it.icon = icon; it.flags = flags; it.popup = popup;
        AppendMenuW(m, MF_OWNERDRAW | f, id, (LPCWSTR)&it);
    }
    void icon(Gdiplus::Graphics& g, int which, int x, int y, int size, COLORREF c, float th) const {
        Gdiplus::Pen p(col(c), th * (float)k_ * .9f); p.SetStartCap(Gdiplus::LineCapRound); p.SetEndCap(Gdiplus::LineCapRound);
        const float u = size / 24.f; float px = 0, py = 0; bool pen = false;
        for (const char* s = ICON[which]; *s;) {
            if (*s == ' ') { s++; continue; }
            if (*s == 'M') { pen = false; s++; continue; }
            char* e;
            if (*s == 'O') { const float cx = strtof(s + 1, &e), cy = strtof(e, &e), r = strtof(e, &e); s = e; g.DrawEllipse(&p, x + (cx - r) * u, y + (cy - r) * u, 2 * r * u, 2 * r * u); pen = false; continue; }
            const float nx = strtof(s, &e), ny = strtof(e, &e);
            if (e == s) break;
            s = e;
            if (pen) g.DrawLine(&p, x + px * u, y + py * u, x + nx * u, y + ny * u);
            px = nx; py = ny; pen = true;
        }
    }
};

// ---------- blokada tla ----------
// Przyciemnione okno pod overlayami: lapie mysz i klawiature, wiec nic pod spodem nie zareaguje.
class Shield {
public:
    void focus() const { if (hwnd_) { SetForegroundWindow(hwnd_); SetFocus(hwnd_); } }
    HWND window() const { return hwnd_ ? hwnd_ : g_main; }
    void show(bool on) {
        if (!on) {
            if (!hwnd_ || !IsWindowVisible(hwnd_)) return;
            if (before_ && IsWindow(before_)) SetForegroundWindow(before_);  // poki jestesmy aktywni, Windows na to pozwala
            ShowWindow(hwnd_, SW_HIDE);
            return;
        }
        if (!hwnd_) {
            WNDCLASSW wc{}; wc.hInstance = GetModuleHandleW(nullptr); wc.lpfnWndProc = proc; wc.lpszClassName = L"LMUOverlayShield"; wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            RegisterClassW(&wc);
            hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName, L"LMU Overlay: ustawianie", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, wc.hInstance, nullptr);
            SetLayeredWindowAttributes(hwnd_, 0, 150, LWA_ALPHA);
        }
        before_ = GetForegroundWindow();
        locked() = false;
        SetWindowPos(hwnd_, HWND_TOPMOST, GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN), GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN), SWP_SHOWWINDOW);
        SetForegroundWindow(hwnd_); SetFocus(hwnd_);
        locked() = true;  // od teraz nie wyjdzie nad overlaye
    }

private:
    HWND hwnd_ = nullptr, before_ = nullptr;
    static bool& locked() { static bool l = false; return l; }
    static BOOL CALLBACK guides(HMONITOR m, HDC, LPRECT, LPARAM l) {  // osie kazdego monitora: latwiej trafic w srodek
        const auto* a = (const std::pair<HDC, HWND>*)l; MONITORINFO mi{}; mi.cbSize = sizeof mi; GetMonitorInfoW(m, &mi);
        RECT r = mi.rcMonitor; MapWindowPoints(nullptr, a->second, (POINT*)&r, 2);
        const HBRUSH b = CreateSolidBrush(RGB(96, 104, 120)); const int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
        const RECT v{cx, r.top, cx + 1, r.bottom}, h{r.left, cy, r.right, cy + 1}; FillRect(a->first, &v, b); FillRect(a->first, &h, b); DeleteObject(b);
        return TRUE;
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        switch (m) {
            case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
            case WM_WINDOWPOSCHANGING: if (locked()) ((WINDOWPOS*)l)->flags |= SWP_NOZORDER; return 0;
            case WM_ERASEBKGND: return 1;
            case WM_MEASUREITEM: case WM_DRAWITEM: return SendMessageW(g_main, m, w, l);  // menu otwarte stad rysuje sie tak samo
            case WM_PAINT: {
                PAINTSTRUCT ps; const HDC dc = BeginPaint(h, &ps); FillRect(dc, &ps.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH));
                std::pair<HDC, HWND> a{dc, h}; EnumDisplayMonitors(nullptr, nullptr, guides, (LPARAM)&a);
                EndPaint(h, &ps); return 0;
            }
            case WM_RBUTTONUP: PostMessageW(g_main, WM_COMMAND, ID_MENU, 0); return 0;
            case WM_KEYDOWN: if (w == VK_ESCAPE) PostMessageW(g_main, WM_COMMAND, ID_DONE, 0); return 0;
            case WM_SYSCOMMAND: if ((w & 0xFFF0) == SC_CLOSE || (w & 0xFFF0) == SC_KEYMENU) return 0; break;  // Alt+F4 niczego tu nie zamyka
            case WM_CLOSE: PostMessageW(g_main, WM_CLOSE, 0, 0); return 0;
        }
        return DefWindowProcW(h, m, w, l);
    }
};
static Shield g_shield;
