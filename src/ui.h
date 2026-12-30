// Rysowanie: lista ksztaltow i tekstow -> wygladzona, polprzezroczysta bitmapa. Bez GPU, tylko gdy tresc sie zmieni.
#pragma once
#include <windows.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <initializer_list>

constexpr COLORREF WHITE = RGB(244, 246, 250), DIM = RGB(152, 158, 170), FAINT = RGB(96, 101, 113), LINE = RGB(58, 61, 69),
                   GREEN = RGB(46, 200, 104), RED = RGB(255, 78, 84), AMBER = RGB(247, 170, 44), BLUE = RGB(72, 146, 250),
                   PURPLE = RGB(178, 96, 250), BLACK = RGB(14, 15, 18);
extern COLORREF g_accent, g_me;  // kolor przewodni; kolor wiersza gracza

enum Font { F_TITLE, F_SMALL, F_TEXT, F_NUM, F_BIG, F_HUGE, F_HEAD, F_MID, F_MARK, F_COUNT };  // F_MARK: logotypy marek
constexpr struct { int size, weight, spacing; const wchar_t* face; } FONTS[F_COUNT] = {
    {11, FW_SEMIBOLD, 1, L"Barlow SemiBold"}, {13, FW_MEDIUM, 0, L"Barlow Medium"}, {14, FW_SEMIBOLD, 0, L"Barlow SemiBold"}, {17, FW_SEMIBOLD, 0, L"Barlow SemiBold"},
    {38, FW_BOLD, 0, L"Barlow Condensed"},    {62, FW_BOLD, 0, L"Barlow Condensed"}, {12, FW_SEMIBOLD, 1, L"Barlow SemiBold"}, {23, FW_BOLD, 0, L"Barlow Condensed"}, {20, FW_NORMAL, 0, L"LMU Marki"}};
// Czy czcionka ze znaczkami naprawde dziala: Windows potrafi ja po cichu zamienic na inna i rysowac puste kwadraty.
constexpr int MARKS = 12;
inline bool marksWork() {
    const HDC dc = CreateCompatibleDC(nullptr);
    const HFONT f = CreateFontW(-20, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, DEFAULT_PITCH, FONTS[F_MARK].face);
    const HGDIOBJ old = SelectObject(dc, f);
    wchar_t face[LF_FACESIZE] = L"", w[MARKS]; WORD g[MARKS] = {}; for (int i = 0; i < MARKS; i++) w[i] = (wchar_t)(0xE001 + i);
    GetTextFaceW(dc, LF_FACESIZE, face);
    bool ok = !wcscmp(face, FONTS[F_MARK].face) && GetGlyphIndicesW(dc, w, MARKS, g, GGI_MARK_NONEXISTING_GLYPHS) == MARKS;
    for (WORD x : g) ok &= x != 0 && x != 0xFFFF;
    SelectObject(dc, old); DeleteObject(f); DeleteDC(dc);
    return ok;
}
inline bool g_marks = false;  // wynik marksWork() po wczytaniu czcionek; bez niej zamiast logotypow sa litery
enum : UINT { A_LEFT = DT_LEFT, A_CENTER = DT_CENTER, A_RIGHT = DT_RIGHT, A_CUT = DT_END_ELLIPSIS };

struct PathData { int n, version; float x[1200], y[1200]; };  // NAN = przerwa w linii

struct Op {
    enum Kind : int { RECT_, LINE_, TEXT_, PATH_ } kind;
    float x, y, w, h, r;      // LINE_: (x,y)-(w,h), r = grubosc
    COLORREF c, c2;           // RECT_: gradient poziomy c -> c2
    BYTE a, a2, font, pad;
    UINT align;
    int version;
    float ax;                 // >0: czesc rysunku, ktorego nie wolno rozciagac; przesuwa sie razem z tym punktem
    const PathData* path;
    wchar_t text[28];
};

#ifdef AUDYT
void audytUciety(const wchar_t* t);
#endif
struct Scene {
    static constexpr int MAX = 560;
    float w, h;  // rzeczywisty rozmiar tresci; reszta okna jest pusta
    int n;
    bool bare;   // bez tla panelu
    float keep;  // ax dla kolejnych ksztaltow
    Op op[MAX];

    void reset(float width, float height) { n = 0; w = width; h = height; bare = false; keep = 0; }
    Op& next(Op::Kind k, float x, float y, float ww, float hh, COLORREF c) {
        Op& o = op[n < MAX ? n++ : MAX - 1];
        memset(&o, 0, sizeof o);  // takze dopelnienie: sceny porownujemy memcmp
        o.kind = k; o.x = x; o.y = y; o.w = ww; o.h = hh; o.c = o.c2 = c; o.a = o.a2 = 255; o.ax = keep;
        return o;
    }
    void rect(float x, float y, float ww, float hh, COLORREF c, float r = 0, int a = 255) {
        Op& o = next(Op::RECT_, x, y, ww, hh, c); o.r = r; o.a = o.a2 = (BYTE)a;
    }
    void grad(float x, float y, float ww, float hh, COLORREF c, int a, COLORREF c2, int a2, float r = 0) {
        Op& o = next(Op::RECT_, x, y, ww, hh, c); o.c2 = c2; o.r = r; o.a = (BYTE)a; o.a2 = (BYTE)a2;
    }
    void line(float x, float y, float x2, float y2, float th, COLORREF c, int a = 255) {
        Op& o = next(Op::LINE_, x, y, x2, y2, c); o.r = th; o.a = (BYTE)a;
    }
    void dot(float x, float y, float d, COLORREF c) { line(x, y, x, y, d, c); }
    void path(const PathData* p, float th, COLORREF c, int a = 255) {
        Op& o = next(Op::PATH_, 0, 0, 0, 0, c); o.path = p; o.version = p->version; o.r = th; o.a = (BYTE)a;
    }
    void text(float x, float y, float ww, float hh, Font f, UINT al, COLORREF c, const wchar_t* fmt, ...) {
        Op& o = next(Op::TEXT_, x, y, ww, hh, c);
        o.font = (BYTE)f; o.align = al;
        va_list ap; va_start(ap, fmt);
        const int got = _vsnwprintf(o.text, 27, fmt, ap);
#ifdef AUDYT
        if (got < 0 || got > 27) audytUciety(o.text);
#endif
        (void)got;
        va_end(ap);
    }
    static constexpr float HEAD = 32;  // tu zaczyna sie tresc pod nazwa panelu
    void title(const wchar_t* t) { text(14, 7, w - 28, 20, F_HEAD, A_LEFT, RGB(168, 174, 186), L"%ls", t); }
    void chip(float x, float y, float ww, float hh, COLORREF c, COLORREF ink, Font f, const wchar_t* t) { rect(x, y, ww, hh, c, 4); text(x, y, ww, hh, f, A_CENTER, ink, L"%ls", t); }
    void bolt(float x, float y, COLORREF c) { const float was = keep; if (!keep) keep = x + 2; line(x + 3, y, x, y + 5.2f, 1.7f, c); line(x, y + 5.2f, x + 4, y + 4.8f, 1.5f, c); line(x + 4, y + 4.8f, x + 1, y + 10, 1.7f, c); keep = was; }
    // Rozciaga panel na boki: rosna odstepy i paski, a litery i rysunki zostaja takie same.
    void stretch(float f) {
        if (f == 1) return;
        for (int i = 0; i < n; i++) {
            Op& o = op[i];
            if (o.ax > 0) { const float dx = o.ax * (f - 1); o.x += dx; if (o.kind == Op::LINE_) o.w += dx; }
            else if (o.kind == Op::LINE_) { const bool point = o.x == o.w; o.x *= f; o.w = point ? o.x : o.w * f; }
            else if (o.kind == Op::PATH_) o.w = f;
            else { o.x *= f; o.w *= f; }
        }
        w *= f;
    }
    void shift(float dx, float dy) { for (int i = 0; i < n; i++) { Op& o = op[i]; o.x += dx; o.y += dy; if (o.ax > 0) o.ax += dx; if (o.kind == Op::LINE_) { o.w += dx; o.h += dy; } } }
    void append(const Scene& o) { for (int i = 0; i < o.n && n < MAX; i++) op[n++] = o.op[i]; }
    void label(float x, float y, float ww, UINT al, const wchar_t* t) { text(x, y, ww, 14, F_TITLE, al, DIM, L"%ls", t); }
    void arrow(float x, float y, bool up, COLORREF c) {  // zysk lub strata pozycji
        const float a = up ? 2.4f : -2.4f, was = keep; if (!keep) keep = x;
        line(x - 3.2f, y + a, x, y - a, 2, c); line(x, y - a, x + 3.2f, y + a, 2, c); keep = was;
    }
    // Ikona silnika (jak kontrolka w aucie), 28x20 przy k = 1.
    void engine(float x, float y, float k, float th, COLORREF c) {
        static const float P[][2] = {{6, 6}, {18, 6}, {21, 9}, {24, 9}, {24, 7}, {27, 7}, {27, 17}, {24, 17}, {24, 15}, {22, 15}, {19, 19}, {10, 19}, {7, 16}, {5, 16}, {5, 9}, {6, 6}};
        const float was = keep; if (!keep) keep = x + 14 * k;
        for (size_t i = 1; i < sizeof P / sizeof *P; i++) line(x + P[i - 1][0] * k, y + P[i - 1][1] * k, x + P[i][0] * k, y + P[i][1] * k, th, c);
        line(x + 8 * k, y + 2 * k, x + 16 * k, y + 2 * k, th, c); line(x + 12 * k, y + 2 * k, x + 12 * k, y + 6 * k, th, c);   // korek
        line(x + 1 * k, y + 8 * k, x + 1 * k, y + 16 * k, th, c); line(x + 1 * k, y + 12 * k, x + 5 * k, y + 12 * k, th, c);  // wlot
        keep = was;
    }
    // Opona w pierscieniu w kolorze mieszanki.
    void tyre(float cx, float cy, int comp) {
        static const COLORREF C[] = {RGB(255, 74, 74), RGB(255, 204, 40), RGB(240, 243, 248), RGB(70, 150, 255)};
        static const wchar_t* const L_[] = {L"S", L"M", L"H", L"W"};
        if (comp < 0 || comp > 3) { dot(cx, cy, 16, LINE); return; }
        dot(cx, cy, 17, C[comp]); dot(cx, cy, 12.5f, BLACK);
        text(cx - 9, cy - 8.5f, 18, 17, F_TITLE, A_CENTER, C[comp], L"%ls", L_[comp]);
    }
    void pill(float x, float y, float ww, float hh, COLORREF c, COLORREF ink, Font f, const wchar_t* t) {
        rect(x, y, ww, hh, c, 4);
        text(x, y, ww, hh, f, A_CENTER, ink, L"%ls", t);
    }
    void bar(float x, float y, float ww, float hh, double frac, COLORREF c) {
        frac = frac < 0 || frac != frac ? 0 : frac > 1 ? 1 : frac;
        rect(x, y, ww, hh, LINE, hh / 2);
        if (frac * ww >= hh) rect(x, y, (float)(ww * frac), hh, c, hh / 2);
    }
    bool same(const Scene& o) const {
        return n == o.n && w == o.w && h == o.h && bare == o.bare && !memcmp(op, o.op, sizeof(Op) * n);
    }
};

// Napis z odstepami miedzy literami. DrawText rysuje odstepy, ale nie dolicza ich przy wyrownaniu i ucinaniu
// (sprawdzone na Windowsie), wiec polozenie liczymy sami. `gap` musi byc juz ustawiony w `dc`.
inline int spacedWidth(HDC dc, const wchar_t* t, int n, int gap) { SIZE s{}; GetTextExtentPoint32W(dc, t, n, &s); return n > 0 ? s.cx - gap : 0; }
inline void spacedText(HDC dc, const wchar_t* t, const RECT& r, UINT how, int gap) {
    int n = (int)wcslen(t), w = spacedWidth(dc, t, n, gap); const int room = r.right - r.left;
    wchar_t cut[96];
    if ((how & DT_END_ELLIPSIS) && w > room && n > 1) {
        if (n > 94) n = 94;
        do { wcsncpy(cut, t, --n); cut[n] = L'\u2026'; cut[n + 1] = 0; w = spacedWidth(dc, cut, n + 1, gap); } while (n > 1 && w > room);
        t = cut; n++;
    }
    TEXTMETRICW m; GetTextMetricsW(dc, &m);
    const int x = how & DT_RIGHT ? r.right - w : how & DT_CENTER ? r.left + (room - w) / 2 : r.left, y = how & DT_VCENTER ? r.top + (r.bottom - r.top - m.tmHeight) / 2 : r.top;
    ExtTextOutW(dc, x, y, 0, nullptr, t, n, nullptr);
}

#ifdef AUDYT
void audytNapis(const wchar_t* t, int left, int top, int right, int bottom, int over);  // tests/audyt.cpp: gdzie napis naprawde lezy i o ile sie nie miesci
void audytUciety(const wchar_t* t);
void audytOdNowa();
inline bool g_onlyAsk = false, g_inLauncher = false;  // podglady w launcherze maja wlasne wspolrzedne, wiec ich nie liczymy
#endif

class Canvas {
public:
    ~Canvas() { release(true); }
    void resize(int w, int h, double k) {
        const bool fonts = !dc_ || k != k_;  // przy zmianie samej szerokosci czcionki zostaja
        release(fonts);
        w_ = w; h_ = h; k_ = k;
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        dc_ = CreateCompatibleDC(nullptr);
        bmp_ = CreateDIBSection(dc_, &bi, DIB_RGB_COLORS, (void**)&px_, nullptr, 0);
        cov_ = (BYTE*)HeapAlloc(GetProcessHeap(), 0, (size_t)w * h);
        old_ = SelectObject(dc_, bmp_);
        SetBkMode(dc_, TRANSPARENT);
        if (!fonts) return;
        for (int i = 0; i < F_COUNT; i++)
            font_[i] = CreateFontW(-(int)(FONTS[i].size * k + 0.5), 0, 0, 0, FONTS[i].weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                                   ANTIALIASED_QUALITY, DEFAULT_PITCH, FONTS[i].face);
    }
    // Piksele po render(): kolor pomnozony przez alfe. Uzywa ich tez podglad w launcherze.
    const DWORD* pixels() const { return px_; }
    int width() const { return w_; }
    int height() const { return ch_; }
    void present(HWND hwnd, const Scene& s, BYTE bgAlpha, bool edit) {
        if (!render(s, bgAlpha, edit)) return;
        SIZE sz{w_, ch_}; POINT zero{0, 0};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(hwnd, nullptr, nullptr, &sz, dc_, &zero, 0, &bf, ULW_ALPHA);
    }
    bool render(const Scene& s, BYTE bgAlpha, bool edit) {
        if (!dc_ || !px_ || !cov_) return false;
        ch_ = clampi((int)(s.h * k_ + 0.5), 1, h_);
        const float R = (float)(8 * k_);
        // Tlo: delikatny gradient w pionie.
        for (int y = 0; y < ch_; y++) {
            const int t = y * 255 / ch_;
            const DWORD c = s.bare ? 0 : rgb(37 - 16 * t / 255, 38 - 16 * t / 255, 43 - 18 * t / 255);
            for (DWORD *p = px_ + (size_t)y * w_, *e = p + w_; p < e; p++) *p = c;
        }
        memset(cov_, s.bare ? 0 : bgAlpha, (size_t)w_ * ch_);
        // Ksztalty najpierw, tekst na koncu: GDI i wlasne piksele nie musza sie przeplatac.
        for (int i = 0; i < s.n; i++) shape(s.op[i]);
        for (int i = 0; i < s.n; i++) {
            const Op& o = s.op[i];
            if (o.kind != Op::TEXT_) continue;
            RECT r{X(o.x), X(o.y), X(o.x + o.w), X(o.y + o.h)};
            SelectObject(dc_, font_[o.font]);
            const int gap = (int)(FONTS[o.font].spacing * k_ + 0.5);
            SetTextCharacterExtra(dc_, gap);
            SetTextColor(dc_, o.c);
#ifdef AUDYT
            if (!g_inLauncher) { const int room = r.right - r.left, full = spacedWidth(dc_, o.text, (int)wcslen(o.text), gap), w = o.align & A_CUT ? std::min(full, room) : full, x = o.align & A_RIGHT ? r.right - w : o.align & A_CENTER ? r.left + (room - w) / 2 : r.left, m = (r.top + r.bottom) / 2, hh = (int)(FONTS[o.font].size * k_ * .36);
              audytNapis(o.text, x, m - hh, x + w, m + hh, w - room); }
#endif
            if (gap) { spacedText(dc_, o.text, r, DT_VCENTER | o.align, gap); continue; }
            DrawTextW(dc_, o.text, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | (o.align & A_CUT ? 0 : DT_NOCLIP) | o.align);
        }
        GdiFlush();
        if (edit) border(R);
        // GDI nie zna alfy: kryje tam, gdzie jest ksztalt albo jasny piksel tekstu.
        for (int y = 0; y < ch_; y++) {
            DWORD* p = px_ + (size_t)y * w_; const BYTE* cv = cov_ + (size_t)y * w_;
            const bool edge = y < R || y >= ch_ - R;
            for (int x = 0; x < w_; x++) {
                const DWORD c = p[x] & 0xFFFFFF;
                BYTE a = cv[x];
                if ((BYTE)c > a) a = (BYTE)c;
                if ((BYTE)(c >> 8) > a) a = (BYTE)(c >> 8);
                if ((BYTE)(c >> 16) > a) a = (BYTE)(c >> 16);
                p[x] = c | (DWORD)a << 24;
                if (edge && !s.bare && (x < R || x >= w_ - R)) {
                    const float m = clamp01(0.5f - box(x + 0.5f, y + 0.5f, 0, 0, (float)w_, (float)ch_, R));
                    if (m < 1) p[x] = scale(p[x], (int)(m * 256));
                }
            }
        }
        return true;
    }

private:
    static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
    static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
    static DWORD rgb(int r, int g, int b) { return (DWORD)(r << 16 | g << 8 | b); }
    static DWORD conv(COLORREF c) { return rgb(GetRValue(c), GetGValue(c), GetBValue(c)); }
    static DWORD scale(DWORD c, int m) { return ((c & 0xFF00FF) * m >> 8 & 0xFF00FF) | ((c >> 8 & 0xFF00FF) * m & 0xFF00FF00); }
    static DWORD mix(DWORD a, DWORD b, int m) {  // m: 0..256
        return (((a & 0xFF00FF) * (256 - m) + (b & 0xFF00FF) * m) >> 8 & 0xFF00FF) | (((a & 0xFF00) * (256 - m) + (b & 0xFF00) * m) >> 8 & 0xFF00);
    }
    int X(float v) const { return (int)std::floor(v * k_ + 0.5); }
    // Odleglosc od krawedzi zaokraglonego prostokata (ujemna w srodku).
    static float box(float px, float py, float x, float y, float w, float h, float r) {
        const float qx = std::fabs(px - x - w / 2) - w / 2 + r, qy = std::fabs(py - y - h / 2) - h / 2 + r;
        const float ax = qx > 0 ? qx : 0, ay = qy > 0 ? qy : 0;
        return std::sqrt(ax * ax + ay * ay) + (qx > qy ? (qx < 0 ? qx : 0) : (qy < 0 ? qy : 0)) - r;
    }
    void put(int x, int y, DWORD c, int m) {  // m: 0..256
        const size_t i = (size_t)y * w_ + x;
        px_[i] = mix(px_[i], c, m);
        cov_[i] = (BYTE)(cov_[i] + ((255 - cov_[i]) * m >> 8));
    }
    void fill(float x, float y, float w, float h, float r, DWORD c, DWORD c2, int a, int a2) {
        const int x0 = clampi((int)x, 0, w_), x1 = clampi((int)(x + w), 0, w_), y0 = clampi((int)y, 0, ch_), y1 = clampi((int)(y + h), 0, ch_);
        if (r > w / 2) r = w / 2;
        if (r > h / 2) r = h / 2;
        const bool flat = c == c2 && a == a2;
        for (int py = y0; py < y1; py++) {
            const bool corner = r > 0 && (py < y + r || py >= y + h - r);
            for (int px = x0; px < x1; px++) {
                int m = a, t = 0;
                if (!flat) { t = (int)((px - x) * 256 / w); m = a + (a2 - a) * t / 256; }
                m = m * 256 / 255;
                if (corner && (px < x + r || px >= x + w - r)) m = (int)(m * clamp01(0.5f - box(px + 0.5f, py + 0.5f, x, y, w, h, r)));
                if (m > 0) put(px, py, flat ? c : mix(c, c2, t), m);
            }
        }
    }
    void seg(float x1, float y1, float x2, float y2, float th, DWORD c, int a) {
        const float r = th / 2, dx = x2 - x1, dy = y2 - y1, len2 = dx * dx + dy * dy;
        const int ax = clampi((int)(std::fmin(x1, x2) - r - 1), 0, w_), bx = clampi((int)(std::fmax(x1, x2) + r + 2), 0, w_);
        const int ay = clampi((int)(std::fmin(y1, y2) - r - 1), 0, ch_), by = clampi((int)(std::fmax(y1, y2) + r + 2), 0, ch_);
        for (int y = ay; y < by; y++) for (int x = ax; x < bx; x++) {
            const float px = x + 0.5f - x1, py = y + 0.5f - y1;
            const float t = len2 > 0 ? clamp01((px * dx + py * dy) / len2) : 0;
            const float ex = px - t * dx, ey = py - t * dy, d2 = ex * ex + ey * ey;
            if (d2 >= (r + 0.5f) * (r + 0.5f)) continue;
            const int m = (int)(a * 256 / 255 * clamp01(r + 0.5f - std::sqrt(d2)));
            if (m > 0) put(x, y, c, m);
        }
    }
    void shape(const Op& o) {
        const float k = (float)k_;
        if (o.kind == Op::RECT_) {  // krawedzie trafiaja w piksele, zeby byly ostre
            const int x0 = X(o.x), y0 = X(o.y);
            int w = X(o.x + o.w) - x0, h = X(o.y + o.h) - y0;
            if (o.w > 0 && w < 1) w = 1;
            if (o.h > 0 && h < 1) h = 1;
            if (w > 0 && h > 0) fill((float)x0, (float)y0, (float)w, (float)h, o.r * k, conv(o.c), conv(o.c2), o.a, o.a2);
        } else if (o.kind == Op::LINE_) {
            seg(o.x * k, o.y * k, o.w * k, o.h * k, o.r * k, conv(o.c), o.a);
        } else if (o.kind == Op::PATH_) {
            const PathData& p = *o.path; const float sx = (o.w > 0 ? o.w : 1) * k, dx = o.x * k;
            for (int i = 1; i < p.n; i++)
                if (p.x[i] == p.x[i] && p.x[i - 1] == p.x[i - 1]) seg(p.x[i - 1] * sx + dx, p.y[i - 1] * k, p.x[i] * sx + dx, p.y[i] * k, o.r * k, conv(o.c), o.a);
        }
    }
    void border(float R) {
        const float t = (float)(2 * k_);
        const DWORD c = conv(g_accent);
        const float gh = std::fmin(34 * (float)k_, ch_ * .5f), gw = 5 * (float)k_;  // uchwyty do rozciagania
        for (const float gx : {0.f, w_ - gw}) fill(gx, (ch_ - gh) / 2, gw, gh, gw / 2, c, c, 255, 255);
        for (int y = 0; y < ch_; y++) for (int x = 0; x < w_; x++) {
            if (x > R && x < w_ - R && y > t && y < ch_ - t) continue;
            const float d = -box(x + 0.5f, y + 0.5f, 0, 0, (float)w_, (float)ch_, R);
            if (d < t) put(x, y, c, 256);
        }
    }
    void release(bool fonts) {
        if (!dc_) return;
        SelectObject(dc_, GetStockObject(SYSTEM_FONT));
        if (fonts) for (auto& f : font_) if (f) { DeleteObject(f); f = nullptr; }
        SelectObject(dc_, old_); DeleteObject(bmp_); DeleteDC(dc_);
        if (cov_) HeapFree(GetProcessHeap(), 0, cov_);
        dc_ = nullptr; cov_ = nullptr; px_ = nullptr;
    }
    HDC dc_ = nullptr; HBITMAP bmp_ = nullptr; HGDIOBJ old_ = nullptr; HFONT font_[F_COUNT] = {};
    DWORD* px_ = nullptr; BYTE* cov_ = nullptr;
    int w_ = 0, h_ = 0, ch_ = 0;
    double k_ = 1;
};
