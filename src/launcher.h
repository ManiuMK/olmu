// Launcher: jedno okno, w ktorym wszystko jest na swoim miejscu. Rysowany tylko, gdy cos sie zmieni; zamkniety nie kosztuje nic.
// Wlaczany w main.cpp: korzysta z jego ustawien i wysyla te same polecenia co menu przy zegarze.
#pragma once
#include <shlobj.h>
#include <algorithm>
using std::max; using std::min;
#include <gdiplus.h>

void command(int id);

// Ikony: kreski na siatce 24x24. M = nowa linia, liczby = kolejne punkty, O = kolo (x y r).
constexpr const char* ICON[] = {
    "M4 17 4 13 6 8 12 5 18 8 20 13 20 17 M12 15 16 10 O12 15 1.5",                     // 0 pulpit
    "M12 4 21 9 12 14 3 9 12 4 M3 13 12 18 21 13",                                      // 1 warstwy
    "M3 5 21 5 21 19 3 19 3 5 M3 10 21 10 M9 10 9 19",                                  // 2 uklad
    "M4 5 20 5 20 16 11 16 6 20 6 16 4 16 4 5 M8 9 16 9 M8 12 13 12",                   // 3 rozmowa
    "M4 10 4 14 8 14 13 18 13 6 8 10 4 10 M16 9 17 12 16 15 M19 7 21 12 19 17",         // 4 glos
    "M7 7 17 7 17 17 7 17 7 7 M10 3 10 7 M14 3 14 7 M10 17 10 21 M14 17 14 21 M3 10 7 10 M3 14 7 14 M17 10 21 10 M17 14 21 14",  // 5 AI
    "M4 7 14 7 M18 7 20 7 M4 12 7 12 M11 12 20 12 M4 17 12 17 M16 17 20 17 O16 7 2 O9 12 2 O14 17 2",  // 6 ustawienia
    "M6 21 6 4 18 4 15 8 18 12 6 12",                                                   // 7 flaga
    "O12 13 7.5 M12 13 12 8.5 M12 13 15 15 M10 2.5 14 2.5",                             // 8 stoper
    "M5 20 5 5 13 5 13 20 M3 20 15 20 M7 8 11 8 M13 11 17 11 17 17 19 17 19 9 16 6",    // 9 paliwo
    "M7 4 17 4 17 10 14 14 10 14 7 10 7 4 M12 14 12 19 M8 20 16 20 M7 6 4 6 4 9 7 10 M17 6 20 6 20 9 17 10",  // 10 puchar
    "M20 12 18 7 13 4 8 5 5 9 M4 12 6 17 11 20 16 19 19 15 M5 4 5 9 10 9 M19 20 19 15 14 15",  // 11 okrazenia
    "M12 4 12 15 M7 10 12 15 17 10 M4 20 20 20",                                        // 12 pobierz
    "M5 12 10 17 19 7",                                                                 // 13 ptaszek
    "M8 5 19 12 8 19 8 5",                                                              // 14 start
    "M9 4 15 4 15 13 9 13 9 4 M6 10 6 13 9 17 15 17 18 13 18 10 M12 17 12 21",          // 15 mikrofon
    "M12 4 21 19 3 19 12 4 M12 10 12 14 M12 16.5 12 17",                                // 16 uwaga
    "M4 12 12 4 20 12 M12 4 12 20",                                                     // 17 strzalka
    "O12 12 8 O12 12 3 M12 4 12 9 M12 15 12 20 M4 12 9 12 M15 12 20 12",                // 18 opona
    "M7 3 5 8 5 19 19 19 19 8 17 3 7 3 M6 11 18 11 M8 15 9 15 M15 15 16 15",            // 19 auto
    "M7 16 5 13 7 10 11 8 15 9 18 11 19 14 17 16 7 16 M9 19 8 21 M13 19 12 21",         // 20 pogoda
    "O12 12 8.5 O12 12 4 M12 3.5 12 12 18 6",
    "M4 4 4 20 M8 7 19 7 19 11 8 11 8 7 M8 14 14 14 14 18 8 18 8 14",                   // 22-27 wyrownanie: lewo, srodek, prawo, gora, srodek, dol
    "M12 3 12 21 M6 7 18 7 18 11 6 11 6 7 M8.5 14 15.5 14 15.5 18 8.5 18 8.5 14",
    "M20 4 20 20 M5 7 16 7 16 11 5 11 5 7 M10 14 16 14 16 18 10 18 10 14",
    "M4 4 20 4 M7 8 11 8 11 19 7 19 7 8 M14 8 18 8 18 14 14 14 14 8",
    "M3 12 21 12 M7 6 11 6 11 18 7 18 7 6 M14 8.5 18 8.5 18 15.5 14 15.5 14 8.5",
    "M4 20 20 20 M7 5 11 5 11 16 7 16 7 5 M14 10 18 10 18 16 14 16 14 10",
    "M3 12 7 7 12 5.5 17 7 21 12 17 17 12 18.5 7 17 3 12 O12 12 2.6 M4 20 20 4",         // 28 ukryj
    "M12 3 12 12 M7.5 6 5 9 4.5 13 6.5 17.5 12 20 17.5 17.5 19.5 13 19 9 16.5 6",        // 29 wylacz
    "M12 5 12 19 M5 12 19 12",                                                          // 30 dodaj
    "M4 20 8 19 19 8 16 5 5 16 4 20 M14 7 17 10",                                       // 31 zmien nazwe
    "M4 7 20 7 M9 7 9 4 15 4 15 7 M6 7 7 20 17 20 18 7 M10 11 10 16 M14 11 14 16",      // 32 usun
    "M5 4 17 4 17 16 5 16 5 4 M8 20 20 20 20 8 M8 8 14 8 M8 12 12 12",                  // 33 profil
    "M6 9 12 15 18 9",                                                                  // 34 rozwin
    "M4 5 10 5 10 19 4 19 4 5 M14 5 20 5 20 19 14 19 14 5",                             // 35 rozdziel
    "M3 18 8 8 12 14 16 5 21 12",                                                       // 36 wykres
    "M5 20 5 11 M12 20 12 5 M19 20 19 14"};                                             // 37 slupki                                          // 21 radar

class Launcher {
public:
    HWND hwnd = nullptr;
    int plan = -1;                    // czy ktos jest zalogowany w Claude Code: -1 nie wiadomo, 0 nie, 1 tak
    enum Page { HOME, OVER, PLACE, TALK, VOICE, BRAIN, SETTINGS, PAGES };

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
    static void gdip() { static ULONG_PTR token = 0; if (!token) { Gdiplus::GdiplusStartupInput in; Gdiplus::GdiplusStartup(&token, &in, nullptr); } }
    bool quiet = false;               // ciche sprawdzenie logowania: bez okienek
    void checkPlan() {
        if (plan >= 0 || MODELS[g_aiModel].who != CLAUDE_PLAN || !g_ai.hasKey(CLAUDE_PLAN) || g_ai.busy()) return;
        AiJob j; j.check = true; quiet = g_ai.ask(j);
    }
    // Okienko z pytaniem o profil: ID_PNEW, ID_PREN, ID_PDEL; 0 = zamknij.
    void ask(int what) {
        ask_ = what; wrong_ = nullptr;
        SetWindowTextW(edit_, what == ID_PREN ? g_profiles.active.c_str() : L"");
        SendMessageW(edit_, EM_SETLIMITTEXT, what ? Profiles::LEN : 300, 0);
        placeEdit();
        if (what == ID_PNEW || what == ID_PREN) { SetFocus(edit_); SendMessageW(edit_, EM_SETSEL, 0, -1); } else SetFocus(hwnd);
        redraw();
    }
    bool answer() {  // true = profil sie zmienil
        if (!ask_) return false;
        if (ask_ == ID_UPDATE + 10) { ask(0); PostMessageW(g_main, WM_COMMAND, ID_UPDATE + 10, 0); return false; }
        if (ask_ == ID_PDEL) { const bool ok = g_profiles.remove(); ask(0); return ok; }
        wchar_t w[64] = {}; GetWindowTextW(edit_, w, 64);
        wrong_ = ask_ == ID_PNEW ? g_profiles.create(w) : g_profiles.rename(w);
        if (wrong_) { redraw(); return false; }
        ask(0);
        return true;
    }
    bool asking() const { return ask_ != 0; }
    void note(const wchar_t* t, COLORREF c) { note_ = t; noteC_ = c; noteUntil_ = GetTickCount64() + 7000; redraw(); }
    std::string typed() {             // tekst z pola rozmowy; czysci pole
        wchar_t w[400] = {}; char u[1300] = {};
        GetWindowTextW(edit_, w, 400);
        WideCharToMultiByte(CP_UTF8, 0, w, -1, u, 1299, nullptr, nullptr);
        SetWindowTextW(edit_, L"");
        return u;
    }

private:
    static constexpr int W = 1240, H = 790, SIDE = 212, L = 240, R = 1212, CW = R - L, BAR = 38;
    static constexpr COLORREF SIDEBAR = RGB(9, 11, 15), CARD = RGB(23, 26, 32), CARD2 = RGB(34, 38, 46), HOVER = RGB(48, 53, 64), HAIR = RGB(44, 49, 59);
    enum F { HERO, H1, NUM, H2, BODY, SMALL, LABEL, FONTS_ };
    struct Hit { float x, y, w, h; int id; };
    int page_ = HOME, hover_ = 0, drag_ = 0, pick_ = P_STAND; bool back_ = false, told_ = false, tracking_ = false;
    int grabX_ = 0, grabY_ = 0, grabW_ = 0, grabP_ = 0, guideX_ = -1, guideY_ = -1;  // guide: do czego przykleil sie przesuwany panel
    double k_ = 1; UINT dpi_ = 96;
    HFONT font_[FONTS_] = {}; int gap_[FONTS_] = {}; HWND edit_ = nullptr; HBRUSH editBg_ = nullptr;
    HDC dc_ = nullptr; HBITMAP bmp_ = nullptr; DWORD* px_ = nullptr; int w_ = 0, h_ = 0;
    std::vector<DWORD> hero_, back0_; int hw_ = 0, hh_ = 0; COLORREF heroTint_ = 0;
    Canvas pv_, thumb_[P_COUNT]; int thumbKey_[P_COUNT] = {}; Scene scene_;
    std::vector<Hit> hits_;
    unsigned long long last_ = 0;
    int ask_ = 0; const wchar_t* wrong_ = nullptr;
    const wchar_t* note_ = L""; COLORREF noteC_ = 0; ULONGLONG noteUntil_ = 0;
    float top_ = 0, bottom_ = H;      // obszar rysowania (przewijana rozmowa)

    // ---- okno ----
    void create() {
        const HINSTANCE inst = GetModuleHandleW(nullptr);
        WNDCLASSW wc{};
        wc.style = CS_DROPSHADOW;
        wc.hInstance = inst; wc.lpfnWndProc = proc; wc.lpszClassName = L"LMUOverlayLauncher";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
        RegisterClassW(&wc);
        hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"LMU Overlay", WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, 0, 0, 100, 100, nullptr, nullptr, inst, nullptr);
        if (const HMODULE m = LoadLibraryW(L"dwmapi.dll")) {  // Windows 11: zaokraglone rogi
            typedef HRESULT(WINAPI * Set)(HWND, DWORD, LPCVOID, DWORD);
            if (const Set f = (Set)(void*)GetProcAddress(m, "DwmSetWindowAttribute")) { const DWORD round = 2; f(hwnd, 33, &round, 4); }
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
        k_ = min(dpi_ / 96.0, min(mh * 0.97 / H, mw * 0.98 / W));
        w_ = (int)(W * k_); h_ = (int)(H * k_);
        SetWindowPos(hwnd, nullptr, mi.rcWork.left + (mw - w_) / 2, mi.rcWork.top + (mh - h_) / 2, w_, h_, SWP_NOZORDER | SWP_NOACTIVATE | (center ? 0 : SWP_NOMOVE));
        static const struct { int size, weight, gap; bool italic; const wchar_t* face; } D[FONTS_] = {
            {50, FW_BOLD, 0, true, L"Barlow Condensed"}, {36, FW_BOLD, 0, true, L"Barlow Condensed"}, {27, FW_BOLD, 0, true, L"Barlow Condensed"},
            {18, FW_SEMIBOLD, 0, false, L"Barlow SemiBold"}, {16, FW_MEDIUM, 0, false, L"Barlow Medium"}, {14, FW_MEDIUM, 0, false, L"Barlow Medium"}, {13, FW_SEMIBOLD, 1, false, L"Barlow SemiBold"}};
        for (int i = 0; i < FONTS_; i++) {
            if (font_[i]) DeleteObject(font_[i]);
            gap_[i] = (int)(D[i].gap * k_ + .5);
            font_[i] = CreateFontW(-(int)(D[i].size * k_ + 0.5), 0, 0, 0, D[i].weight, D[i].italic, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, 0, D[i].face);
        }
        if (dc_) { DeleteDC(dc_); DeleteObject(bmp_); }
        dc_ = CreateCompatibleDC(nullptr);
        BITMAPINFO bi{}; bi.bmiHeader = {sizeof bi.bmiHeader, w_, -h_, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        bmp_ = CreateDIBSection(dc_, &bi, DIB_RGB_COLORS, (void**)&px_, nullptr, 0);
        SelectObject(dc_, bmp_); SetBkMode(dc_, TRANSPARENT);
        hw_ = X(CW); hh_ = X(236);
        picture(41, w_, h_, back0_, 1); backdrop();
        heroTint_ = 0; hero_.clear();
        for (int& t : thumbKey_) t = 0;
        SendMessageW(edit_, WM_SETFONT, (WPARAM)font_[BODY], TRUE);
        placeEdit();
    }
    static constexpr int AW = 460, AH = 214, AX = L + (CW - AW) / 2, AY = 250;  // okienko z pytaniem
    void placeEdit() {  // jedno pole tekstowe: rozmowa albo nazwa profilu
        if (ask_) SetWindowPos(edit_, nullptr, X(AX + 38), X(AY + 87), X(AW - 76), X(24), SWP_NOZORDER);
        else SetWindowPos(edit_, nullptr, X(L + 18), X(H - 58), X(CW - 250), X(24), SWP_NOZORDER);
        ShowWindow(edit_, ask_ ? (ask_ == ID_PNEW || ask_ == ID_PREN ? SW_SHOW : SW_HIDE) : page_ == TALK ? SW_SHOW : SW_HIDE);
    }
    // Pasek na dole: co robi aktualizacja albo krotki komunikat.
    void status() {
        const LONG ph = g_update.phase; const bool load = ph == Updater::LOADING, check = ph == Updater::CHECKING && g_update.asked, say = GetTickCount64() < noteUntil_;
        if (!load && !check && !say) return;
        wchar_t b[64]; const wchar_t* t = note_;
        if (load) { _snwprintf(b, 64, g_update.percent >= 100 ? L"Pobrane, uruchamiam instalator..." : L"Pobieram nową wersję: %ld%%", (long)g_update.percent); b[63] = 0; t = b; }
        else if (check) t = L"Sprawdzam aktualizacje...";
        const float w = min((float)CW, max(340.f, wide(BODY, t) + 76)), x = L + (CW - w) / 2, y = H - 76;
        box(x - 1, y - 1, w + 2, 50, 7, HAIR); box(x, y, w, 48, 6, RGB(16, 18, 23));
        icon(x + 16, y + 14, 20, load || check ? 12 : noteC_ == GREEN ? 13 : 16, load || check ? g_accent : noteC_, 2);
        text(x + 48, y, w - 60, load ? 40.f : 47.f, BODY, WHITE, t);
        if (load) { box(x + 48, y + 36, w - 66, 4, 2, HOVER); box(x + 48, y + 36, (w - 66) * min(100L, (long)g_update.percent) / 100, 4, 2, g_accent); }
    }
    void question() {
        hits_.clear();
        box(0, 0, W, H, 0, RGB(4, 6, 9), 170);
        box(AX - 1, AY - 1, AW + 2, AH + 2, 7, HAIR); box(AX, AY, AW, AH, 6, CARD); box(AX, AY, AW, 3, 1, g_accent);
        const bool upd = ask_ == ID_UPDATE + 10;
        icon(AX + 24, AY + 22, 22, upd ? 12 : ask_ == ID_PNEW ? 30 : ask_ == ID_PREN ? 31 : 32, g_accent, 2);
        const std::wstring nv = L"Jest nowa wersja " + std::wstring(g_update.found.version.begin(), g_update.found.version.end());
        text(AX + 56, AY + 18, AW - 80, 30, H2, WHITE, upd ? nv.c_str() : ask_ == ID_PNEW ? L"Nowy profil" : ask_ == ID_PREN ? L"Zmień nazwę profilu" : L"Usunąć profil?");
        if (upd) {
            text(AX + 24, AY + 58, AW - 48, 50, BODY, DIM, L"Masz " LMU_WVERSION L". Overlay pobierze nową, zamknie się i uruchomi ponownie. Ustawienia zostaną.", DT_WORDBREAK);
            if (g_live) text(AX + 24, AY + 118, AW - 48, 22, SMALL, AMBER, L"Jesteś na torze: overlaye znikną na kilkanaście sekund.");
        } else if (ask_ == ID_PDEL) { const std::wstring t = L"„" + g_profiles.active + L"” zniknie razem ze swoim układem overlayów. Tego nie da się cofnąć."; text(AX + 24, AY + 62, AW - 48, 60, BODY, DIM, t.c_str(), DT_WORDBREAK); }
        else {
            if (ask_ == ID_PNEW) text(AX + 24, AY + 50, AW - 48, 22, SMALL, DIM, L"Zacznie jako kopia tego, co masz teraz.");
            box(AX + 24, AY + 78, AW - 48, 42, 4, wrong_ ? RED : HOVER); box(AX + 25, AY + 79, AW - 50, 40, 3, CARD);
            if (wrong_) text(AX + 24, AY + 124, AW - 48, 22, SMALL, RED, wrong_);
        }
        const wchar_t* no = upd ? L"PÓŹNIEJ" : L"ANULUJ";
        const wchar_t* ok = upd ? L"POBIERZ" : ask_ == ID_PNEW ? L"UTWÓRZ" : ask_ == ID_PREN ? L"ZAPISZ" : L"USUŃ"; const float w = wide(LABEL, ok) + 34, c = wide(LABEL, no) + 34;
        button(AX + AW - 24 - w, AY + AH - 54, ok, ID_ASK_OK, true, w); button(AX + AW - 34 - w - c, AY + AH - 54, no, ID_ASK_NO, false, c);
    }
    // Obrazek z zasobow, przeskalowany tak, by wypelnil prostokat.
    static void picture(int id, int w, int h, std::vector<DWORD>& out, float focusX) {
        out.assign((size_t)w * h, 0xFF0C0F15);
        gdip();
        const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!r) return;
        const DWORD n = SizeofResource(nullptr, r);
        const HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, n);
        if (!g) return;
        memcpy(GlobalLock(g), LockResource(LoadResource(nullptr, r)), n); GlobalUnlock(g);
        IStream* st = nullptr;
        if (CreateStreamOnHGlobal(g, TRUE, &st) != S_OK) { GlobalFree(g); return; }
        {
            Gdiplus::Bitmap img(st), dst(w, h, w * 4, PixelFormat32bppRGB, (BYTE*)out.data());
            Gdiplus::Graphics gr(&dst);
            const float iw = (float)img.GetWidth(), ih = (float)img.GetHeight();
            if (iw > 0 && ih > 0) {
                const float k = max(w / iw, h / ih), sw = w / k, sh = h / k;
                gr.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); gr.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
                gr.DrawImage(&img, Gdiplus::RectF(0, 0, (float)w, (float)h), (iw - sw) * focusX, (ih - sh) / 2, sw, sh, Gdiplus::UnitPixel);
            }
        }
        st->Release();
    }
    // Rozmyte tlo okna: przyciemnione, z ukosnym swiatlem.
    void backdrop() {
        for (int y = 0; y < h_; y++) for (int x = 0; x < w_; x++) {
            DWORD& p = back0_[(size_t)y * w_ + x];
            const float v = 0.34f + 0.16f * (1 - (float)y / h_), d = std::fmod((x + y * 0.55f) / (float)k_ + 2000, 520.f);
            const float s = v + (d < 190 ? 0.045f : 0);
            const auto c = [&](int sh, int base) { return (DWORD)min(255.f, ((p >> sh) & 255) * s + base); };
            p = c(16, 11) << 16 | c(8, 13) << 8 | c(0, 17);
        }
    }
    // Pas na aucie przyjmuje kolor przewodni.
    void tintHero() {
        if (heroTint_ == (g_accent | 0x1000000)) return;
        heroTint_ = g_accent | 0x1000000;
        picture(40, hw_, hh_, hero_, 1);
        if (g_accent == ACCENT[0]) return;
        for (DWORD& p : hero_) {
            const int r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255;
            const int m = min(g, b) - r;
            if (m < 26 || g < b * 7 / 10 || b < g * 6 / 10 || g + 18 < b) continue;  // tylko turkus
            const float t = min(1.f, (m - 26) / 40.f), lum = max(g, b) / 214.f;
            const auto mixc = [&](int o, int a) { return (DWORD)min(255.f, o * (1 - t) + (r * .5f + a * lum) * t); };
            p = mixc(r, GetRValue(g_accent)) << 16 | mixc(g, GetGValue(g_accent)) << 8 | mixc(b, GetBValue(g_accent));
        }
    }
    void go(int p) { if (ask_) ask(0); page_ = p; hover_ = 0; ShowWindow(edit_, p == TALK ? SW_SHOW : SW_HIDE); if (p == TALK && visible()) SetFocus(edit_); redraw(); }
    int X(double v) const { return (int)std::floor(v * k_ + 0.5); }

    // ---- rysowanie ----
    static DWORD mixPx(DWORD o, DWORD d, int m) {  // m: 0..256
        const DWORD rb = o & 0xFF00FF, g = o & 0xFF00;
        return ((rb + (((d & 0xFF00FF) - rb) * m >> 8)) & 0xFF00FF) | ((g + (((d & 0xFF00) - g) * m >> 8)) & 0xFF00);
    }
    static DWORD conv(COLORREF c) { return GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c); }
    void box(float x, float y, float w, float h, float r, COLORREF c, int a = 255) {
        GdiFlush();
        const float k = (float)k_, x0 = x * k, y0 = y * k, x1 = (x + w) * k, y1 = (y + h) * k; r *= k;
        const DWORD d = conv(c);
        const int t = max(0, (int)(max(y, top_) * k)), b = min(h_, (int)std::ceil(min(y + h, bottom_) * k)), l = max(0, (int)x0), e = min(w_, (int)std::ceil(x1));
        for (int py = t; py < b; py++) for (int q = l; q < e; q++) {
            const float cx = q + .5f, cy = py + .5f, ex = max(max(x0 + r - cx, cx - x1 + r), 0.f), ey = max(max(y0 + r - cy, cy - y1 + r), 0.f);
            const float in = min(min(min(cx - x0, x1 - cx), min(cy - y0, y1 - cy)) + .5f, ex > 0 && ey > 0 ? r - std::sqrt(ex * ex + ey * ey) + .5f : 1.f);
            if (in <= 0) continue;
            DWORD& o = px_[(size_t)py * w_ + q];
            const int m = (int)(min(in, 1.f) * 256) * a / 255;
            o = m >= 256 ? d : mixPx(o, d, m);
        }
    }
    // Rownoleglobok pochylony jak kursywa: s = przesuniecie gory w prawo.
    void slant(float x, float y, float w, float h, float s, COLORREF c, int a = 255) {
        GdiFlush();
        const float k = (float)k_; const DWORD d = conv(c);
        for (int py = max(0, (int)(y * k)); py < min(h_, (int)std::ceil((y + h) * k)); py++) {
            const float off = s * k * (1 - (py + .5f - y * k) / (h * k)), x0 = x * k + off, x1 = x0 + w * k;
            for (int q = max(0, (int)x0); q < min(w_, (int)std::ceil(x1)); q++) {
                const float in = min(min(q + .5f - x0, x1 - q - .5f) + .5f, 1.f);
                if (in > 0) { DWORD& o = px_[(size_t)py * w_ + q]; o = mixPx(o, d, (int)(in * 256) * a / 255); }
            }
        }
    }
    void seg(float x1, float y1, float x2, float y2, float th, COLORREF c, int a = 255) {
        const float k = (float)k_, r = th * k / 2; x1 *= k; y1 *= k; x2 *= k; y2 *= k;
        const float dx = x2 - x1, dy = y2 - y1, len = dx * dx + dy * dy; const DWORD d = conv(c);
        for (int y = max(0, (int)(min(y1, y2) - r - 1)); y < min(h_, (int)(max(y1, y2) + r + 2)); y++)
            for (int x = max(0, (int)(min(x1, x2) - r - 1)); x < min(w_, (int)(max(x1, x2) + r + 2)); x++) {
                const float px = x + .5f - x1, py = y + .5f - y1, t = len > 0 ? max(0.f, min(1.f, (px * dx + py * dy) / len)) : 0, ex = px - t * dx, ey = py - t * dy;
                const float in = min(1.f, r + .5f - std::sqrt(ex * ex + ey * ey));
                if (in > 0) { DWORD& o = px_[(size_t)y * w_ + x]; o = mixPx(o, d, (int)(in * 256) * a / 255); }
            }
    }
    void icon(float x, float y, float size, int which, COLORREF c, float th = 1.7f) {
        GdiFlush();
        const float u = size / 24; float px = 0, py = 0; bool pen = false;
        for (const char* s = ICON[which]; *s;) {
            if (*s == ' ') { s++; continue; }
            if (*s == 'M') { pen = false; s++; continue; }
            char* e;
            if (*s == 'O') {
                const float cx = strtof(s + 1, &e), cy = strtof(e, &e), r = strtof(e, &e); s = e;
                const int n = r > 5 ? 28 : 14;
                for (int i = 0; i < n; i++) { const float a = i * 6.2832f / n, b = (i + 1) * 6.2832f / n; seg(x + (cx + r * std::cos(a)) * u, y + (cy + r * std::sin(a)) * u, x + (cx + r * std::cos(b)) * u, y + (cy + r * std::sin(b)) * u, th, c); }
                pen = false; continue;
            }
            const float nx = strtof(s, &e), ny = strtof(e, &e);
            if (e == s) break;
            s = e;
            if (pen) seg(x + px * u, y + py * u, x + nx * u, y + ny * u, th, c);
            px = nx; py = ny; pen = true;
        }
    }
    void image(const std::vector<DWORD>& im, int iw, int ih, float x, float y) {
        GdiFlush();
        const int x0 = X(x), y0 = X(y);
        for (int r = 0; r < ih && y0 + r < h_; r++) memcpy(px_ + (size_t)(y0 + r) * w_ + x0, im.data() + (size_t)r * iw, (size_t)min(iw, w_ - x0) * 4);
    }
    void blend(const Canvas& c, int x0, int y0, int fade = 256) {  // gotowy panel z przezroczystoscia
        GdiFlush();
        const DWORD* s = c.pixels();
        if (!s) return;
        for (int y = max(0, -y0); y < c.height() && y0 + y < h_; y++) for (int x = max(0, -x0); x < c.width() && x0 + x < w_; x++) {
            DWORD p = s[(size_t)y * c.width() + x];
            if (fade < 256) p = ((p & 0xFF00FF) * fade >> 8 & 0xFF00FF) | ((p >> 8 & 0xFF00FF) * fade & 0xFF00FF00);
            const DWORD inv = 256 - (p >> 24); DWORD& o = px_[(size_t)(y0 + y) * w_ + x0 + x];
            o = (p & 0xFFFFFF) + (((o & 0xFF00FF) * inv >> 8 & 0xFF00FF) | ((o & 0xFF00) * inv >> 8 & 0xFF00));
        }
    }
    float text(float x, float y, float w, float h, F f, COLORREF c, const wchar_t* t, UINT how = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS) {
        RECT r{X(x), X(y), X(x + w), X(y + h)};
        SelectObject(dc_, font_[f]); SetTextCharacterExtra(dc_, gap_[f]); SetTextColor(dc_, c);
#ifdef AUDYT
        if (!(how & DT_CALCRECT) && *t) {
            const int room = r.right - r.left; TEXTMETRICW tm; GetTextMetricsW(dc_, &tm);
            if (how & DT_WORDBREAK) { RECT q{0, 0, room, 10}; DrawTextW(dc_, t, -1, &q, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX); if (y >= top_ && y < bottom_) audytNapis(t, r.left, r.top, r.left + min((int)q.right, room), r.top + q.bottom, q.bottom - (r.bottom - r.top)); }
            else { const int full = spacedWidth(dc_, t, (int)wcslen(t), gap_[f]), wd = how & DT_END_ELLIPSIS ? min(full, room) : full, xx = how & DT_RIGHT ? r.right - wd : how & DT_CENTER ? r.left + (room - wd) / 2 : r.left, m = how & DT_VCENTER ? (r.top + r.bottom) / 2 : r.top + tm.tmHeight / 2, hh = (int)(tm.tmAscent * .36);
                audytNapis(t, xx, m - hh, xx + wd, m + hh, wd - room); }
        }
#endif
        if (gap_[f] && !(how & (DT_WORDBREAK | DT_CALCRECT))) { spacedText(dc_, t, r, how, gap_[f]); return h; }
        if (!(how & (DT_END_ELLIPSIS | DT_WORDBREAK | DT_CALCRECT))) how |= DT_NOCLIP;  // krotki napis nigdy nie jest ucinany
        DrawTextW(dc_, t, -1, &r, how | DT_NOPREFIX);
        return (float)((r.bottom - r.top) / k_);
    }
    float wide(F f, const wchar_t* t) const {
        SelectObject(dc_, font_[f]); SetTextCharacterExtra(dc_, gap_[f]);
        return (float)(spacedWidth(dc_, t, (int)wcslen(t), gap_[f]) / k_);
    }
    float tall(F f, const wchar_t* t, float w) { return text(0, 0, w, 10, f, 0, t, DT_WORDBREAK | DT_CALCRECT); }
    bool hit(float x, float y, float w, float h, int id) { hits_.push_back({x, y, w, h, id}); return hover_ == id; }
    static COLORREF mixc(COLORREF a, COLORREF b, int m) {  // m: 0..100 udzialu b
        return RGB((GetRValue(a) * (100 - m) + GetRValue(b) * m) / 100, (GetGValue(a) * (100 - m) + GetGValue(b) * m) / 100, (GetBValue(a) * (100 - m) + GetBValue(b) * m) / 100);
    }
    void card(float x, float y, float w, float h, const wchar_t* title = nullptr, int ic = -1) {
        box(x, y, w, h, 4, CARD, 236);
        if (!title) return;
        if (ic >= 0) icon(x + 16, y + 13, 18, ic, g_accent);
        text(x + (ic >= 0 ? 42 : 18), y + 11, w - 60, 22, LABEL, WHITE, title);
        box(x + 16, y + 42, w - 32, 1, 0, HAIR);
    }
    void head(const wchar_t* t, const wchar_t* sub) {
        slant(L, 57, 6, 28, 7, g_accent); slant(L + 10, 57, 3, 28, 7, g_accent, 120);
        text(L + 26, 48, CW, 44, H1, WHITE, t); text(L, 92, CW, 22, BODY, DIM, sub);
    }
    float button(float x, float y, const wchar_t* t, int id, bool main = false, float w = 0, int ic = -1) {
        const float iw = ic >= 0 ? 24.f : 0;
        if (!w) w = wide(LABEL, t) + 34 + iw;
        const bool on = hit(x, y, w, 36, id);
        box(x, y, w, 36, 3, main ? mixc(g_accent, WHITE, on ? 22 : 0) : on ? HOVER : CARD2);
        const COLORREF ink = main ? SIDEBAR : WHITE;
        const float tw = wide(LABEL, t), tx = x + (w - tw - iw) / 2;
        if (ic >= 0) icon(tx - 2, y + 9, 18, ic, ink, 2);
        text(tx + iw, y, tw + 8, 35, LABEL, ink, t, DT_SINGLELINE | DT_VCENTER);
        return x + w + 10;
    }
    void knob(float x, float y, bool on) { box(x, y, 40, 22, 11, on ? g_accent : HOVER); box(x + (on ? 21 : 3), y + 3, 16, 16, 8, on ? SIDEBAR : DIM); }
    void toggle(float x, float y, float w, const wchar_t* t, const wchar_t* sub, bool on, int id) {
        box(x, y, w, 58, 4, hit(x, y, w, 58, id) ? CARD2 : CARD, 240);
        if (on) box(x, y, 3, 58, 0, g_accent);
        text(x + 18, y + 8, w - 90, 22, H2, WHITE, t); text(x + 18, y + 31, w - 90, 18, SMALL, DIM, sub);
        knob(x + w - 56, y + 18, on);
    }
    float choice(float x, float y, const wchar_t* t, bool on, int id, float w = 0) {
        if (!w) w = wide(LABEL, t) + 30;
        const bool h = hit(x, y, w, 32, id);
        box(x, y, w, 32, 3, on ? g_accent : h ? HOVER : CARD2);
        text(x, y, w, 31, LABEL, on ? SIDEBAR : WHITE, t, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        return x + w + 6;
    }
    void slider(float x, float y, float w, const wchar_t* t, int value, int lo, int hi, int id, float lab = 200, const wchar_t* shown = L"%d%%") {
        wchar_t b[16]; _snwprintf(b, 16, shown, value); b[15] = 0;
        text(x, y, lab, 32, BODY, WHITE, t); text(x + w - 56, y, 56, 32, BODY, DIM, b, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
        const float sx = x + lab + 10, sw = w - lab - 84, at = sx + sw * (value - lo) / (hi - lo);
        const bool on = hit(sx - 10, y, sw + 20, 32, id) || drag_ == id;
        box(sx, y + 14, sw, 4, 2, HOVER); box(sx, y + 14, at - sx, 4, 2, g_accent); box(at - 8, y + 8, 16, 16, 8, on ? WHITE : RGB(214, 220, 230));
    }
    void label(float x, float y, const wchar_t* t) { text(x, y, CW, 20, LABEL, DIM, t); }

    // ---- dane ----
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
    static Status talkState() {
        return g_talk == TALK_RECORD ? Status{GREEN, L"Słucham..."} : g_talk == TALK_HEAR ? Status{BLUE, L"Rozpoznaję słowa..."} : g_talk == TALK_THINK || g_talk == TALK_WAIT ? Status{BLUE, L"Zastanawiam się..."}
             : !g_ai.earsInstalled() ? Status{AMBER, L"Bez mikrofonu, można pisać"} : Status{GREEN, L"Gotowa"};
    }
    static const Data& demo() { if (!g_demo.count) makeDemo(g_demo); return g_demo; }

    // ---- pulpit ----
    void stat(float x, float w, int ic, const wchar_t* name, const wchar_t* value, COLORREF c) {
        icon(x + 18, 316, 26, ic, g_accent, 2);
        text(x + 56, 306, w - 60, 20, LABEL, DIM, name); text(x + 56, 324, w - 60, 32, NUM, c, value);
    }
    void row(float x, float y, float w, const wchar_t* name, Status s, const wchar_t* act, int id, bool main) {
        const bool ok = s.c == GREEN;
        box(x, y + 7, 22, 22, 3, ok ? g_accent : s.c == FAINT ? HOVER : s.c, ok ? 255 : 230);
        icon(x + 3, y + 10, 16, ok ? 13 : 16, SIDEBAR, 2.2f);
        const float bw = act ? wide(LABEL, act) + 34 : 0, tw = w - bw - 42;
        text(x + 34, y + 1, tw, 19, H2, WHITE, name); text(x + 34, y + 20, tw, 17, SMALL, ok ? DIM : s.c == FAINT ? DIM : s.c, s.t);
        if (act) { button(x + w - bw, y, act, id, main, bw); }
    }
    void home() {
        const bool game = gameRunning(), voice = g_ai.voiceInstalled(), ears = g_ai.earsInstalled(); const Status b = brain();
        const int left = !voice + !ears + (b.c == AMBER || b.c == RED);
        tintHero(); image(hero_, hw_, hh_, L, 48);
        for (int i = 0; i < 9; i++) slant(L + 28 + i * 9.f, 72, 5, 5, 2, g_accent, 255 - i * 24);
        text(L + 28, 84, 420, 56, HERO, WHITE, g_live ? L"JESTEŚ NA TORZE" : game ? L"GRA DZIAŁA" : left ? L"PRAWIE GOTOWE" : L"GOTOWE DO JAZDY");
        wchar_t s[90];
        if (left) _snwprintf(s, 90, left == 1 ? L"Została jedna rzecz do ustawienia. Znajdziesz ją niżej." : L"Zostały %d rzeczy do ustawienia. Znajdziesz je niżej.", left);
        text(L + 28, 142, 400, 44, BODY, RGB(196, 204, 216), g_live ? L"Overlaye są na ekranie. Miłej jazdy." : game ? L"Wsiądź do auta, a overlaye pojawią się same." : left ? s : L"W grze włącz raz: Settings > Gameplay > Enable Plugins i ustaw obraz na Borderless.", DT_WORDBREAK);
        float x = L + 28;
        if (!game) x = button(x, 216, L"URUCHOM GRĘ", ID_GAME, true, 0, 14);
        button(x, 216, L"USTAW OVERLAYE", ID_NAV + PLACE, game, 0, 2);

        // Pasek z danymi ostatniego przejazdu.
        const View& v = g_data.v; const bool has = g_haveView && v.cars > 0;
        box(L, 296, CW, 66, 4, CARD, 236);
        wchar_t a[5][32]; lapText(*(wchar_t(*)[16])a[2], has ? v.best : 0);
        if (has) {
            _snwprintf(a[0], 32, L"P%d / %d", v.classPlace, v.classCars); _snwprintf(a[1], 32, L"%d", v.lap);
            _snwprintf(a[3], 32, v.fuelLap > 0 ? L"%.2f L" : L"–", v.fuelLap); _snwprintf(a[4], 32, L"%.0f° / %.0f°", g_data.info.mTrackTemp, g_data.info.mAmbientTemp);
        } else for (int i : {0, 1, 3, 4}) wcscpy(a[i], L"–");
        static const struct { int ic; const wchar_t* n; } ST[5] = {{10, L"POZYCJA"}, {11, L"OKRĄŻENIE"}, {8, L"NAJLEPSZE"}, {9, L"PALIWO / OKR."}, {20, L"TOR / POW."}};
        for (int i = 0; i < 5; i++) { const float w = CW / 5.f; stat(L + i * w, w, ST[i].ic, ST[i].n, a[i], has ? i == 2 && v.best > 0 ? PURPLE : WHITE : FAINT); if (i) box(L + i * w, 310, 1, 38, 0, HAIR); }

        // Co jest gotowe.
        const float lw = 430, y0 = 374;
        card(L, y0, lw, 388, L"STAN PROGRAMU", 13);
        const auto& m = MODELS[g_aiModel]; const bool noKey = !g_ai.hasKey(m.who), login = m.who == CLAUDE_PLAN && !noKey && plan == 0;
        row(L + 16, y0 + 56, lw - 32, L"Sztuczna inteligencja", b.c == GREEN ? Status{GREEN, m.label} : b, login ? L"ZALOGUJ" : noKey ? L"USTAW" : L"ZMIEŃ", login ? ID_LOGIN : noKey ? ID_KEY : ID_NAV + BRAIN, login || noKey);
        row(L + 16, y0 + 110, lw - 32, L"Głos AI", voice ? Status{GREEN, L"Zainstalowany"} : Status{AMBER, L"Do pobrania, 130 MB"}, voice ? nullptr : L"POBIERZ", ID_GETVOICE, true);
        row(L + 16, y0 + 164, lw - 32, L"Rozumienie mowy", ears ? Status{GREEN, L"Zainstalowane"} : Status{AMBER, L"Do pobrania, 470 MB"}, ears ? nullptr : L"POBIERZ", ID_EARS, true);
        row(L + 16, y0 + 218, lw - 32, L"Przycisk rozmowy", {GREEN, g_btn.device ? L"Przypisany: przytrzymaj i mów" : L"Ctrl+Shift+F10: przytrzymaj i mów"}, L"ROZMOWA", ID_NAV + TALK, false);
        row(L + 16, y0 + 272, lw - 32, L"Układ overlayów", {GREEN, g_autoLayout ? L"Zmienia się sam z sesją" : LAYOUT_DEF[g_layout].label}, L"WYBIERZ", ID_NAV + OVER, false);
        row(L + 16, y0 + 326, lw - 32, L"Wersja " LMU_WVERSION, g_updateFound ? Status{AMBER, L"Jest nowa wersja"} : Status{GREEN, g_autoUpdate ? L"Aktualizacje znajdują się same" : L"Aktualizacje sprawdzasz ręcznie"}, g_updateFound ? L"POBIERZ" : L"SPRAWDŹ", ID_UPDATE, g_updateFound);
        pace(L + lw + 12, y0, CW - lw - 12, 388);
    }
    // Wykres tempa: czasy okrazen tej sesji.
    void pace(float x, float y, float w, float h) {
        card(x, y, w, h, L"TEMPO W TEJ SESJI", 8);
        static const LapDot SAMPLE[] = {{1, 241.9, true}, {2, 239.4, true}, {3, 238.8, true}, {4, 238.2, true}, {5, 241.0, false}, {6, 238.5, true}, {7, 237.9, true}, {8, 238.4, true}, {9, 238.1, true}, {10, 238.6, true}};
        const bool real = g_laps.size() > 1;
        const LapDot* p = real ? g_laps.data() : SAMPLE; const int n = real ? (int)g_laps.size() : 10;
        double best = 1e9, sum = 0; int good = 0;
        for (int i = 0; i < n; i++) if (p[i].ok && p[i].time > 0) { best = min(best, p[i].time); sum += p[i].time; good++; }
        if (!good) best = p[0].time;
        const double hi = best * 1.028, lo = best - (hi - best) * .16;
        const float gx = x + 74, gw = w - 98, gy = y + 62, gh = h - 134;
        const int dim = real ? 255 : 90;
        wchar_t b[16];
        for (int i = 0; i < 5; i++) {
            const float ly = gy + gh * i / 4.f; const double t = hi - (hi - lo) * i / 4;
            box(gx, ly, gw, 1, 0, HAIR);
            const int ms = (int)(t * 10 + .5); _snwprintf(b, 16, L"%d:%02d.%d", ms / 600, ms / 10 % 60, ms % 10);
            text(x + 10, ly - 10, 54, 20, SMALL, real ? DIM : FAINT, b, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
        }
        const auto py = [&](double t) { return gy + gh * (float)clampd((hi - t) / (hi - lo), 0, 1); };
        const float step = gw / n;
        for (float q = gx; q < gx + gw; q += 12) box(q, py(best), 7, 1.5f, 0, PURPLE, dim);
        int over = -1;
        for (int i = 0; i < n; i++) {
            const float cx = gx + (i + .5f) * step, top = py(p[i].time);
            if (real && hit(gx + i * step, gy - 8, step, gh + 34, ID_LAPS + i)) { over = i; box(gx + i * step, gy, step, gh, 0, WHITE, 14); }
            const bool isBest = p[i].ok && p[i].time <= best + 5e-4;
            const COLORREF c = !p[i].ok ? RED : isBest ? PURPLE : g_accent;
            const float bw = min(26.f, step * .56f);
            box(cx - bw / 2, top, bw, gy + gh - top, 2, c, dim * 70 / 255);
            box(cx - bw / 2, top, bw, 3, 1, c, dim);
            if (n <= 20 || i % 5 == 0) { _snwprintf(b, 16, L"%d", p[i].lap); text(cx - 16, gy + gh + 6, 32, 18, SMALL, real ? DIM : FAINT, b, DT_SINGLELINE | DT_CENTER); }
        }
        const float fy = y + h - 42;
        if (!real) { box(x + w / 2 - 176, gy + gh / 2 - 22, 352, 44, 4, SIDEBAR, 235); text(x + w / 2 - 176, gy + gh / 2 - 22, 352, 43, BODY, WHITE, L"Wykres pojawi się po dwóch okrążeniach", DT_SINGLELINE | DT_VCENTER | DT_CENTER); }
        else {
            lapText(b, best); text(x + 18, fy, 90, 26, LABEL, DIM, L"NAJLEPSZE"); text(x + 110, fy, 110, 25, NUM, PURPLE, b);
            lapText(b, good ? sum / good : 0); text(x + 230, fy, 90, 26, LABEL, DIM, L"ŚREDNIE"); text(x + 306, fy, 110, 25, NUM, WHITE, b);
        }
        if (over >= 0) {
            const float tx = min(gx + over * step + step, x + w - 176), ty = gy + 6; wchar_t d[40];
            box(tx, ty, 164, 62, 4, SIDEBAR, 245); box(tx, ty, 164, 2, 0, g_accent);
            _snwprintf(d, 40, p[over].ok ? L"OKRĄŻENIE %d" : L"OKRĄŻENIE %d, NIEWAŻNE", p[over].lap); text(tx + 12, ty + 8, 150, 18, LABEL, p[over].ok ? DIM : RED, d);
            lapText(b, p[over].time); text(tx + 12, ty + 28, 100, 28, NUM, WHITE, b); _snwprintf(d, 40, L"%+.2f", p[over].time - best); text(tx + 90, ty + 28, 62, 28, SMALL, DIM, d, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
        }
    }

    // ---- overlaye ----
    struct Info { int p, ic; const wchar_t *name, *about; };
    static constexpr int GROUPS = 4;
    static const Info* group(int g, const wchar_t*& title, int& n) {
        static const Info A[] = {{P_MAIN, 8, L"Delta i flagi", L"Różnica do najlepszego okrążenia, przewidywany czas, flagi i kary."}, {P_DASH, 0, L"Deska", L"Bieg, prędkość, obroty, kontrolki, energia, bateria i ustawienia z kierownicy."},
                                 {P_COMBO, 18, L"Deska z oponami", L"Deska i opony w jednym, zamiast dwóch osobnych."},
                                 {P_INPUT, 36, L"Telemetria", L"Wykres pedałów i kierownicy razem z inputami."}, {P_TRACE, 36, L"Wykres", L"Przebieg gazu, hamulca i kierownicy z ostatnich sekund."},
                                 {P_BARS, 37, L"Inputy", L"Sprzęgło, hamulec i gaz w procentach oraz skręt kierownicy."}, {P_LIFT, 17, L"Pasek LIFT", L"Odlicza metry do puszczenia gazu. Widać go tylko, gdy oszczędzanie skreśla postój."}};
        static const Info B[] = {{P_SESSION, 8, L"Sesja", L"Czas do końca, pozycja w klasie i ogólnie, okrążenie, limity toru i godzina."}, {P_STAND, 10, L"Klasyfikacja", L"Wszystkie klasy: awans od startu, opony, energia, czasy, strata i odstęp."}, {P_REL, 19, L"Auta w pobliżu", L"Kto jest przed i za tobą, z oponami, energią, karami i odstępem."},
                                 {P_RADAR, 21, L"Radar", L"Auta tuż obok, widziane z góry. Pojawia się, gdy ktoś jest blisko."}, {P_PITOUT, 7, L"Po postoju", L"Na której pozycji i między kim wyjedziesz, gdybyś teraz zjechał do boksu."}};
        static const Info C[] = {{P_FUEL, 9, L"Paliwo i energia", L"Zużycie, zasięg, ile dolać do mety i ile oszczędzić na okrążenie więcej."}, {P_STRAT, 7, L"Strategia", L"Kiedy zjechać, co ustawić w boksie, fuel ratio i cel oszczędzania."},
                                 {P_TYRES, 18, L"Opony", L"Temperatury, zużycie, stan na mecie, ciśnienie, hamulce."}, {P_DAMAGE, 16, L"Uszkodzenia", L"Wgniecenia, aerodynamika i zawieszenie. Widać je dopiero, gdy są."}};
        static const Info D[] = {{P_MAP, 11, L"Mapa toru", L"Wszystkie auta na torze. Mapa uczy się z pierwszego okrążenia."}, {P_LAPS, 8, L"Okrążenia i sektory", L"Bieżący czas, sektory w kolorach i historia okrążeń ze zużyciem."}, {P_WEATHER, 20, L"Pogoda", L"Temperatury, deszcz, przyczepność i prognoza na sesję."}};
        static const struct { const Info* p; int n; const wchar_t* t; } G[GROUPS] = {{A, 7, L"JAZDA"}, {B, 5, L"WYŚCIG"}, {C, 4, L"AUTO"}, {D, 3, L"TOR"}};
        title = G[g].t; n = G[g].n; return G[g].p;
    }
    public:
    static const Info& info(int p) { const wchar_t* t; int n; for (int g = 0; g < GROUPS; g++) { const Info* i = group(g, t, n); for (int k = 0; k < n; k++) if (i[k].p == p) return i[k]; } return *group(0, t, n); }
private:
    void fixPick() { if (!exists(pick_)) pick_ = pick_ == P_INPUT ? P_TRACE : P_INPUT; }  // po rozdzieleniu lub polaczeniu telemetrii
    float sessions(float y) {
        float x = L;
        for (int i = 0; i < LAYOUTS; i++) x = choice(x, y, LAYOUT_DEF[i].title, i == g_layout, ID_LAYOUT + i, 128);
        // Profil: caly zestaw pod wlasna nazwa.
        const std::wstring p = g_profiles.active; const float pw = min(270.f, wide(LABEL, p.c_str()) + 84); const bool ph = hit(x + 16, y, pw, 32, ID_PMENU);
        box(x + 16, y, pw, 32, 3, ph ? HOVER : CARD2); icon(x + 26, y + 7, 18, 33, g_accent, 1.7f); text(x + 52, y, pw - 82, 31, LABEL, WHITE, p.c_str()); icon(x + 16 + pw - 26, y + 8, 16, 34, DIM, 2);
        const wchar_t* a = L"AUTO"; const float aw = wide(LABEL, a) + 62;
        hit(R - aw, y, aw, 32, ID_AUTO); text(R - aw, y, aw - 52, 31, LABEL, g_autoLayout ? WHITE : DIM, a, DT_SINGLELINE | DT_VCENTER | DT_RIGHT); knob(R - 40, y + 5, g_autoLayout);
        return y + 44;
    }
    void overlays() {
        fixPick(); head(L"OVERLAYE", L"Wybierz, co widać na torze. Każda sesja ma własny zestaw.");
        const float y0 = sessions(124), lw = 262;
        box(L, y0, lw, H - 28 - y0, 4, CARD, 236);
        float y = y0 + 10;
        for (int g = 0; g < GROUPS; g++) {
            const wchar_t* t; int n; const Info* in = group(g, t, n);
            text(L + 16, y, 200, 20, LABEL, FAINT, t); y += 22;
            for (int i = 0; i < n; i++) {
                if (!exists(in[i].p)) continue;
                const bool on = in[i].p == pick_, h = hit(L + 6, y, lw - 12, 25, ID_PICK + in[i].p), en = place(in[i].p).enabled;
                if (on || h) box(L + 6, y, lw - 12, 25, 3, on ? CARD2 : HOVER, on ? 255 : 120);
                if (on) box(L + 6, y, 3, 25, 0, g_accent);
                icon(L + 18, y + 4, 18, in[i].ic, on ? g_accent : en ? DIM : FAINT, 1.6f);
                text(L + 46, y, lw - 90, 25, BODY, on ? WHITE : en ? RGB(200, 207, 218) : FAINT, in[i].name);
                box(L + lw - 28, y + 9, 8, 8, 4, en ? GREEN : HOVER);
                y += 26;
            }
            y += 3;
        }
        // Podglad: prawdziwy panel z przykladowymi danymi.
        const Info& c = info(pick_); const float px = L + lw + 12, pw = CW - lw - 12; const int more = pick_ == P_STAND ? 2 : pick_ == P_REL ? 1 : 0; const float ph = 340 - more * 32.f;
        box(px, y0, pw, ph, 4, SIDEBAR, 235);
        for (int i = 1; i < 24; i++) box(px + i * pw / 24, y0, 1, ph, 0, WHITE, 7);
        for (int i = 1; i < 13; i++) box(px, y0 + i * ph / 13, pw, 1, 0, WHITE, 7);
        text(px + 16, y0 + 10, 200, 20, LABEL, FAINT, L"PODGLĄD");
        buildPanel(pick_, scene_, demo());
        const double pk = min(k_ * 1.3, min((pw - 48) * k_ / panelW(pick_), (ph - 64) * k_ / max(1.f, scene_.h)));
        const int w = max(1, (int)(panelW(pick_) * pk)), h = max(1, (int)(DEFS[pick_].h * pk));
        pv_.resize(w, h, pk); pv_.render(scene_, (BYTE)(g_opacity * 255 / 100), false);
        blend(pv_, X(px + pw / 2) - pv_.width() / 2, X(y0 + ph / 2 + 8) - pv_.height() / 2, place(pick_).enabled ? 256 : 110);
        const float by = y0 + ph + 12;
        box(px, by, pw, H - 28 - by, 4, CARD, 236);
        icon(px + 18, by + 17, 26, c.ic, g_accent, 2); text(px + 56, by + 10, 400, 24, H2, WHITE, c.name); text(px + 56, by + 34, pw - 140, 20, SMALL, DIM, c.about);
        if (pick_ == P_TYRES || pick_ == P_COMBO) { const wchar_t* t = g_rawTyres ? L"ZWYKŁY WIDOK" : L"SUROWE DANE"; const float w = wide(LABEL, t) + 58; button(px + pw - 86 - w, by + 13, t, ID_RAW, g_rawTyres, w, 18); }
        if (pick_ == P_INPUT || pick_ == P_TRACE || pick_ == P_BARS) { const wchar_t* t = place(P_INPUT).split ? L"POŁĄCZ" : L"ROZDZIEL"; const float w = wide(LABEL, t) + 58; button(px + pw - 86 - w, by + 13, t, ID_SPLIT, false, w, 35); }
        hit(px + pw - 70, by + 14, 60, 32, ID_PANEL + pick_); knob(px + pw - 58, by + 19, place(pick_).enabled);
        box(px + 16, by + 66, pw - 32, 1, 0, HAIR);
        slider(px + 18, by + 74, pw - 36, L"Rozmiar tego overlaya", place(pick_).size, 50, 200, ID_SLIDE + 2);
        slider(px + 18, by + 106, pw - 36, L"Szerokość", place(pick_).wide, 100, WIDE_MAX, ID_SLIDE + 3);
        slider(px + 18, by + 138, pw - 36, L"Krycie tła, wszystkie", g_opacity, 0, 100, ID_SLIDE + 1);
        const Place& pp = place(pick_);
        if (pick_ == P_STAND) {
            slider(px + 18, by + 170, pw - 36, L"Kierowcy z twojej klasy", pp.rows ? pp.rows : 9, 1, OWN_MAX, ID_SLIDE + 4, 200, pp.rows ? L"%d" : L"auto");
            slider(px + 18, by + 202, pw - 36, L"Kierowcy z innych klas", pp.others, 0, OTHERS_MAX, ID_SLIDE + 5, 200, pp.others ? L"po %d" : L"ukryte");
        } else if (pick_ == P_REL) slider(px + 18, by + 170, pw - 36, L"Auta przed i za tobą", pp.rows, 1, REL_SIDE, ID_SLIDE + 6, 200, L"po %d");
        const float yb = by + 180 + more * 32.f;
        float x = button(px + 18, yb, L"USTAW NA EKRANIE", ID_NAV + PLACE, true, 0, 2);
        button(x, yb, L"SKOPIUJ ZESTAW DO INNYCH SESJI", ID_COPY);
    }

    // ---- uklad ekranu ----
    float sx_ = 0, sy_ = 0, sw_ = 0; double mini_ = 1;  // miniatura: polozenie, szerokosc i skala wzgledem ekranu
    void screen() {
        fixPick(); head(L"UKŁAD EKRANU", L"Przeciągnij overlay, kółkiem zmień rozmiar, a za lewą lub prawą krawędź rozciągnij.");
        const bool any = place(pick_).enabled; wchar_t at[80]; _snwprintf(at, 80, any ? L"WYRÓWNAJ: %ls" : L"KLIKNIJ OVERLAY, ŻEBY GO WYRÓWNAĆ", info(pick_).name); at[79] = 0;
        text(R - 420, 50, 420, 20, LABEL, any ? WHITE : DIM, at, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
        for (int a = 0; a < ALIGNS; a++) {
            const float bx = R - (ALIGNS - a) * 44.f - (a < AL_TOP ? 10 : 0) + 4; const bool h = any && hit(bx, 74, 40, 36, ID_ALIGN + a);
            box(bx, 74, 40, 36, 3, h ? HOVER : CARD2, any ? 255 : 120); icon(bx + 9, 81, 22, 22 + a, h ? g_accent : any ? WHITE : FAINT, 1.7f);
        }
        const float y0 = sessions(124); const int mw = GetSystemMetrics(SM_CXSCREEN), mh = GetSystemMetrics(SM_CYSCREEN);
        sw_ = min((float)CW, (H - 74 - y0) * mw / mh); const float sh = sw_ * mh / mw; sx_ = L + (CW - sw_) / 2; sy_ = y0; mini_ = sw_ * k_ / mw;
        box(sx_ - 4, sy_ - 4, sw_ + 8, sh + 8, 5, HOVER); tintHero();
        // Droga i niebo w tle, zeby bylo widac przezroczystosc.
        GdiFlush();
        for (int y = X(sy_); y < min(h_, X(sy_ + sh)); y++) {
            const float t = (float)((y / k_ - sy_) / sh);
            const COLORREF c = t < .46f ? mixc(RGB(52, 84, 122), RGB(150, 168, 190), (int)(t / .46f * 100)) : mixc(RGB(74, 82, 90), RGB(40, 44, 50), (int)((t - .46f) / .54f * 100));
            std::fill(px_ + (size_t)y * w_ + X(sx_), px_ + (size_t)y * w_ + X(sx_ + sw_), conv(c));
        }
        for (int i = -5; i < 6; i++) seg(sx_ + sw_ / 2 + i * 7.f, sy_ + sh * .46f, sx_ + sw_ / 2 + i * sw_ / 11, sy_ + sh - 2, i % 5 ? .8f : 2.5f, WHITE, i % 5 ? 22 : 90);
        if (drag_ >= ID_THUMB && drag_ < ID_EDGE) {  // linie pomocnicze
            const float cx = sx_ + sw_ * (guideX_ == 0 ? .008f : guideX_ == 1 ? .5f : .992f), cy = sy_ + sh * (guideY_ == 0 ? .015f : guideY_ == 1 ? .5f : .985f);
            if (guideX_ >= 0) seg(cx, sy_, cx, sy_ + sh, 1.6f, g_accent);
            if (guideY_ >= 0) seg(sx_, cy, sx_ + sw_, cy, 1.6f, g_accent);
        }
        int tag = -1; float tagX = 0, tagY = 0;  // podpis pod mysza rysujemy na koncu, zeby nic go nie zaslonilo
        for (int i = 0; i < P_MENU; i++) {
            if (!place(i).enabled || !exists(i)) continue;
            const double k = panelScale(i) * mini_; const int w = max(1, (int)(panelW(i) * k)), h = max(1, (int)(DEFS[i].h * k));
            const int key = w * 4096 + h + g_opacity * 1000003 + (int)(g_accent * 31);
            if (key != thumbKey_[i]) { thumbKey_[i] = key; buildPanel(i, scene_, demo()); thumb_[i].resize(w, h, k); thumb_[i].render(scene_, (BYTE)(g_opacity * 255 / 100), false); }
            const int x = X(sx_) + (int)(place(i).x * mini_), y = X(sy_) + (int)(place(i).y * mini_);
            blend(thumb_[i], x, y);
            const float fx = (float)(x / k_), fy = (float)(y / k_), fw = (float)(thumb_[i].width() / k_), fh = (float)(thumb_[i].height() / k_);
            if (i == pick_) { seg(fx, fy, fx + fw, fy, 1, WHITE, 150); seg(fx, fy + fh, fx + fw, fy + fh, 1, WHITE, 150); seg(fx, fy, fx, fy + fh, 1, WHITE, 150); seg(fx + fw, fy, fx + fw, fy + fh, 1, WHITE, 150); }
            const int eid = ID_EDGE + i * 2; const bool body = hit(fx, fy, fw, fh, ID_THUMB + i), eL = hit(fx - 3, fy, 8, fh, eid) || drag_ == eid, eR = hit(fx + fw - 5, fy, 8, fh, eid + 1) || drag_ == eid + 1;
            if (eL || eR) box((eL ? fx : fx + fw) - 2.5f, fy + fh * .2f, 5, fh * .6f, 2.5f, WHITE);
            if (body || eL || eR || drag_ == ID_THUMB + i) {
                seg(fx, fy, fx + fw, fy, 2, g_accent); seg(fx, fy + fh, fx + fw, fy + fh, 2, g_accent); seg(fx, fy, fx, fy + fh, 2, g_accent); seg(fx + fw, fy, fx + fw, fy + fh, 2, g_accent);
                tag = i; tagX = fx; tagY = fy > sy_ + 26 ? fy - 25 : fy + fh + 3;
            }
        }
        if (tag >= 0) {
            wchar_t b[64]; _snwprintf(b, 64, place(tag).wide > 100 ? L"%ls  %d%%  szer. %d%%" : L"%ls  %d%%", info(tag).name, place(tag).size, place(tag).wide); b[63] = 0;
            const float tw = wide(LABEL, b) + 20; tagX = max(sx_, min(tagX, sx_ + sw_ - tw));
            box(tagX, tagY, tw, 22, 3, g_accent); text(tagX + 10, tagY, tw, 21, LABEL, SIDEBAR, b);
        }
        float x = button(L, H - 60, L"USTAW NA PRAWDZIWYM EKRANIE", ID_EDIT, true, 0, 2);
        x = button(x, H - 60, L"DOMYŚLNY UKŁAD", ID_RESET, false, 0, 11); x += 14;
        text(x, H - 60, 130, 35, LABEL, DIM, L"WSZYSTKIE"); x += wide(LABEL, L"WSZYSTKIE") + 14;
        for (int i = 0; i < (int)ARRAYSIZE(SCALES); i++) { wchar_t b[8]; _snwprintf(b, 8, L"%d%%", SCALES[i]); x = choice(x, H - 58, b, SCALES[i] == g_scale, ID_SCALE + i, 60); }
    }

    // ---- rozmowa ----
    static std::wstring wideText(const std::string& s) {
        std::wstring w(s.size() + 1, 0); w.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], (int)w.size())); return w;
    }
    void talk() {
        head(L"ROZMOWA", L"Pytaj o wszystko: auto, tor, ustawienia, historię, pogodę albo co na obiad.");
        const Status s = talkState();
        box(L, 124, CW, 46, 4, CARD, 236);
        box(L + 18, 143, 8, 8, 4, s.c); text(L + 36, 124, 260, 45, H2, WHITE, s.t);
        wchar_t b[96];
        if (!g_btn.device) wcscpy(b, L"Mów: przytrzymaj Ctrl+Shift+F10"); else _snwprintf(b, 96, g_btn.device == 1 ? L"Mów: przytrzymaj klawisz (kod %d)" : L"Mów: przytrzymaj przycisk %d kierownicy", g_btn.button);
        const wchar_t* as = g_btn.learning ? L"NACIŚNIJ TERAZ PRZYCISK..." : L"PRZYPISZ PRZYCISK";
        const float aw = wide(LABEL, as) + 34, uw = g_btn.device ? wide(LABEL, L"USUŃ") + 34 : 0;
        button(R - 5 - aw, 129, as, ID_LEARN, g_btn.learning, aw);
        if (g_btn.device) button(R - 11 - aw - uw, 129, L"USUŃ", ID_UNLEARN, false, uw);
        text(L + 300, 124, CW - 322 - aw - uw, 45, BODY, DIM, b, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);

        top_ = 182; bottom_ = H - 84;
        const HRGN rg = CreateRectRgn(0, X(top_), w_, X(bottom_)); SelectClipRgn(dc_, rg); DeleteObject(rg);
        float y = bottom_ - 6;
        const auto bubble = [&](const std::wstring& t, bool me, COLORREF ink) {
            const float most = CW * .7f, h = tall(BODY, t.c_str(), most - 36) + 22, w = min(most, max(60.f, wide(BODY, t.c_str()) + 40));
            y -= h; if (y + h > top_) { const float x = me ? R - w : L; box(x, y, w, h, 6, me ? mixc(CARD, g_accent, 32) : CARD2); if (!me) box(x, y, 3, h, 1, g_accent); text(x + 18, y + 10, w - 34, h, BODY, ink, t.c_str(), DT_WORDBREAK); }
            y -= 8;
        };
        const bool busy = g_talk == TALK_THINK || g_talk == TALK_WAIT;
        if (busy) { bubble(L"...", false, DIM); bubble(wideText(g_talkAsk), true, WHITE); }
        else if (!g_aiError.empty()) bubble(L"AI nie odpowiedziało. " + wideText(g_aiError), false, AMBER);
        for (int i = g_turnN - 1; i >= 0 && y > top_; i--) { bubble(wideText(g_turns[i].answer), false, WHITE); bubble(wideText(g_turns[i].ask), true, WHITE); }
        SelectClipRgn(dc_, nullptr);
        top_ = 0; bottom_ = H;
        if (!busy && !g_turnN && g_aiError.empty()) {
            icon(L + CW / 2.f - 26, 248, 52, 3, g_accent, 2.4f);
            text(L, 312, CW, 30, H2, WHITE, L"Zapytaj głosem albo napisz. Na przykład:", DT_SINGLELINE | DT_CENTER);
            for (int i = 0; i < CHIPS; i++) { const float w = wide(LABEL, CHIP[i]) + 36; button(L + (CW - w) / 2, 352 + i * 46.f, CHIP[i], ID_ASK + i, false, w); }
        }
        box(L, H - 70, CW, 48, 4, CARD);
        const float sw = wide(LABEL, L"WYŚLIJ") + 34, mw = wide(LABEL, L"POWIEDZ") + 58;
        button(R - 6 - sw, H - 64, L"WYŚLIJ", ID_SEND, true, sw);
        if (g_ai.earsInstalled()) button(R - 12 - sw - mw, H - 64, L"POWIEDZ", ID_TALK, false, mw, 15);
    }

    // ---- glos ----
    void voice() {
        head(L"GŁOS INŻYNIERA", L"Nagrany głos: strategia, auta obok, flagi i żarty. Działa bez internetu.");
        const float w = (CW - 12) / 2.f;
        toggle(L, 128, w, L"Inżynier mówi", L"Boks, paliwo, pozycje, kary", g_voiceOn, ID_VOICE);
        toggle(L + w + 12, 128, w, L"Auta przy boku", L"Po lewej, po prawej, czysto", g_spotterOn, ID_SPOTTER);
        toggle(L, 194, w, L"Sygnał przy LIFT", L"Krótki dźwięk, kiedy puścić gaz", g_beepOn, ID_BEEP);
        toggle(L + w + 12, 194, w, L"Efekt radia", L"Brzmi jak radio zespołu", g_voice.radio, ID_RADIO);
        card(L, 266, w, 150, L"TON GŁOSU", 4); float x = L + 16, y = 324;
        for (int i = 0; i < (int)ARRAYSIZE(TONES); i++) { if (i == 3) { x = L + 16; y += 40; } x = choice(x, y, TONES[i].label, TONES[i].semitones == g_voice.tone, ID_TONE + i); }
        card(L + w + 12, 266, w, 150, L"POCZUCIE HUMORU", 3); x = L + w + 28;
        for (int i = 0; i < 3; i++) x = choice(x, 324, HUMOR[i], i == g_joker.level, ID_HUMOR + i);
        text(L + w + 28, 366, w - 32, 36, SMALL, DIM, g_joker.level ? L"Żartuje tylko w spokojnych chwilach, nigdy gdy ktoś jest obok." : L"Same konkrety, bez żartów.", DT_WORDBREAK);
        card(L, 428, CW, 108, L"GŁOŚNOŚĆ", 4); slider(L + 18, 484, CW - 36, L"Inżynier i AI", g_voice.volume, 0, 100, ID_SLIDE);
        toggle(L, 548, CW, L"Użyj głosu Windows", L"Zamiast nagranego. Wymaga polskiego głosu w systemie.", g_voice.useWindows, ID_WINVOICE);
        button(L, 622, L"POSŁUCHAJ", ID_TEST, true, 0, 14);
    }

    // ---- AI ----
    void brains() {
        head(L"SZTUCZNA INTELIGENCJA", L"Kto odpowiada na pytania i wymyśla komentarze.");
        static const struct { const wchar_t *name, *sub; struct { int model; const wchar_t* t; } o[3]; } G[] = {
            {L"Claude z abonamentu", L"Pro lub Max, przez Claude Code. Szuka też w internecie.", {{6, L"HAIKU: SZYBKI"}, {5, L"SONNET"}, {4, L"OPUS: MĄDRY"}}},
            {L"Groq", L"Darmowy, z dziennym limitem", {{2, L"GPT-OSS 120B"}, {3, L"QWEN 3.8"}, {-1, L""}}},
            {L"Claude przez API", L"Płatny za użycie, własny klucz", {{1, L"HAIKU: TANI"}, {0, L"OPUS"}, {-1, L""}}}};
        for (int g = 0; g < 3; g++) {
            const float y = 128 + g * 72.f;
            const bool mine = G[g].o[0].model == g_aiModel || G[g].o[1].model == g_aiModel || G[g].o[2].model == g_aiModel;
            box(L, y, CW, 64, 4, mine ? mixc(CARD, g_accent, 14) : CARD, 240);
            if (mine) box(L, y, 3, 64, 0, g_accent);
            text(L + 20, y + 9, 400, 24, H2, WHITE, G[g].name); text(L + 20, y + 35, 440, 18, SMALL, DIM, G[g].sub);
            float x = R - 14; for (const auto& o : G[g].o) if (o.model >= 0) x -= wide(LABEL, o.t) + 36;
            for (const auto& o : G[g].o) if (o.model >= 0) x = choice(x, y + 16, o.t, o.model == g_aiModel, ID_MODEL + o.model);
        }
        card(L, 352, CW, 106, L"KIEDY SIĘ ODZYWA", 3); float x = L + 16;
        static const wchar_t* const WHEN[AI_MODES] = {L"WYŁĄCZONE", L"TYLKO GDY PYTAM", L"TEŻ CO 3 OKRĄŻENIA", L"TEŻ CO OKRĄŻENIE"};
        for (int i = 0; i < AI_MODES; i++) x = choice(x, 408, WHEN[i], i == g_aiMode, ID_AIMODE + i);
        const Status s = brain(); const auto& m = MODELS[g_aiModel];
        box(L, 470, CW, 110, 4, CARD, 236);
        box(L + 18, 493, 8, 8, 4, s.c); text(L + 36, 482, 400, 30, H2, WHITE, s.t);
        wchar_t b[128] = L"";
        if (const char* u = g_ai.planUsed; u && m.who == CLAUDE_PLAN) _snwprintf(b, 128, L"Ostatnio odpowiadał %hs, po %.1f s", u, g_ai.planMs / 1000.0);
        text(L + 400, 482, CW - 418, 30, SMALL, DIM, b, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
        x = L + 16;
        if (m.who == CLAUDE_PLAN) { x = button(x, 528, L"ZALOGUJ DO CLAUDE", ID_LOGIN, plan == 0); x = button(x, 528, L"SPRAWDŹ, CZY DZIAŁA", ID_KEY, false, 0, 13); }
        else x = button(x, 528, m.who == GROQ ? L"KLUCZ GROQ (DARMOWY)" : L"KLUCZ CLAUDE", ID_KEY, !g_ai.hasKey(m.who));
        x = button(x, 528, L"POWIEDZ COŚ", ID_AITEST, false, 0, 4);
        if (!g_aiError.empty()) button(x, 528, L"POKAŻ BŁĄD", ID_AIERR, false, 0, 16);
        x = button(L, 594, g_ai.voiceInstalled() ? L"POBIERZ GŁOS AI JESZCZE RAZ" : L"POBIERZ GŁOS AI (130 MB)", ID_GETVOICE, !g_ai.voiceInstalled(), 0, 12);
        button(x, 594, g_ai.earsInstalled() ? L"POBIERZ ROZUMIENIE MOWY JESZCZE RAZ" : L"POBIERZ ROZUMIENIE MOWY (470 MB)", ID_EARS, !g_ai.earsInstalled(), 0, 12);
        text(L, 648, CW, 70, SMALL, DIM, L"Do AI trafia tekst pytania, ostatnie wypowiedzi i, na torze, dane z auta i sesji. Nagranie głosu nie opuszcza komputera, a nazwisk kierowców nie wysyłamy. Claude może sam wyszukać coś w internecie, gdy pytasz o świeże informacje.", DT_WORDBREAK);
    }

    // ---- ustawienia ----
    void settings() {
        head(L"USTAWIENIA", L"Zachowanie programu i wygląd.");
        toggle(L, 128, CW, L"Uruchamiaj razem z Windows", L"Bez otwierania tego okna, overlay czeka przy zegarze na grę", autostart(), ID_AUTOSTART);
        toggle(L, 194, CW, L"Ukryj overlaye, gdy gra nie jest na wierzchu", L"Po przełączeniu na inny program znikają z ekranu", g_hideUnfocused, ID_FOCUS);
        toggle(L, 260, CW, L"Sprawdzaj aktualizacje automatycznie", L"Po uruchomieniu i co 12 godzin, nigdy w trakcie jazdy", g_autoUpdate, ID_AUTOUPDATE);
        card(L, 332, CW / 2 - 6, 118, L"KOLOR LAUNCHERA", 1); card(L + CW / 2 + 6, 332, CW / 2 - 6, 118, L"TWÓJ WIERSZ W OVERLAYACH", 10);
        for (int i = 0; i < ACCENTS; i++) {
            const float x = L + CW / 2 + 24 + i * 56.f; const bool on = MINE[i] == g_me, h = hit(x, 390, 44, 44, ID_ME + i);
            if (on || h) box(x - 1, 389, 46, 46, 6, on ? WHITE : HOVER);
            if (on) box(x + 1, 391, 42, 42, 5, CARD);
            box(x + 4, 394, 36, 36, 4, MINE[i]);
        }
        for (int i = 0; i < ACCENTS; i++) {
            const float x = L + 18 + i * 56.f; const bool on = ACCENT[i] == g_accent, h = hit(x, 390, 44, 44, ID_ACCENT + i);
            if (on || h) box(x - 1, 389, 46, 46, 6, on ? WHITE : HOVER);
            if (on) box(x + 1, 391, 42, 42, 5, CARD);
            box(x + 4, 394, 36, 36, 4, ACCENT[i]);
        }
        card(L, 462, CW, 112, L"SKRÓTY KLAWISZOWE", 6);
        text(L + 18, 514, CW, 24, BODY, WHITE, L"Ctrl+Shift+F9: ustawianie overlayów na ekranie. Kółko zmienia rozmiar, boczna krawędź szerokość, Esc kończy");
        text(L + 18, 540, CW, 24, BODY, WHITE, L"Ctrl+Shift+F10: przytrzymaj i mów, krótkie kliknięcie to komentarz albo żart");
        float x = button(L, 590, L"SPRAWDŹ AKTUALIZACJE", ID_UPDATE, false, 0, 11); x = button(x, 590, L"OTWÓRZ FOLDER", ID_FOLDER); button(x, 590, L"WYŁĄCZ OVERLAY", ID_EXIT);
        text(L, 642, CW, 40, SMALL, DIM, L"Zamknięcie okna krzyżykiem nie wyłącza overlaya: zostaje przy zegarze. Kliknij tam ikonę, żeby tu wrócić.");
    }

    void paint() {
        hits_.clear(); top_ = 0; bottom_ = H;
        GdiFlush(); memcpy(px_, back0_.data(), (size_t)w_ * h_ * 4);
        box(0, 0, SIDE, H, 0, SIDEBAR, 205); box(SIDE, 0, 1, H, 0, HAIR, 160);
        // Znak programu.
        text(26, 24, 180, 36, H1, WHITE, L"LMU"); text(26 + wide(H1, L"LMU") + 6, 24, 140, 36, H1, g_accent, L"OVERLAY");
        for (int i = 0; i < 5; i++) slant(24 + i * 9.f, 62, 5, 5, 2, g_accent, 255 - i * 30);
        slant(24 + 47, 62, 112, 5, 2, g_accent);
        static const struct { const wchar_t* n; int ic; } NAV[PAGES] = {{L"PULPIT", 0}, {L"OVERLAYE", 1}, {L"UKŁAD EKRANU", 2}, {L"ROZMOWA", 3}, {L"GŁOS INŻYNIERA", 4}, {L"AI", 5}, {L"USTAWIENIA", 6}};
        for (int i = 0; i < PAGES; i++) {
            const float y = 96 + i * 46.f; const bool on = i == page_, h = hit(0, y, SIDE, 42, ID_NAV + i);
            if (on) { box(0, y, SIDE, 42, 0, WHITE, 16); box(0, y, 4, 42, 0, g_accent); }
            icon(24, y + 10, 22, NAV[i].ic, on ? g_accent : h ? WHITE : DIM, 1.8f);
            text(60, y, SIDE - 64, 41, LABEL, on || h ? WHITE : DIM, NAV[i].n);
        }
        const bool game = gameRunning();
        box(16, H - 74, SIDE - 32, 1, 0, HAIR);
        box(26, H - 50, 8, 8, 4, g_live ? GREEN : game ? BLUE : FAINT); text(44, H - 62, 150, 20, SMALL, WHITE, g_live ? L"Na torze" : game ? L"Gra działa" : L"Gra wyłączona");
        text(44, H - 44, 150, 18, SMALL, FAINT, L"wersja " LMU_WVERSION);
        // Wlasny pasek okna.
        if (hit(W - 96, 0, 48, BAR, ID_LAPS + 90)) box(W - 96, 0, 48, BAR, 0, WHITE, 24);
        if (hit(W - 48, 0, 48, BAR, ID_LAPS + 91)) box(W - 48, 0, 48, BAR, 0, RGB(200, 40, 50));
        seg(W - 78, 20, W - 66, 20, 1.5f, WHITE); seg(W - 30, 13, W - 18, 25, 1.5f, WHITE); seg(W - 18, 13, W - 30, 25, 1.5f, WHITE);
        switch (page_) { case HOME: home(); break; case OVER: overlays(); break; case PLACE: screen(); break; case TALK: talk(); break; case VOICE: voice(); break; case BRAIN: brains(); break; default: settings(); }
        status();
#ifdef AUDYT
        if (g_onlyAsk) audytOdNowa();   // pod pytaniem lezy przyciemniona strona, liczy sie tylko samo pytanie
#endif
        if (ask_) question();
        GdiFlush();
    }
    // Odcisk tego, co widac: bez zmiany nie rysujemy.
    unsigned long long print() const {
        unsigned long long h = 1469598103934665603ULL;
        const auto add = [&h](unsigned long long v) { h = (h ^ v) * 1099511628211ULL; };
        add(g_live); add(gameRunning()); add(g_talk + 2); add(g_turnN); add(g_turnAt); add(g_aiError.size()); add(g_aiMode); add(g_aiModel); add(plan + 2); add(g_layout); add(g_btn.device * 1000 + g_btn.button);
        add(g_btn.learning); add(g_updateFound); add(g_update.phase); add(g_update.percent); add(GetTickCount64() < noteUntil_); add(g_ai.planMs); add(g_ai.voiceInstalled()); add(g_ai.earsInstalled()); add(g_edit);
        if (page_ == HOME) { add(g_laps.size()); add(g_data.v.classPlace); add(g_data.v.lap); }
        return h;
    }
    int at(int mx, int my) const { for (size_t i = hits_.size(); i--;) { const Hit& h = hits_[i]; if (mx >= h.x * k_ && mx < (h.x + h.w) * k_ && my >= h.y * k_ && my < (h.y + h.h) * k_) return h.id; } return 0; }
    void slide(int mx, int my) {
        if (drag_ >= ID_EDGE) {  // rozciaganie za krawedz miniatury
            stretchPanel((drag_ - ID_EDGE) / 2, !((drag_ - ID_EDGE) & 1), grabW_, grabP_, (int)((mx - grabX_) / mini_)); redraw(); return;
        }
        if (drag_ >= ID_THUMB) {  // przesuwanie na miniaturze ekranu, skok co 5 pikseli
            const int i = drag_ - ID_THUMB; Place& p = place(i);
            p.x = (int)std::floor(((mx - grabX_) - X(sx_)) / mini_ / 5 + .5) * 5; p.y = (int)std::floor(((my - grabY_) - X(sy_)) / mini_ / 5 + .5) * 5;
            p.x = (int)clampd(p.x, -panelW(i) * panelScale(i) / 2, GetSystemMetrics(SM_CXSCREEN) - panelW(i) * panelScale(i) / 2); p.y = (int)clampd(p.y, 0, GetSystemMetrics(SM_CYSCREEN) - 30);
            const SIZE s = panelSize(i); const RECT m{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
            guideX_ = snap(p.x, false, m, s, (int)(7 / mini_)); guideY_ = snap(p.y, true, m, s, (int)(7 / mini_));
            redraw(); return;
        }
        for (const Hit& h : hits_) if (h.id == drag_) {
            const double f = clampd((mx / k_ - h.x - 10) / (h.w - 20), 0, 1);
            if (drag_ == ID_SLIDE) g_voice.volume = (int)(f * 100 + .5);
            else if (drag_ == ID_SLIDE + 1) { g_opacity = (int)(f * 100 + .5); for (auto& p : g_panel) p.stale = true; }
            else if (drag_ == ID_SLIDE + 4) { place(P_STAND).rows = 1 + (int)(f * (OWN_MAX - 1) + .5); g_panel[P_STAND].stale = true; }
            else if (drag_ == ID_SLIDE + 5) { place(P_STAND).others = (int)(f * OTHERS_MAX + .5); g_panel[P_STAND].stale = true; }
            else if (drag_ == ID_SLIDE + 6) { place(P_REL).rows = 1 + (int)(f * (REL_SIDE - 1) + .5); g_panel[P_REL].stale = true; }
            else if (drag_ == ID_SLIDE + 3) place(pick_).wide = 100 + (int)(f * (WIDE_MAX - 100) / 5 + .5) * 5;
            else place(pick_).size = 50 + (int)(f * 30 + .5) * 5;
            break;
        }
        redraw();
    }
    void drop() {
        const int id = drag_; drag_ = 0; guideX_ = guideY_ = -1;
        if (id == ID_SLIDE) g_voice.say(L"Radio działa. Słyszę cię dobrze.", false, g_main, WM_VOICE);
        else if (id == ID_SLIDE + 2 || id == ID_SLIDE + 3) applySize(pick_);
        else if (id >= ID_EDGE) applySize((id - ID_EDGE) / 2);
        else if (id >= ID_THUMB) applySize(id - ID_THUMB);
        saveSettings(); redraw();
    }
    void hide() {
        ShowWindow(hwnd, SW_HIDE); KillTimer(hwnd, 1);
        if (!told_) { told_ = true; g_userUntil = 0; balloon(L"Overlay działa dalej", L"Czeka na grę przy zegarze. Kliknij tam ikonę, żeby otworzyć launcher."); }
    }
    LRESULT on(HWND h, UINT m, WPARAM w, LPARAM l) {
        const int mx = (short)LOWORD(l), my = (short)HIWORD(l);
        switch (m) {
            case WM_ERASEBKGND: return 1;
#ifdef AUDYT
            case WM_APP + 77: pick_ = (int)w; redraw(); return 0;   // przeglad: wybierz overlay na liscie
#endif
            case WM_PAINT: { PAINTSTRUCT ps; const HDC dc = BeginPaint(h, &ps); if (px_) { last_ = print(); paint(); BitBlt(dc, 0, 0, w_, h_, dc_, 0, 0, SRCCOPY); } EndPaint(h, &ps); return 0; }
            case WM_TIMER: if (visible()) { if (!g_live) checkPlan(); if (print() != last_) redraw(); } return 0;
            case WM_DPICHANGED: dpi_ = LOWORD(w); fit(false); InvalidateRect(h, nullptr, FALSE); return 0;
            case WM_NCHITTEST: { POINT p{mx, my}; ScreenToClient(h, &p); return p.y < X(BAR) && !at(p.x, p.y) ? HTCAPTION : HTCLIENT; }
            case WM_MOUSEMOVE: {
                if (drag_ && !(w & MK_LBUTTON)) { drop(); ReleaseCapture(); }
                if (drag_) { slide(mx, my); return 0; }
                if (!tracking_) { TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0}; tracking_ = TrackMouseEvent(&t) != 0; }
                const int id = at(mx, my); if (id != hover_) { hover_ = id; redraw(); }
                return 0;
            }
            case WM_MOUSELEAVE: tracking_ = false; if (hover_) { hover_ = 0; redraw(); } return 0;
            case WM_MOUSEWHEEL: {
                POINT p{mx, my}; ScreenToClient(h, &p); const int id = at(p.x, p.y);
                if (page_ == PLACE && id >= ID_THUMB && id < ID_THUMB + P_MENU) { Place& q = place(id - ID_THUMB); q.size = (int)clampd(q.size + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? 5 : -5), 50, 200); applySize(id - ID_THUMB); saveSettings(); redraw(); }
                return 0;
            }
            case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT && (HWND)w == h) { SetCursor(LoadCursorW(nullptr, hover_ >= ID_EDGE ? IDC_SIZEWE : hover_ >= ID_THUMB && hover_ < ID_THUMB + P_MENU ? IDC_SIZEALL : hover_ && (hover_ < ID_LAPS || hover_ >= ID_LAPS + 90) ? IDC_HAND : IDC_ARROW)); return TRUE; } break;
            case WM_LBUTTONDOWN: {
                const int id = at(mx, my);
                if (id == ID_LAPS + 90) ShowWindow(h, SW_MINIMIZE);
                else if (id == ID_LAPS + 91) hide();
                else if (id >= ID_EDGE) { const int q = (id - ID_EDGE) / 2; pick_ = q; drag_ = id; grabX_ = mx; grabP_ = place(q).x; grabW_ = ::px(panelW(q), panelScale(q)); SetCapture(h); redraw(); }
                else if (id >= ID_LAPS) {}
                else if (id >= ID_THUMB) { const Place& p = place(id - ID_THUMB); drag_ = id; pick_ = id - ID_THUMB; grabX_ = mx - X(sx_) - (int)(p.x * mini_); grabY_ = my - X(sy_) - (int)(p.y * mini_); SetCapture(h); redraw(); }
                else if (id >= ID_PICK) { pick_ = id - ID_PICK; redraw(); }
                else if (id >= ID_SLIDE) { drag_ = id; SetCapture(h); slide(mx, my); }
                else if (id >= ID_NAV) go(id - ID_NAV);
                else if (id >= ID_ALIGN && id < ID_ALIGN + ALIGNS) { alignPanel(pick_, (Align)(id - ID_ALIGN)); redraw(); }
                else if (id) { PostMessageW(g_main, WM_COMMAND, id, 0); if (page_ == TALK) SetFocus(edit_); }
                return 0;
            }
            case WM_LBUTTONUP: if (drag_) { drop(); ReleaseCapture(); } return 0;
            case WM_CAPTURECHANGED: if (drag_) drop(); return 0;
            case WM_CTLCOLOREDIT: SetTextColor((HDC)w, WHITE); SetBkColor((HDC)w, CARD); return (LRESULT)editBg_;
            case WM_CLOSE: PostMessageW(g_main, WM_CLOSE, 0, 0); return 0;  // prosi system lub inny program: konczymy calosc
            case WM_KEYDOWN: if (ask_ && (w == VK_RETURN || w == VK_ESCAPE)) PostMessageW(g_main, WM_COMMAND, w == VK_RETURN ? ID_ASK_OK : ID_ASK_NO, 0); return 0;
            case WM_MEASUREITEM: case WM_DRAWITEM: return SendMessageW(g_main, m, w, l);  // menu profili
            case WM_SYSCOMMAND: if ((w & 0xFFF0) != SC_CLOSE) break; hide(); return 0;  // Alt+F4 tylko chowa okno
        }
        return DefWindowProcW(h, m, w, l);
    }
    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l);
    static LRESULT CALLBACK editProc(HWND h, UINT m, WPARAM w, LPARAM l);
    WNDPROC old_ = nullptr;

public:
    static constexpr int CHIPS = 4, ACCENTS = 7;
    static constexpr const wchar_t* CHIP[CHIPS] = {L"Jak jechać w deszczu, żeby nie stracić tylnej osi?", L"Opowiedz najlepszą historię z dwudziestu czterech godzin Le Mans", L"Co zmienić w aucie, gdy jest podsterowne?", L"Co dobrego zjeść przed długim wyścigiem?"};
    static constexpr COLORREF MINE[ACCENTS] = {RGB(222, 28, 42), RGB(0, 138, 124), RGB(30, 104, 214), RGB(116, 76, 214), RGB(206, 52, 112), RGB(206, 92, 20), RGB(70, 146, 40)};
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
    if (m == WM_KEYDOWN && w == VK_RETURN) { PostMessageW(g_main, WM_COMMAND, g_launcher.asking() ? ID_ASK_OK : ID_SEND, 0); return 0; }
    if (m == WM_KEYDOWN && w == VK_ESCAPE && g_launcher.asking()) { PostMessageW(g_main, WM_COMMAND, ID_ASK_NO, 0); return 0; }
    if (m == WM_CHAR && (w == VK_RETURN || w == VK_ESCAPE)) return 0;  // bez pikniecia
    const LRESULT r = CallWindowProcW(g_launcher.old_, h, m, w, l);
    if (m == WM_PAINT && !GetWindowTextLengthW(h)) {  // podpowiedz w pustym polu
        RECT c; GetClientRect(h, &c); c.left += 4;
        const HDC dc = GetDC(h); SelectObject(dc, g_launcher.font_[BODY]); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, FAINT);
        DrawTextW(dc, g_launcher.asking() ? L"Np. Hypercar albo Le Mans nocą" : L"Napisz pytanie i naciśnij Enter", -1, &c, DT_SINGLELINE); ReleaseDC(h, dc);
    }
    if (m == WM_CHAR || m == WM_SETTEXT) InvalidateRect(h, nullptr, TRUE);
    return r;
}
