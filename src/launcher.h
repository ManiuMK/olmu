// Launcher: jedno okno, w ktorym wszystko jest na swoim miejscu. Rysowany tylko, gdy cos sie zmieni; zamkniety nie kosztuje nic.
// Wlaczany w main.cpp: korzysta z jego ustawien i wysyla te same polecenia co menu przy zegarze.
#pragma once
#include <shlobj.h>
#include <algorithm>
using std::max; using std::min;

void command(int id);

class Launcher {
public:
    HWND hwnd = nullptr;
    int plan = -1;                    // czy ktos jest zalogowany w Claude Code: -1 nie wiadomo, 0 nie, 1 tak
    enum Page { START, TALK, PANELS, VOICE, BRAIN, SETTINGS, PAGES };

    void open(int page = -1) {
        if (!hwnd) create();
        if (page >= 0) go(page);
        ShowWindow(hwnd, IsIconic(hwnd) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(hwnd);
        SetTimer(hwnd, 1, 500, nullptr);
        checkPlan();
        redraw();
    }
    bool visible() const { return hwnd && IsWindowVisible(hwnd) && !IsIconic(hwnd); }
    void redraw() { if (visible()) InvalidateRect(hwnd, nullptr, FALSE); }
    // Na czas ustawiania paneli schodzi z drogi i potem wraca.
    void stepAside(bool on) {
        if (on) { back_ = visible(); if (back_) ShowWindow(hwnd, SW_MINIMIZE); }
        else if (back_) { back_ = false; open(); }
    }
    bool quiet = false;               // ciche sprawdzenie logowania: bez okienek
    void checkPlan() {
        if (plan >= 0 || MODELS[g_aiModel].who != CLAUDE_PLAN || !g_ai.hasKey(CLAUDE_PLAN) || g_ai.busy()) return;
        AiJob j; j.check = true; quiet = g_ai.ask(j);
    }
    std::string typed() {             // tekst z pola rozmowy; czysci pole
        wchar_t w[400] = {}; char u[1300] = {};
        GetWindowTextW(edit_, w, 400);
        WideCharToMultiByte(CP_UTF8, 0, w, -1, u, 1299, nullptr, nullptr);
        SetWindowTextW(edit_, L"");
        return u;
    }

private:
    static constexpr int W = 1000, H = 660, SIDE = 212, L = 244, R = 968, CW = R - L;
    static constexpr COLORREF BG = RGB(12, 14, 19), SIDEBAR = RGB(8, 10, 14), CARD = RGB(21, 25, 33), CARD2 = RGB(31, 36, 47), HOVER = RGB(42, 49, 63);
    enum F { H1, H2, BODY, SMALL, LABEL, FONTS_ };
    struct Hit { float x, y, w, h; int id; };
    int page_ = START, hover_ = 0, drag_ = 0; bool back_ = false, told_ = false, tracking_ = false;
    double k_ = 1; UINT dpi_ = 96;
    HFONT font_[FONTS_] = {}; HWND edit_ = nullptr; HBRUSH editBg_ = nullptr;
    HDC dc_ = nullptr; HBITMAP bmp_ = nullptr; DWORD* px_ = nullptr; int w_ = 0, h_ = 0;
    std::vector<Hit> hits_;
    unsigned long long last_ = 0;
    float top_ = 0, bottom_ = H;      // obszar rysowania (przewijana rozmowa)

    // ---- okno ----
    void create() {
        const HINSTANCE inst = GetModuleHandleW(nullptr);
        WNDCLASSW wc{};
        wc.hInstance = inst; wc.lpfnWndProc = proc; wc.lpszClassName = L"LMUOverlayLauncher";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
        RegisterClassW(&wc);
        hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"LMU Overlay", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
                               CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, nullptr, nullptr, inst, nullptr);
        if (const HMODULE m = LoadLibraryW(L"dwmapi.dll")) {  // ciemny pasek tytulu
            typedef HRESULT(WINAPI * Set)(HWND, DWORD, LPCVOID, DWORD);
            if (const Set f = (Set)(void*)GetProcAddress(m, "DwmSetWindowAttribute")) { const BOOL on = TRUE; const COLORREF c = SIDEBAR; f(hwnd, 20, &on, 4); f(hwnd, 35, &c, 4); }
        }
        edit_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 10, 10, hwnd, (HMENU)1, inst, nullptr);
        SendMessageW(edit_, EM_SETLIMITTEXT, 300, 0);
        old_ = (WNDPROC)SetWindowLongPtrW(edit_, GWLP_WNDPROC, (LONG_PTR)editProc);
        editBg_ = CreateSolidBrush(CARD);
        const HDC s = GetDC(hwnd); dpi_ = GetDeviceCaps(s, LOGPIXELSX); ReleaseDC(hwnd, s);
        fit(true);
    }
    void fit(bool center) {
        MONITORINFO mi{}; mi.cbSize = sizeof mi;
        GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
        const int mw = mi.rcWork.right - mi.rcWork.left, mh = mi.rcWork.bottom - mi.rcWork.top;
        k_ = dpi_ / 96.0;
        if (H * k_ + 48 * k_ > mh) k_ = mh / (H + 48.0);
        w_ = (int)(W * k_); h_ = (int)(H * k_);
        RECT r{0, 0, w_, h_};
        AdjustWindowRectEx(&r, (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE), FALSE, WS_EX_APPWINDOW);
        const int ww = r.right - r.left, hh = r.bottom - r.top;
        SetWindowPos(hwnd, nullptr, mi.rcWork.left + (mw - ww) / 2, mi.rcWork.top + (mh - hh) / 2, ww, hh, SWP_NOZORDER | SWP_NOACTIVATE | (center ? 0 : SWP_NOMOVE));
        static const struct { int size, weight; const wchar_t* face; } D[FONTS_] = {
            {34, FW_BOLD, L"Barlow Condensed"}, {22, FW_SEMIBOLD, L"Barlow Condensed SemiBold"}, {19, FW_MEDIUM, L"Barlow Condensed Medium"},
            {16, FW_MEDIUM, L"Barlow Condensed Medium"}, {15, FW_SEMIBOLD, L"Barlow Condensed SemiBold"}};
        for (int i = 0; i < FONTS_; i++) {
            if (font_[i]) DeleteObject(font_[i]);
            font_[i] = CreateFontW(-(int)(D[i].size * k_ + 0.5), 0, 0, 0, D[i].weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, D[i].face);
        }
        if (dc_) { DeleteDC(dc_); DeleteObject(bmp_); }
        dc_ = CreateCompatibleDC(nullptr);
        BITMAPINFO bi{}; bi.bmiHeader = {sizeof bi.bmiHeader, w_, -h_, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        bmp_ = CreateDIBSection(dc_, &bi, DIB_RGB_COLORS, (void**)&px_, nullptr, 0);
        SelectObject(dc_, bmp_); SetBkMode(dc_, TRANSPARENT);
        SendMessageW(edit_, WM_SETFONT, (WPARAM)font_[BODY], TRUE);
        SetWindowPos(edit_, nullptr, X(L + 16), X(H - 52), X(CW - 230), X(26), SWP_NOZORDER);
    }
    void go(int p) { page_ = p; hover_ = 0; ShowWindow(edit_, p == TALK ? SW_SHOW : SW_HIDE); if (p == TALK && visible()) SetFocus(edit_); redraw(); }
    int X(double v) const { return (int)std::floor(v * k_ + 0.5); }

    // ---- rysowanie ----
    void box(float x, float y, float w, float h, float r, COLORREF c) {
        GdiFlush();
        const float k = (float)k_, x0 = x * k, y0 = y * k, x1 = (x + w) * k, y1 = (y + h) * k; r *= k;
        const DWORD d = GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c);
        const int a = max(0, (int)(max(y, top_) * k)), b = min(h_, (int)std::ceil(min(y + h, bottom_) * k)), l = max(0, (int)x0), e = min(w_, (int)std::ceil(x1));
        for (int py = a; py < b; py++) for (int q = l; q < e; q++) {
            const float cx = q + .5f, cy = py + .5f, ex = max(max(x0 + r - cx, cx - x1 + r), 0.f), ey = max(max(y0 + r - cy, cy - y1 + r), 0.f);
            const float in = min(min(min(cx - x0, x1 - cx), min(cy - y0, y1 - cy)) + .5f, ex > 0 && ey > 0 ? r - std::sqrt(ex * ex + ey * ey) + .5f : 1.f);
            if (in <= 0) continue;
            DWORD& o = px_[(size_t)py * w_ + q];
            if (in >= 1) { o = d; continue; }
            const int m = (int)(in * 256); const DWORD rb = o & 0xFF00FF, g = o & 0xFF00;
            o = ((rb + (((d & 0xFF00FF) - rb) * m >> 8)) & 0xFF00FF) | ((g + (((d & 0xFF00) - g) * m >> 8)) & 0xFF00);
        }
    }
    float text(float x, float y, float w, float h, F f, COLORREF c, const wchar_t* t, UINT how = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS) {
        RECT r{X(x), X(y), X(x + w), X(y + h)};
        SelectObject(dc_, font_[f]); SetTextColor(dc_, c);
        DrawTextW(dc_, t, -1, &r, how | DT_NOPREFIX);
        return (float)((r.bottom - r.top) / k_);
    }
    float wide(F f, const wchar_t* t) const { SIZE s; SelectObject(dc_, font_[f]); GetTextExtentPoint32W(dc_, t, (int)wcslen(t), &s); return (float)(s.cx / k_); }
    float tall(F f, const wchar_t* t, float w) { return text(0, 0, w, 10, f, 0, t, DT_WORDBREAK | DT_CALCRECT); }
    bool hit(float x, float y, float w, float h, int id) { hits_.push_back({x, y, w, h, id}); return hover_ == id; }
    static COLORREF blend(COLORREF a, COLORREF b, int m) {  // m: 0..100 udzialu b
        return RGB((GetRValue(a) * (100 - m) + GetRValue(b) * m) / 100, (GetGValue(a) * (100 - m) + GetGValue(b) * m) / 100, (GetBValue(a) * (100 - m) + GetBValue(b) * m) / 100);
    }
    void head(const wchar_t* t, const wchar_t* sub) { text(L, 26, CW, 40, H1, WHITE, t); text(L, 64, CW, 24, BODY, DIM, sub); }
    float button(float x, float y, const wchar_t* t, int id, bool main = false, float w = 0) {
        if (!w) w = wide(LABEL, t) + 32;
        const bool on = hit(x, y, w, 36, id);
        box(x, y, w, 36, 8, main ? blend(g_accent, WHITE, on ? 25 : 0) : on ? HOVER : CARD2);
        text(x, y, w, 35, LABEL, main ? SIDEBAR : WHITE, t, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        return x + w + 10;
    }
    void toggle(float x, float y, float w, const wchar_t* t, const wchar_t* sub, bool on, int id) {
        const float h = sub ? 56.f : 40.f;
        box(x, y, w, h, 8, hit(x, y, w, h, id) ? CARD2 : CARD);
        if (sub) { text(x + 16, y + 8, w - 90, 22, BODY, WHITE, t); text(x + 16, y + 29, w - 90, 20, SMALL, DIM, sub); }
        else text(x + 16, y, w - 80, h - 1, BODY, on ? WHITE : DIM, t);
        const float sx = x + w - 54, sy = y + h / 2 - 11;
        box(sx, sy, 40, 22, 11, on ? g_accent : HOVER);
        box(sx + (on ? 21 : 3), sy + 3, 16, 16, 8, on ? SIDEBAR : DIM);
    }
    float choice(float x, float y, const wchar_t* t, bool on, int id, float w = 0) {
        if (!w) w = wide(LABEL, t) + 28;
        const bool h = hit(x, y, w, 32, id);
        box(x, y, w, 32, 8, on ? g_accent : h ? HOVER : CARD2);
        text(x, y, w, 31, LABEL, on ? SIDEBAR : WHITE, t, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        return x + w + 6;
    }
    void slider(float x, float y, float w, const wchar_t* t, int value, int id) {
        wchar_t b[8]; _snwprintf(b, 8, L"%d%%", value);
        text(x, y, 200, 32, BODY, WHITE, t); text(x + w - 50, y, 50, 32, BODY, DIM, b, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
        const float sx = x + 210, sw = w - 280, at = sx + sw * value / 100;
        hit(sx - 10, y, sw + 20, 32, id);
        box(sx, y + 13, sw, 6, 3, HOVER); box(sx, y + 13, at - sx, 6, 3, g_accent); box(at - 8, y + 8, 16, 16, 8, WHITE);
    }
    void label(float x, float y, const wchar_t* t) { text(x, y, CW, 20, LABEL, DIM, t); }

    // ---- strony ----
    static bool gameRunning() {
        if (g_lastChange) return true;
        const HANDLE m = OpenFileMappingW(FILE_MAP_READ, FALSE, L"LMU_Data");
        if (m) CloseHandle(m);
        return m != nullptr;
    }
    struct Status { COLORREF c; const wchar_t* t; };
    Status brain() const {
        const auto& m = MODELS[g_aiModel];
        if (g_aiMode == AI_OFF && g_aiOffByUser) return {FAINT, L"Wyłączone"};
        if (!g_ai.hasKey(m.who)) return {AMBER, m.who == CLAUDE_PLAN ? L"Brak programu Claude Code" : L"Brak klucza"};
        if (m.who == CLAUDE_PLAN && plan == 0) return {AMBER, L"Trzeba się zalogować"};
        if (!g_aiError.empty()) return {RED, L"Ostatnio był błąd"};
        return {GREEN, L"Gotowe"};
    }
    void card(int i, const wchar_t* name, Status s, const wchar_t* sub, const wchar_t* act, int id, bool main) {
        const float w = (CW - 16) / 2.f, x = L + (i % 2) * (w + 16), y = 232 + (i / 2) * 116.f;
        box(x, y, w, 102, 10, CARD);
        text(x + 18, y + 12, w - 36, 28, H2, WHITE, name);
        box(x + 18, y + 48, 8, 8, 4, s.c); text(x + 34, y + 41, w - 50, 22, SMALL, s.c == FAINT ? DIM : s.c, s.t);
        const float bw = act ? wide(LABEL, act) + 32 : 0;
        text(x + 18, y + 66, w - bw - 48, 24, SMALL, DIM, sub);
        if (act) button(x + w - bw - 16, y + 52, act, id, main, bw);
    }
    void start() {
        const bool game = gameRunning(), voice = g_ai.voiceInstalled(), ears = g_ai.earsInstalled(); const Status b = brain();
        const int left = !voice + !ears + (b.c == AMBER || b.c == RED);
        wchar_t s[80];
        if (left) _snwprintf(s, 80, left == 1 ? L"Została jedna rzecz do ustawienia, zaznaczona niżej." : L"Zostały %d rzeczy do ustawienia, zaznaczone niżej.", left);
        head(left ? L"Prawie gotowe" : L"Wszystko gotowe do jazdy", left ? s : L"Wsiadaj. Overlay sam pokaże się na torze.");
        box(L, 106, CW, 110, 10, blend(CARD, g_accent, 14));
        text(L + 22, 120, 380, 30, H2, WHITE, g_live ? L"Jesteś na torze" : game ? L"Le Mans Ultimate działa" : L"Le Mans Ultimate jest wyłączone");
        text(L + 22, 150, 330, 50, SMALL, blend(DIM, WHITE, 30), g_live ? L"Panele są na ekranie. Miłej jazdy." : game ? L"Panele pojawią się, gdy wsiądziesz do auta." : L"W grze włącz raz: Settings > Gameplay > Enable Plugins i ustaw obraz na Borderless.", DT_WORDBREAK);
        const float ew = wide(LABEL, L"Ustaw panele na ekranie") + 32, gw = game ? 0 : wide(LABEL, L"Uruchom grę") + 48;
        if (!game) button(R - 20 - gw, 143, L"Uruchom grę", ID_GAME, true, gw);
        button(R - 20 - gw - (game ? 0 : 10) - ew, 143, L"Ustaw panele na ekranie", ID_EDIT, game, ew);

        const auto& m = MODELS[g_aiModel]; const bool noKey = !g_ai.hasKey(m.who), login = m.who == CLAUDE_PLAN && !noKey && plan == 0;
        card(0, L"Sztuczna inteligencja", b, m.label, login ? L"Zaloguj" : noKey ? L"Ustaw" : L"Zmień", login ? ID_LOGIN : noKey ? ID_KEY : ID_NAV + BRAIN, login || noKey);
        card(1, L"Rozmowa", talkState(), !g_btn.device ? L"Przytrzymaj Ctrl+Shift+F10 i mów" : L"Przytrzymaj swój przycisk i mów", L"Otwórz", ID_NAV + TALK, false);
        card(2, L"Głos AI", voice ? Status{GREEN, L"Jest"} : Status{AMBER, L"Do pobrania, 130 MB"}, L"Czyta odpowiedzi na głos", voice ? nullptr : L"Pobierz", ID_GETVOICE, true);
        card(3, L"Rozumienie mowy", ears ? Status{GREEN, L"Jest"} : Status{AMBER, L"Do pobrania, 470 MB"}, L"Działa na twoim komputerze", ears ? nullptr : L"Pobierz", ID_EARS, true);
        card(4, L"Panele", {GREEN, LAYOUT_DEF[g_layout].label}, g_autoLayout ? L"Układ zmienia się sam z sesją" : L"Układ wybierasz ręcznie", L"Wybierz", ID_NAV + PANELS, false);
        card(5, L"Wersja " LMU_WVERSION, g_updateReady ? Status{AMBER, L"Jest nowa wersja"} : Status{GREEN, L"Zainstalowana"}, g_autoUpdate ? L"Nowe wersje znajdują się same" : L"Sprawdzanie ręczne", L"Sprawdź", ID_UPDATE, false);
        text(L, 592, CW, 40, SMALL, FAINT, L"Zamknięcie tego okna nie wyłącza overlaya: zostaje przy zegarze, kliknij tam ikonę, żeby tu wrócić.");
    }
    static Status talkState() {
        return g_talk == TALK_RECORD ? Status{GREEN, L"Słucham..."} : g_talk == TALK_HEAR ? Status{BLUE, L"Rozpoznaję słowa..."} : g_talk == TALK_THINK || g_talk == TALK_WAIT ? Status{BLUE, L"Zastanawiam się..."}
             : !g_ai.earsInstalled() ? Status{AMBER, L"Bez mikrofonu, można pisać"} : Status{GREEN, L"Gotowa"};
    }
    static std::wstring wideText(const std::string& s) {
        std::wstring w(s.size() + 1, 0); w.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], (int)w.size())); return w;
    }
    void talk() {
        head(L"Rozmowa", L"Pytaj o wszystko: auto, tor, ustawienia, historię, pogodę albo co na obiad.");
        const Status s = talkState();
        box(L, 100, CW, 44, 10, CARD);
        box(L + 18, 118, 8, 8, 4, s.c); text(L + 34, 100, 200, 43, BODY, WHITE, s.t);
        wchar_t b[96];
        if (!g_btn.device) wcscpy(b, L"Mów: Ctrl+Shift+F10"); else _snwprintf(b, 96, g_btn.device == 1 ? L"Mów: klawisz (kod %d)" : L"Mów: przycisk %d kierownicy", g_btn.button);
        const wchar_t* as = g_btn.learning ? L"Naciśnij teraz przycisk..." : L"Przypisz przycisk";
        const float aw = wide(LABEL, as) + 32, uw = g_btn.device ? wide(LABEL, L"Usuń") + 32 : 0;
        button(R - 6 - aw, 104, as, ID_LEARN, g_btn.learning, aw);
        if (g_btn.device) button(R - 12 - aw - uw, 104, L"Usuń", ID_UNLEARN, false, uw);
        text(L + 230, 100, CW - 260 - aw - uw, 43, SMALL, DIM, b, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);

        top_ = 156; bottom_ = H - 76;
        const HRGN rg = CreateRectRgn(0, X(top_), w_, X(bottom_)); SelectClipRgn(dc_, rg); DeleteObject(rg);
        float y = bottom_ - 6;
        const auto bubble = [&](const std::wstring& t, bool me, COLORREF ink) {
            const float most = CW * .74f, h = tall(BODY, t.c_str(), most - 32) + 20, w = min(most, max(60.f, wide(BODY, t.c_str()) + 34));
            y -= h; if (y + h > top_) { const float x = me ? R - w : L; box(x, y, w, h, 12, me ? blend(CARD, g_accent, 30) : CARD2); text(x + 16, y + 9, w - 30, h, BODY, ink, t.c_str(), DT_WORDBREAK); }
            y -= 8;
        };
        const bool busy = g_talk == TALK_THINK || g_talk == TALK_WAIT;
        if (busy) { bubble(L"...", false, DIM); bubble(wideText(g_talkAsk), true, WHITE); }
        else if (!g_aiError.empty()) bubble(L"AI nie odpowiedziało. " + wideText(g_aiError), false, AMBER);
        for (int i = g_turnN - 1; i >= 0 && y > top_; i--) { bubble(wideText(g_turns[i].answer), false, WHITE); bubble(wideText(g_turns[i].ask), true, WHITE); }
        SelectClipRgn(dc_, nullptr);
        const bool empty = !busy && !g_turnN && g_aiError.empty();
        top_ = 0; bottom_ = H;
        if (empty) {
            text(L, 230, CW, 30, H2, DIM, L"Zapytaj głosem albo napisz. Na przykład:", DT_SINGLELINE | DT_CENTER);
            for (int i = 0; i < CHIPS; i++) { const float w = wide(LABEL, CHIP[i]) + 32; button(L + (CW - w) / 2, 276 + i * 46.f, CHIP[i], ID_ASK + i, false, w); }
        }
        box(L, H - 62, CW, 46, 10, CARD);
        const float sw = wide(LABEL, L"Wyślij") + 32, mw = wide(LABEL, L"Powiedz") + 32;
        button(R - 6 - sw, H - 57, L"Wyślij", ID_SEND, true, sw);
        if (g_ai.earsInstalled()) button(R - 12 - sw - mw, H - 57, L"Powiedz", ID_TALK, false, mw);
    }
    void panels() {
        head(L"Panele", L"Co widać na torze. Każda sesja ma własny układ.");
        float x = L;
        for (int i = 0; i < LAYOUTS; i++) x = choice(x, 102, LAYOUT_DEF[i].label, i == g_layout, ID_LAYOUT + i);
        const wchar_t* a = g_autoLayout ? L"Zmienia się sam z sesją: tak" : L"Zmienia się sam z sesją: nie";
        const float aw = wide(LABEL, a) + 28; choice(R - aw, 102, a, false, ID_AUTO, aw);
        const float w = (CW - 12) / 2.f;
        for (int i = 0; i < P_MENU; i++) toggle(L + (i % 2) * (w + 12), 148 + (i / 2) * 45.f, w, DEFS[i].label, nullptr, place(i).enabled, ID_PANEL + i);
        x = L + 210; text(L, 520, 200, 32, BODY, WHITE, L"Rozmiar wszystkich");
        for (int i = 0; i < (int)ARRAYSIZE(SCALES); i++) { wchar_t b[8]; _snwprintf(b, 8, L"%d%%", SCALES[i]); x = choice(x, 520, b, SCALES[i] == g_scale, ID_SCALE + i, 58); }
        slider(L, 560, CW, L"Tło paneli", g_opacity, ID_SLIDE + 1);
        x = button(L, 606, L"Ustaw panele na ekranie", ID_EDIT, true);
        x = button(x, 606, L"Skopiuj układ do pozostałych sesji", ID_COPY);
        button(x, 606, L"Przywróć domyślny", ID_RESET);
    }
    void voice() {
        head(L"Głos inżyniera", L"Nagrany głos: strategia, auta obok, flagi i żarty. Działa bez internetu.");
        const float w = (CW - 12) / 2.f;
        toggle(L, 106, w, L"Inżynier mówi", L"Boks, paliwo, pozycje, kary", g_voiceOn, ID_VOICE);
        toggle(L + w + 12, 106, w, L"Auta przy boku", L"Po lewej, po prawej, czysto", g_spotterOn, ID_SPOTTER);
        toggle(L, 170, w, L"Sygnał przy LIFT", L"Krótki dźwięk, kiedy puścić gaz", g_beepOn, ID_BEEP);
        toggle(L + w + 12, 170, w, L"Efekt radia", L"Brzmi jak radio zespołu", g_voice.radio, ID_RADIO);
        label(L, 250, L"TON GŁOSU"); float x = L;
        for (int i = 0; i < (int)ARRAYSIZE(TONES); i++) x = choice(x, 274, TONES[i].label, TONES[i].semitones == g_voice.tone, ID_TONE + i);
        label(L, 328, L"POCZUCIE HUMORU"); x = L;
        for (int i = 0; i < 3; i++) x = choice(x, 352, HUMOR[i], i == g_joker.level, ID_HUMOR + i);
        label(L, 406, L"GŁOŚNOŚĆ"); slider(L, 428, CW, L"Inżynier i AI", g_voice.volume, ID_SLIDE);
        toggle(L, 480, CW, L"Użyj głosu Windows", L"Zamiast nagranego. Wymaga polskiego głosu w systemie.", g_voice.useWindows, ID_WINVOICE);
        button(L, 556, L"Posłuchaj", ID_TEST, true);
    }
    void brains() {
        head(L"Sztuczna inteligencja", L"Kto odpowiada na pytania i wymyśla komentarze.");
        static const struct { const wchar_t *name, *sub; struct { int model; const wchar_t* t; } o[3]; } G[] = {
            {L"Claude z abonamentu", L"Pro lub Max, przez Claude Code. Szuka też w internecie.", {{6, L"Haiku: szybki"}, {5, L"Sonnet"}, {4, L"Opus: mądry"}}},
            {L"Groq", L"Darmowy, z dziennym limitem", {{2, L"GPT-OSS 120B"}, {3, L"Qwen 3.8"}, {-1, L""}}},
            {L"Claude przez API", L"Płatny za użycie, własny klucz", {{1, L"Haiku: tani"}, {0, L"Opus"}, {-1, L""}}}};
        for (int g = 0; g < 3; g++) {
            const float y = 104 + g * 68.f;
            const bool mine = G[g].o[0].model == g_aiModel || G[g].o[1].model == g_aiModel || G[g].o[2].model == g_aiModel;
            box(L, y, CW, 60, 10, mine ? blend(CARD, g_accent, 14) : CARD);
            text(L + 18, y + 7, 340, 26, H2, WHITE, G[g].name); text(L + 18, y + 33, 380, 20, SMALL, DIM, G[g].sub);
            float x = R - 14; for (const auto& o : G[g].o) if (o.model >= 0) x -= wide(LABEL, o.t) + 34;
            for (const auto& o : G[g].o) if (o.model >= 0) x = choice(x + 0, y + 14, o.t, o.model == g_aiModel, ID_MODEL + o.model);
        }
        label(L, 318, L"KIEDY SIĘ ODZYWA"); float x = L;
        static const wchar_t* const WHEN[AI_MODES] = {L"Wyłączone", L"Tylko gdy pytam", L"Też co 3 okrążenia", L"Też co okrążenie"};
        for (int i = 0; i < AI_MODES; i++) x = choice(x, 342, WHEN[i], i == g_aiMode, ID_AIMODE + i);
        const Status s = brain(); const auto& m = MODELS[g_aiModel];
        box(L, 394, CW, 104, 10, CARD);
        box(L + 18, 416, 8, 8, 4, s.c); text(L + 34, 406, 400, 28, H2, WHITE, s.t);
        wchar_t b[128] = L"";
        if (const char* u = g_ai.planUsed; u && m.who == CLAUDE_PLAN) _snwprintf(b, 128, L"Ostatnio odpowiadał %hs, po %.1f s", u, g_ai.planMs / 1000.0);
        text(L + 300, 406, CW - 318, 28, SMALL, DIM, b, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
        x = L + 16;
        if (m.who == CLAUDE_PLAN) { x = button(x, 448, L"Zaloguj do Claude", ID_LOGIN, plan == 0); x = button(x, 448, L"Sprawdź, czy działa", ID_KEY); }
        else x = button(x, 448, m.who == GROQ ? L"Klucz Groq (darmowy)" : L"Klucz Claude", ID_KEY, !g_ai.hasKey(m.who));
        x = button(x, 448, L"Powiedz coś", ID_AITEST);
        if (!g_aiError.empty()) button(x, 448, L"Pokaż błąd", ID_AIERR);
        x = button(L, 514, g_ai.voiceInstalled() ? L"Pobierz głos AI jeszcze raz" : L"Pobierz głos AI (130 MB)", ID_GETVOICE, !g_ai.voiceInstalled());
        button(x, 514, g_ai.earsInstalled() ? L"Pobierz rozumienie mowy jeszcze raz" : L"Pobierz rozumienie mowy (470 MB)", ID_EARS, !g_ai.earsInstalled());
        text(L, 566, CW, 70, SMALL, FAINT, L"Do AI trafia tekst pytania, ostatnie wypowiedzi i, na torze, dane z auta i sesji. Nagranie głosu nie opuszcza komputera, a nazwisk kierowców nie wysyłamy. Claude może sam wyszukać coś w internecie, gdy pytasz o świeże informacje.", DT_WORDBREAK);
    }
    void settings() {
        head(L"Ustawienia", L"Zachowanie programu i wygląd.");
        toggle(L, 106, CW, L"Uruchamiaj razem z Windows", L"Bez otwierania tego okna, overlay czeka przy zegarze na grę", autostart(), ID_AUTOSTART);
        toggle(L, 170, CW, L"Ukryj panele, gdy gra nie jest na wierzchu", L"Po przełączeniu na inny program panele znikają", g_hideUnfocused, ID_FOCUS);
        toggle(L, 234, CW, L"Sprawdzaj aktualizacje sam", L"Po uruchomieniu i co 12 godzin, nigdy w trakcie jazdy", g_autoUpdate, ID_AUTOUPDATE);
        label(L, 316, L"KOLOR PRZEWODNI");
        for (int i = 0; i < ACCENTS; i++) {
            const float x = L + i * 52.f; const bool on = ACCENT[i] == g_accent, h = hit(x, 342, 40, 40, ID_ACCENT + i);
            if (on || h) box(x - 3, 339, 46, 46, 13, on ? WHITE : HOVER);
            if (on) box(x - 1, 341, 42, 42, 11, BG);
            box(x + 2, 344, 36, 36, 9, ACCENT[i]);
        }
        label(L, 412, L"PROGRAM");
        float x = button(L, 438, L"Sprawdź aktualizacje", ID_UPDATE); x = button(x, 438, L"Otwórz folder", ID_FOLDER); button(x, 438, L"Wyłącz overlay", ID_EXIT);
        label(L, 502, L"SKRÓTY");
        text(L, 526, CW, 24, BODY, WHITE, L"Ctrl+Shift+F9: ustawianie paneli myszą, kółko zmienia rozmiar");
        text(L, 552, CW, 24, BODY, WHITE, L"Ctrl+Shift+F10: przytrzymaj i mów, krótkie kliknięcie to komentarz albo żart");
    }
    void paint() {
        hits_.clear(); top_ = 0; bottom_ = H;
        box(0, 0, W, H, 0, BG); box(0, 0, SIDE, H, 0, SIDEBAR);
        box(24, 30, 6, 34, 3, g_accent); text(42, 24, 160, 30, H2, WHITE, L"LMU OVERLAY"); text(42, 48, 160, 20, SMALL, DIM, L"wersja " LMU_WVERSION);
        static const wchar_t* const NAME[PAGES] = {L"Start", L"Rozmowa", L"Panele", L"Głos inżyniera", L"Sztuczna inteligencja", L"Ustawienia"};
        for (int i = 0; i < PAGES; i++) {
            const float y = 100 + i * 46.f; const bool on = i == page_, h = hit(12, y, SIDE - 24, 40, ID_NAV + i);
            if (on || h) box(12, y, SIDE - 24, 40, 8, on ? CARD2 : CARD);
            if (on) box(12, y + 11, 4, 18, 2, g_accent);
            text(30, y, SIDE - 50, 39, BODY, on ? WHITE : DIM, NAME[i]);
        }
        const bool game = gameRunning();
        box(26, H - 41, 8, 8, 4, g_live ? GREEN : game ? BLUE : FAINT); text(42, H - 50, 160, 26, SMALL, DIM, g_live ? L"Na torze" : game ? L"Gra działa" : L"Gra wyłączona");
        switch (page_) { case START: start(); break; case TALK: talk(); break; case PANELS: panels(); break; case VOICE: voice(); break; case BRAIN: brains(); break; default: settings(); }
        GdiFlush();
    }
    // Odcisk tego, co widac: bez zmiany nie rysujemy.
    unsigned long long print() const {
        unsigned long long h = 1469598103934665603ULL;
        const auto add = [&h](unsigned long long v) { h = (h ^ v) * 1099511628211ULL; };
        add(g_live); add(gameRunning()); add(g_talk + 2); add(g_turnN); add(g_turnAt); add(g_aiError.size()); add(g_aiMode); add(g_aiModel); add(plan + 2); add(g_layout); add(g_btn.device * 1000 + g_btn.button);
        add(g_btn.learning); add(g_updateReady); add(g_ai.planMs); add(g_ai.voiceInstalled()); add(g_ai.earsInstalled()); add(g_edit);
        return h;
    }
    int at(int mx, int my) const { for (size_t i = hits_.size(); i--;) { const Hit& h = hits_[i]; if (mx >= h.x * k_ && mx < (h.x + h.w) * k_ && my >= h.y * k_ && my < (h.y + h.h) * k_) return h.id; } return 0; }
    void slide(int mx) {
        for (const Hit& h : hits_) if (h.id == drag_) {
            const int v = (int)clampd((mx / k_ - h.x - 10) / (h.w - 20) * 100 + .5, 0, 100);
            if (drag_ == ID_SLIDE) g_voice.volume = v;
            else { g_opacity = v; for (auto& p : g_panel) p.stale = true; }
        }
        redraw();
    }
    LRESULT on(HWND h, UINT m, WPARAM w, LPARAM l) {
        const int mx = (short)LOWORD(l), my = (short)HIWORD(l);
        switch (m) {
            case WM_ERASEBKGND: return 1;
            case WM_PAINT: { PAINTSTRUCT ps; const HDC dc = BeginPaint(h, &ps); if (px_) { last_ = print(); paint(); BitBlt(dc, 0, 0, w_, h_, dc_, 0, 0, SRCCOPY); } EndPaint(h, &ps); return 0; }
            case WM_TIMER: if (visible()) { if (!g_live) checkPlan(); if (print() != last_) redraw(); } return 0;
            case WM_DPICHANGED: dpi_ = LOWORD(w); fit(false); InvalidateRect(h, nullptr, FALSE); return 0;
            case WM_MOUSEMOVE: {
                if (drag_) { slide(mx); return 0; }
                if (!tracking_) { TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0}; tracking_ = TrackMouseEvent(&t) != 0; }
                const int id = at(mx, my); if (id != hover_) { hover_ = id; redraw(); }
                return 0;
            }
            case WM_MOUSELEAVE: tracking_ = false; if (hover_) { hover_ = 0; redraw(); } return 0;
            case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT && (HWND)w == h) { SetCursor(LoadCursorW(nullptr, hover_ ? IDC_HAND : IDC_ARROW)); return TRUE; } break;
            case WM_LBUTTONDOWN: {
                const int id = at(mx, my);
                if (id >= ID_SLIDE && id < ID_SLIDE + 2) { drag_ = id; SetCapture(h); slide(mx); }
                else if (id >= ID_NAV && id < ID_NAV + PAGES) go(id - ID_NAV);
                else if (id) { PostMessageW(g_main, WM_COMMAND, id, 0); if (page_ == TALK) SetFocus(edit_); }
                return 0;
            }
            case WM_LBUTTONUP: if (drag_) { const int id = drag_; drag_ = 0; ReleaseCapture(); saveSettings(); if (id == ID_SLIDE) g_voice.say(L"Radio działa. Słyszę cię dobrze.", false, g_main, WM_VOICE); } return 0;
            case WM_CAPTURECHANGED: drag_ = 0; return 0;
            case WM_CTLCOLOREDIT: SetTextColor((HDC)w, WHITE); SetBkColor((HDC)w, CARD); return (LRESULT)editBg_;
            case WM_CLOSE: PostMessageW(g_main, WM_CLOSE, 0, 0); return 0;  // prosi system lub inny program: konczymy calosc
            case WM_SYSCOMMAND:
                if ((w & 0xFFF0) != SC_CLOSE) break;                         // krzyzyk albo Alt+F4: tylko chowamy okno
                ShowWindow(h, SW_HIDE); KillTimer(h, 1);
                if (!told_) { told_ = true; g_userUntil = 0; balloon(L"Overlay działa dalej", L"Czeka na grę przy zegarze. Kliknij tam ikonę, żeby otworzyć launcher."); }
                return 0;
        }
        return DefWindowProcW(h, m, w, l);
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
    static LRESULT CALLBACK editProc(HWND h, UINT m, WPARAM w, LPARAM l);
    WNDPROC old_ = nullptr;

public:
    static constexpr int CHIPS = 4, ACCENTS = 7;
    static constexpr const wchar_t* CHIP[CHIPS] = {L"Jak jechać w deszczu, żeby nie stracić tylnej osi?", L"Opowiedz najlepszą historię z dwudziestu czterech godzin Le Mans", L"Co zmienić w aucie, gdy jest podsterowne?", L"Co dobrego zjeść przed długim wyścigiem?"};
    static constexpr COLORREF ACCENT[ACCENTS] = {RGB(0, 214, 190), RGB(62, 160, 255), RGB(150, 120, 255), RGB(255, 96, 150), RGB(255, 128, 50), RGB(255, 200, 40), RGB(120, 220, 80)};

    // Skrot w folderze Autostart: ten sam, ktory tworzy instalator.
    static std::wstring startupLink() { wchar_t p[MAX_PATH] = {}; SHGetFolderPathW(nullptr, CSIDL_STARTUP, nullptr, 0, p); return std::wstring(p) + L"\\LMU Overlay.lnk"; }
    static bool autostart() { return GetFileAttributesW(startupLink().c_str()) != INVALID_FILE_ATTRIBUTES; }
    static void setAutostart(bool on) {
        if (!on) { DeleteFileW(startupLink().c_str()); return; }
        wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        IShellLinkW* s = nullptr; IPersistFile* f = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&s))) {
            s->SetPath(exe); s->SetArguments(L"/tray"); s->SetWorkingDirectory(g_dir);
            if (SUCCEEDED(s->QueryInterface(IID_IPersistFile, (void**)&f))) { f->Save(startupLink().c_str(), TRUE); f->Release(); }
            s->Release();
        }
        CoUninitialize();
    }
};
static Launcher g_launcher;
LRESULT CALLBACK Launcher::proc(HWND h, UINT m, WPARAM w, LPARAM l) { return g_launcher.hwnd == h || !g_launcher.hwnd ? g_launcher.on(h, m, w, l) : DefWindowProcW(h, m, w, l); }
LRESULT CALLBACK Launcher::editProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && w == VK_RETURN) { PostMessageW(g_main, WM_COMMAND, ID_SEND, 0); return 0; }
    if (m == WM_CHAR && w == VK_RETURN) return 0;  // bez pikniecia
    const LRESULT r = CallWindowProcW(g_launcher.old_, h, m, w, l);
    if (m == WM_PAINT && !GetWindowTextLengthW(h)) {  // podpowiedz w pustym polu
        RECT c; GetClientRect(h, &c); c.left += 4;
        const HDC dc = GetDC(h); SelectObject(dc, g_launcher.font_[BODY]); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, FAINT);
        DrawTextW(dc, L"Napisz pytanie i naciśnij Enter", -1, &c, DT_SINGLELINE); ReleaseDC(h, dc);
    }
    if (m == WM_CHAR || m == WM_SETTEXT) InvalidateRect(h, nullptr, TRUE);
    return r;
}
