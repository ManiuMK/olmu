// Zawartosc paneli. Kazda funkcja tylko opisuje, co narysowac; wspolrzedne dla 1920x1080, skaluje je Canvas.
#pragma once
#include "logic.h"
#include "ui.h"

struct Rest {  // dane z lokalnego REST gry; -1 = brak
    double ratio = 0, pitTime = 0, aero = -1, susp = -1, suspW[4] = {-1, -1, -1, -1};  // suspW: LP, PP, LT, PT
    struct Node { int sky = -1; double temp = 0, rain = 0; } fc[5];
};
struct Trace {  // historia pedalow
    static constexpr int N = 150;
    float thr[N] = {}, brk[N] = {}, str[N] = {};
    int pos = 0;
    void add(double t, double b, double s) { thr[pos] = (float)t; brk[pos] = (float)b; str[pos] = (float)s; pos = (pos + 1) % N; }
};
struct Radar { int n = 0; RadarCar car[8]; };

struct Data {  // wszystko, czego potrzebuja panele
    View v;
    LMUVehicleTelemetry t;       // biezaca telemetria gracza
    LMUScoringInfo info;
    const LMUVehicleScoring* veh; const CarX* x; int count;
    Cue cue; Rest rest; Trace trace; Radar radar; TrackMap map;
    bool blink;
    EngineState engine; bool pits;  // stan silnika; czy auto jest w alei albo garazu
    const wchar_t* layoutName;   // nazwa edytowanego ukladu (podpowiedz w trybie ustawiania)
};

// ---------- pomocnicze ----------
inline void lapText(wchar_t (&b)[16], double t) {
    if (!(t > 0) || t > 5999) { wcscpy(b, L"–:––.–––"); return; }
    const int ms = (int)(t * 1000 + 0.5);
    _snwprintf(b, 16, L"%d:%02d.%03d", ms / 60000, ms / 1000 % 60, ms % 1000);
}
inline void toWide(const char* src, int cap, wchar_t* out, int outCap) {
    char tmp[65] = {};
    memcpy(tmp, src, cap > 64 ? 64 : cap);
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, tmp, -1, out, outCap) &&
        !MultiByteToWideChar(1252, 0, tmp, -1, out, outCap)) out[0] = 0;
    out[outCap - 1] = 0;
}
inline void driverName(const LMUVehicleScoring& c, wchar_t (&out)[24]) {  // "Jan Kowalski" -> "J. Kowalski"
    wchar_t full[65];
    toWide(c.mDriverName, 32, full, 65);
    const wchar_t* sp = wcschr(full, L' ');
    if (sp && sp != full && sp[1]) _snwprintf(out, 23, L"%lc. %ls", full[0], sp + 1);
    else _snwprintf(out, 23, L"%ls", full);
    out[23] = 0;
}
inline void carNumber(const LMUVehicleScoring& c, wchar_t (&out)[8]) {  // "AF Corse 2026 #83:LM" -> "#83"
    out[0] = 0;
    char name[65] = {}; memcpy(name, c.mVehicleName, 64);
    const char* h = strrchr(name, '#');
    if (!h) return;
    int n = 0; out[n++] = L'#';
    for (h++; *h >= '0' && *h <= '9' && n < 5; h++) out[n++] = (wchar_t)*h;
    out[n > 1 ? n : 0] = 0;
}
struct ClassLook { COLORREF color; const wchar_t* name; };
inline ClassLook classLook(const char* c) {  // kolory klas takie jak w grze
    if (!strncmp(c, "Hyper", 5)) return {RGB(226, 62, 70), L"HYPERCAR"};
    if (!strncmp(c, "LMP2", 4)) return {RGB(66, 140, 246), L"LMP2"};
    if (!strncmp(c, "LMP3", 4)) return {RGB(152, 86, 236), L"LMP3"};
    if (!strncmp(c, "GTE", 3)) return {RGB(232, 146, 44), L"LMGTE"};
    if (!strncmp(c, "GT3", 3) || !strncmp(c, "LMGT3", 5)) return {RGB(232, 146, 44), L"LMGT3"};
    return {RGB(104, 112, 126), L"KLASA"};
}
inline const CarX& carX(const Data& d, const LMUVehicleScoring* c) {
    static const CarX none{255, 0, {}};
    return d.x && c >= d.veh && c < d.veh + d.count ? d.x[c - d.veh] : none;
}
inline COLORREF veColor(double ve) { return ve < 0.08 ? RED : ve < 0.2 ? AMBER : DIM; }
// Poczatek wiersza z autem: miejsce, numer w kolorze klasy, skrot marki.
// Znaczek marki w polu 32 px: logotyp z czcionki ikon albo, gdy go nie mamy, tabliczka z literami.
inline void brandMark(Scene& s, float x, float y, float h, const char* code, COLORREF ink) {
    static const char* const LOGO[MARKS] = {"FER", "POR", "TOY", "BMW", "CAD", "AMR", "PEU", "LAM", "COR", "MCL", "FOR", "MER"};  // kolejnosc jak w tools/make_marki.py
    static const struct { const char* code; const wchar_t* l; } PLATE[] = {{"LEX", L"LX"}, {"ALP", L"AL"}, {"GEN", L"GE"}, {"ORE", L"OR"}, {"LIG", L"LI"}, {"GIN", L"GI"}, {"DUQ", L"DU"}, {"ISO", L"IF"}, {"SCG", L"SC"}, {"VAN", L"VA"}, {"ADE", L"AD"}};
    for (int i = 0; i < MARKS && g_marks; i++) if (!strcmp(code, LOGO[i])) { s.text(x, y, 32, h, F_MARK, A_CENTER, ink, L"%lc", (wint_t)(0xE001 + i)); return; }
    if (!code[0]) return;  // marki nie znamy
    wchar_t two[3] = {(wchar_t)code[0], (wchar_t)code[1], 0};
    for (const auto& p : PLATE) if (!strcmp(code, p.code)) wcscpy(two, p.l);
    s.rect(x + 4, y + (h - 15) / 2, 24, 15, ink, 4); s.text(x + 4, y + (h - 15) / 2, 25, 15, F_TITLE, A_CENTER, RGB(26, 28, 34), L"%ls", two);
}
inline void carHead(Scene& s, const Data& d, const LMUVehicleScoring& c, float y, float h, int place, bool me) {
    wchar_t num[8]; carNumber(c, num);
    const CarX& x = carX(d, &c);
    s.text(6, y, 24, h, F_TEXT, A_RIGHT, WHITE, L"%d", place);
    s.rect(38, y + (h - 18) / 2, 36, 18, me ? WHITE : classLook(c.mVehicleClass).color, 4, me ? 60 : 255);
    s.text(38, y + (h - 18) / 2, 36, 18, F_TEXT, A_CENTER, WHITE, L"%ls", num[0] ? num + 1 : L"–");
    brandMark(s, 79, y, h, x.brand, me ? WHITE : RGB(205, 209, 217));
}
// Kara, boks albo rezygnacja: zwraca szerokosc zajeta z prawej.
inline float carTag(Scene& s, const LMUVehicleScoring& c, float right, float y, float h) {
    const wchar_t* t = c.mFinishStatus >= 2 ? L"DNF" : c.mInGarageStall ? L"GAR" : c.mInPits ? L"PIT" : nullptr;
    wchar_t b[8];
    if (!t && c.mNumPenalties > 0) { _snwprintf(b, 8, c.mNumPenalties > 1 ? L"KARA %d" : L"KARA", c.mNumPenalties); b[7] = 0; }
    else if (!t) return 0;
    const float w = t ? 30.f : c.mNumPenalties > 1 ? 50.f : 40.f;
    s.chip(right - w, y + (h - 16) / 2, w, 16, t && t[0] != L'P' ? LINE : AMBER, t && t[0] != L'P' ? DIM : BLACK, F_TITLE, t ? t : b);
    return w + 4;
}
inline void energy(Scene& s, float x, float y, float h, double ve, bool me) {
    if (ve <= 0) { s.text(x, y, 46, h, F_SMALL, A_RIGHT, FAINT, L"–"); return; }
    const COLORREF c = me ? WHITE : veColor(ve);
    s.bolt(x + 4, y + h / 2 - 5, c); s.text(x + 8, y, 38, h, F_SMALL, A_RIGHT, c, L"%.0f%%", ve * 100);
}
inline void valueRow(Scene& s, float y, const wchar_t* l, COLORREF c, const wchar_t* v) {
    s.text(14, y, 130, 22, F_SMALL, A_LEFT, DIM, L"%ls", l); s.text(100, y, s.w - 114, 22, F_TEXT, A_RIGHT, c, L"%ls", v);
}

// ---------- sesja ----------
inline void buildSession(Scene& s, const Data& d) {
    const View& v = d.v;
    s.reset(500, 66);
    const auto cell = [&](float x, const wchar_t* l) { s.text(x, 9, 110, 16, F_TITLE, A_LEFT, DIM, L"%ls", l); };
    cell(16, d.info.mSession >= 10 ? L"WYŚCIG" : d.info.mSession >= 5 && d.info.mSession <= 8 ? L"KWALIFIKACJE" : L"TRENING");
    if (v.timeLeft >= 0) {
        const int t = (int)v.timeLeft;
        if (t >= 3600) s.text(16, 26, 90, 30, F_MID, A_LEFT, WHITE, L"%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60);
        else s.text(16, 26, 90, 30, F_MID, A_LEFT, t < 300 ? AMBER : WHITE, L"%02d:%02d", t / 60, t % 60);
    } else s.text(16, 26, 90, 30, F_MID, A_LEFT, WHITE, L"%d okr.", v.maxLaps ? v.maxLaps : 0);
    const LMUVehicleScoring* me = v.rel[REL_SIDE].car;
    const ClassLook look = classLook(me ? me->mVehicleClass : "");
    s.dot(127, 17.5f, 8, look.color); s.text(135, 9, 76, 16, F_TITLE, A_LEFT, DIM, L"%ls", look.name);
    s.text(122, 26, 40, 30, F_MID, A_LEFT, WHITE, L"P%d", v.classPlace); s.text(v.classPlace > 9 ? 161.f : 149.f, 28, 40, 28, F_SMALL, A_LEFT, DIM, L"/ %d", v.classCars);
    cell(212, L"OGÓLNIE"); s.text(212, 26, 70, 30, F_MID, A_LEFT, WHITE, L"P%d", v.place);
    cell(290, L"OKRĄŻENIE");
    s.text(290, 26, 40, 30, F_MID, A_LEFT, WHITE, L"%d", v.lap);
    if (v.maxLaps || v.lapsToGo > 0) s.text(v.lap > 99 ? 326.f : v.lap > 9 ? 316.f : 306.f, 28, 60, 28, F_SMALL, A_LEFT, DIM, v.maxLaps ? L"/ %d" : L"/ ~%d", v.maxLaps ? v.maxLaps : (int)std::ceil(v.lap - 1 + v.lapsToGo));
    cell(374, L"LIMITY");
    if (v.limitsMax > 0) s.text(374, 26, 60, 30, F_MID, A_LEFT, v.limits >= v.limitsMax - 1 ? RED : v.limits > 0 ? AMBER : WHITE, L"%.0f/%.0f", v.limits, v.limitsMax); else s.text(374, 26, 60, 30, F_MID, A_LEFT, FAINT, L"–");
    cell(438, L"CZAS");
    const int tod = (int)clampd(d.info.mTimeOfDay, 0, 86399);
    s.text(438, 26, 56, 30, F_MID, A_LEFT, WHITE, L"%d:%02d", tod / 3600, tod / 60 % 60);
}

// ---------- delta, flagi i kary ----------
inline void buildMain(Scene& s, const Data& d) {
    const View& v = d.v;
    COLORREF bar = 0, ink = BLACK; const wchar_t* msg = nullptr;
    if (v.fcy) { bar = AMBER; msg = L"FULL COURSE YELLOW"; }
    else if (v.blue) { bar = BLUE; ink = WHITE; msg = L"NIEBIESKA FLAGA"; }
    else if (v.yellow) { bar = AMBER; msg = L"ŻÓŁTA FLAGA"; }
    else if (v.penalties > 0) { bar = RED; ink = WHITE; msg = L"MASZ KARĘ DO ODBYCIA"; }
    s.reset(300, msg ? 140.f : 104.f);
    wchar_t b[16];
    s.title(L"DELTA DO NAJLEPSZEGO");
    if (v.pred > 0) { lapText(b, v.pred); s.text(180, 7, 106, 20, F_SMALL, A_RIGHT, DIM, L"%ls", b); }
    s.rect(14, 82, 272, 6, LINE, 3);
    if (v.hasDelta) {
        const double x = clampd(v.delta, -99.99, 99.99);
        const COLORREF c = x <= -0.005 ? GREEN : x >= 0.005 ? RED : WHITE;
        s.text(14, 32, 272, 44, F_BIG, A_CENTER, c, L"%+.2f", x);
        const float w = (float)(clampd(std::fabs(x), 0, 1.5) / 1.5 * 135);
        if (w >= 1) s.rect(x < 0 ? 150 - w : 150, 82, w, 6, c, 3);
        s.rect(149, 78, 2, 14, WHITE);
    } else { s.text(14, 32, 272, 44, F_BIG, A_CENTER, FAINT, L"–.––"); s.rect(149, 78, 2, 14, FAINT); }
    if (msg) s.chip(8, 102, 284, 30, bar, ink, F_NUM, msg);
}

// ---------- pasek LIFT ----------
inline void buildLift(Scene& s, const Data& d) {
    const Strategy& st = d.v.st;
    s.reset(360, 46);
    if (d.cue.state == CUE_LIFT || d.cue.state == CUE_COAST) {
        const bool lift = d.cue.state == CUE_LIFT;
        s.rect(0, 0, 360, 46, lift ? RED : GREEN);
        s.text(0, 0, 360, 45, F_BIG, A_CENTER, lift ? WHITE : BLACK, lift ? L"LIFT!" : L"TOCZ SIĘ");
    } else if (d.cue.state == CUE_SOON) {
        s.rect(0, 0, 360, 46, AMBER);
        s.text(0, 0, 360, 45, F_BIG, A_CENTER, BLACK, L"LIFT ZA %d m", d.cue.meters);
    } else if (!st.lift) {  // widoczne tylko w trybie ustawiania
        s.text(0, 0, 360, 46, F_TEXT, A_CENTER, DIM, L"LIFT: teraz nie trzeba");
    } else {
        if (st.liftM > 0) s.text(12, 4, 336, 21, F_NUM, A_CENTER, AMBER, L"LIFT %d m wcześniej", st.liftM);
        else s.text(12, 4, 336, 21, F_NUM, A_CENTER, AMBER, L"LIFTUJ");
        s.text(12, 25, 336, 16, F_SMALL, A_CENTER, DIM, L"oszczędź %.2f%ls na okr.", st.saving, st.liftVe ? L"%" : L" L");
    }
}

// ---------- klasyfikacja ----------
inline int g_own = 0, g_others = OTHERS_MAX, g_side = REL_SIDE;  // ilu kierowcow pokazac; ustawia buildPanel()
inline void buildStandings(Scene& s, const Data& d) {
    const View& v = d.v;
    s.reset(600, 30);
    float y = 8; int zebra = 0; wchar_t b[16], name[24];
    int pick[STAND_MAX]; const int rows = standPick(v, g_own, g_others, pick);
    for (int i = 0; i < rows; i++) {
        const StandRow& r = v.stand[pick[i]];
        if (y + 33 > 720) break;  // wysokosc okna
        if (r.header) {
            const ClassLook look = classLook(r.car->mVehicleClass);
            if (i) y += 5;
            s.dot(20, y + 11.5f, 10, look.color);
            s.text(32, y, 90, 22, F_HEAD, A_LEFT, WHITE, L"%ls", look.name); s.text(118, y, 40, 22, F_SMALL, A_LEFT, FAINT, L"%d", r.count);
            if (!i) {
                s.text(388, y, 88, 22, F_TITLE, A_CENTER, FAINT, v.race ? L"OSTATNIE" : L"NAJLEPSZE");
                s.text(468, y, 60, 22, F_TITLE, A_RIGHT, FAINT, L"STRATA"); s.text(530, y, 58, 22, F_TITLE, A_RIGHT, FAINT, L"ODSTĘP");
            } else if (r.gap > 0) { lapText(b, r.gap); s.text(392, y, 80, 22, F_SMALL, A_CENTER, FAINT, L"%ls", b); }
            y += 23; zebra = 0;
            continue;
        }
        const LMUVehicleScoring& c = *r.car; const CarX& x = carX(d, &c);
        const bool out = c.mFinishStatus >= 2, me = r.player;
        if (me) s.rect(6, y, 588, 25, g_me, 5);
        else if (zebra & 1) s.rect(6, y, 588, 25, WHITE, 5, 10);
        zebra++;
        carHead(s, d, c, y, 25, r.classPlace, me);
        driverName(c, name);
        const float tag = carTag(s, c, 296, y, 25);
        s.text(116, y, 178 - tag, 25, F_TEXT, A_LEFT | A_CUT, out ? FAINT : WHITE, L"%ls", name);
        if (r.gained) { const COLORREF g = me ? WHITE : r.gained > 0 ? GREEN : RED; s.arrow(306, y + 12.5f, r.gained > 0, g); s.text(311, y, 16, 25, F_SMALL, A_LEFT, g, L"%d", r.gained > 0 ? r.gained : -r.gained); }
        s.tyre(337, y + 12.5f, x.comp);
        energy(s, 349, y, 25, x.ve, me);
        const double t = v.race ? c.mLastLapTime : c.mBestLapTime;
        lapText(b, t);
        const bool pb = v.race && t > 0 && t <= c.mBestLapTime + 5e-4, top = r.classBest && t > 0 && (pb || !v.race);
        if (top || pb) s.chip(t < 600 ? 399.f : 395.f, y + 3.5f, t < 600 ? 68.f : 74.f, 18, top ? PURPLE : GREEN, WHITE, F_TEXT, b);
        else s.text(396, y, 72, 25, F_SMALL, A_CENTER, t <= 0 ? FAINT : me ? WHITE : DIM, L"%ls", b);
        const COLORREF ink = out ? FAINT : WHITE;
        if (r.classPlace == 1) s.text(468, y, 60, 25, F_SMALL, A_RIGHT, me ? WHITE : DIM, L"lider");
        else if (r.lapsDown > 0) s.text(470, y, 58, 25, r.lapsDown > 9 ? F_SMALL : F_TEXT, A_RIGHT, ink, L"+%d okr.", r.lapsDown);
        else if (r.gap > 0) s.text(468, y, 60, 25, F_TEXT, A_RIGHT, ink, r.gap < 100 ? L"+%.1f" : L"+%.0f", r.gap);
        else s.text(468, y, 60, 25, F_TEXT, A_RIGHT, FAINT, L"–");
        if (r.interval > 0) s.text(530, y, 58, 25, F_SMALL, A_RIGHT, me ? WHITE : r.interval < 1 ? AMBER : DIM, L"+%.1f", r.interval);
        y += 25;
    }
    s.h = y + 8;
}

// ---------- auta w poblizu ----------
inline void buildRelative(Scene& s, const Data& d) {
    const View& v = d.v;
    s.reset(440, g_side * 2 * 27 + 27 + 14);
    wchar_t name[24];
    for (int i = 0; i < g_side * 2 + 1; i++) {
        const RelRow& r = v.rel[REL_SIDE - g_side + i];
        const float y = 7 + i * 27.f;
        if (!r.used) continue;
        const LMUVehicleScoring& c = *r.car; const CarX& x = carX(d, &c);
        // Jak w grze: czerwone = o okrazenie z przodu, niebieskie = dublowany.
        const COLORREF ink = r.player ? WHITE : r.pit ? FAINT : r.lapDiff > 0 ? RGB(255, 128, 128) : r.lapDiff < 0 ? RGB(120, 178, 255) : WHITE;
        if (r.player) s.rect(6, y, 428, 26, g_me, 5);
        else if (r.lapDiff && !r.pit) s.grad(6, y, 428, 26, r.lapDiff > 0 ? RED : BLUE, 52, r.lapDiff > 0 ? RED : BLUE, 0, 5);
        else if (i & 1) s.rect(6, y, 428, 26, WHITE, 5, 10);
        carHead(s, d, c, y, 26, r.classPlace, r.player);
        driverName(c, name);
        const float tag = carTag(s, c, 294, y, 26);
        s.text(116, y, 176 - tag, 26, F_TEXT, A_LEFT | A_CUT, ink, L"%ls", name);
        s.tyre(308, y + 13, x.comp);
        energy(s, 320, y, 26, x.ve, r.player);
        if (!r.player) {
            const bool close = std::fabs(r.gap) < 1 && !r.pit;
            if (close) s.chip(374, y + 4, 54, 18, AMBER, BLACK, F_TEXT, L"");
            s.text(374, y, 49, 26, F_TEXT, A_RIGHT, close ? BLACK : ink, L"%+.1f", r.gap);
        }
    }
}

// ---------- deska rozdzielcza ----------
inline void buildDash(Scene& s, const Data& d) {
    const auto& t = d.t; const View& v = d.v;
    s.reset(360, 238);
    const double rpm = t.mEngineMaxRPM > 0 ? clampd(t.mEngineRPM / t.mEngineMaxRPM, 0, 1) : 0;
    const bool shift = rpm > 0.965;
    s.rect(14, 12, 332, 8, LINE, 4);
    const float rw = (float)(332 * clampd((rpm - 0.4) / 0.6, 0.012, 1));
    s.rect(14, 12, rw, 8, shift ? (d.blink ? BLUE : WHITE) : rpm > 0.93 ? RED : rpm > 0.86 ? AMBER : GREEN, 4);
    const double kmh = std::sqrt(t.mLocalVel.x * t.mLocalVel.x + t.mLocalVel.y * t.mLocalVel.y + t.mLocalVel.z * t.mLocalVel.z) * 3.6;
    s.text(16, 30, 110, 40, F_BIG, A_LEFT, WHITE, L"%.0f", kmh); s.text(16, 68, 110, 16, F_TITLE, A_LEFT, DIM, L"KM/H");
    if (t.mGear > 0) s.text(130, 22, 100, 66, F_HUGE, A_CENTER, shift ? BLUE : WHITE, L"%d", t.mGear);
    else s.text(130, 22, 100, 66, F_HUGE, A_CENTER, t.mGear ? RED : DIM, t.mGear ? L"R" : L"N");
    s.text(234, 30, 110, 40, F_BIG, A_RIGHT, WHITE, L"%.0f", std::floor(t.mEngineRPM / 50) * 50); s.text(234, 68, 110, 16, F_TITLE, A_RIGHT, DIM, L"OBR/MIN");

    // Kontrolki: swieca tylko wtedy, gdy cos dziala albo wymaga uwagi.
    const bool lim = t.mSpeedLimiterActive || t.mSpeedLimiter;
    const struct { const wchar_t* l; bool on; COLORREF c; } lamp[] = {{L"ŚWIATŁA", t.mHeadlights, GREEN}, {L"LIMIT", lim, d.blink ? AMBER : RGB(170, 120, 30)}, {L"TC", t.mTCActive, AMBER}, {L"ABS", t.mABSActive, AMBER},
                                                              {L"WYCIER.", t.mWiperState > 0, BLUE}};
    const float lw[] = {66, 52, 42, 44, 66}; float x = 14;
    for (int i = 0; i < 5; i++) { s.chip(x, 92, lw[i], 18, lamp[i].on ? lamp[i].c : RGB(44, 46, 53), lamp[i].on ? BLACK : FAINT, F_TITLE, lamp[i].l); x += lw[i] + 4; }
    s.engine(314, 90, 1.05f, 2, d.engine == ENG_OK ? GREEN : RED);

    const auto gauge = [&](float y, const wchar_t* l, double f, COLORREF c, const wchar_t* right, COLORREF rc) {
        s.text(16, y, 66, 18, F_TITLE, A_LEFT, DIM, L"%ls", l); s.bar(84, y + 5, 150, 8, f, c);
        s.text(238, y, 42, 18, F_TEXT, A_RIGHT, WHITE, L"%.0f%%", clampd(f, 0, 1) * 100); s.text(279, y, 67, 18, F_TITLE, A_RIGHT, rc, L"%ls", right);
    };
    wchar_t b[24] = L"";
    if (v.hasVe) { if (v.veLaps > 0) _snwprintf(b, 24, L"%.1f OKR.", v.veLaps); gauge(118, L"ENERGIA", v.ve / 100, v.veLaps > 0 && v.veLaps < 2 ? RED : BLUE, b, DIM); }
    else { if (v.fuelLaps > 0) _snwprintf(b, 24, L"%.1f OKR.", v.fuelLaps); gauge(118, L"PALIWO", t.mFuelCapacity > 0 ? v.fuel / t.mFuelCapacity : 0, v.fuelLaps > 0 && v.fuelLaps < 2 ? RED : BLUE, b, DIM); }
    if (t.mElectricBoostMotorState > 0) {
        const bool regen = t.mElectricBoostMotorState == 3, push = t.mElectricBoostMotorState == 2;
        gauge(140, L"BATERIA", t.mBatteryChargeFraction, GREEN, regen ? L"ŁADUJE" : push ? L"NAPĘD" : L"", regen ? BLUE : GREEN);
    } else {
        s.text(16, 140, 100, 18, F_TITLE, A_LEFT, DIM, L"WODA / OLEJ"); s.text(200, 140, 146, 18, F_TEXT, A_RIGHT, t.mOverheating ? RED : WHITE, L"%.0f° / %.0f°", t.mEngineWaterTemp, t.mEngineOilTemp);
    }

    // Ustawienia z kierownicy: tylko te, ktore auto ma.
    struct Tile { const wchar_t* l; double val; const wchar_t* fmt; bool on, lit; } tile[] = {
        {L"TC", (double)t.mTC, L"%.0f", t.mTCMax > 0, t.mTCActive}, {L"SLIP", (double)t.mTCSlip, L"%.0f", t.mTCSlipMax > 0, false}, {L"CUT", (double)t.mTCCut, L"%.0f", t.mTCCutMax > 0, false},
        {L"ABS", (double)t.mABS, L"%.0f", t.mABSMax > 0, t.mABSActive}, {L"BB", (1 - t.mRearBrakeBias) * 100, L"%.1f", t.mRearBrakeBias > 0, false}, {L"MAPA", (double)t.mMotorMap, L"%.0f", t.mMotorMapMax > 0, false},
        {L"MIG", (double)t.mMigration, L"%.0f", t.mMigrationMax > 0, false}, {L"ARB P", (double)t.mFrontAntiSway, L"%.0f", t.mFrontAntiSwayMax > 0, false}, {L"ARB T", (double)t.mRearAntiSway, L"%.0f", t.mRearAntiSwayMax > 0, false}};
    int n = 0, k = 0, on[9];
    for (int i = 0; i < 9; i++) if (tile[i].on) on[n++] = i;
    const int per = n > 5 ? (n + 1) / 2 : n > 0 ? n : 1;
    const auto need = [&](int i) { return 24.f + 8 * (float)wcslen(tile[on[i]].l) + (tile[on[i]].val < 10 ? 9 : tile[on[i]].fmt[2] == L'1' ? 38 : 18); };  // szerokosc wedlug tresci
    float px = 14;
    for (; k < n; k++) {
        const auto& q = tile[on[k]];
        const int first = k / per * per, last = first + per < n ? first + per : n;
        float sum = 0; for (int i = first; i < last; i++) sum += need(i);
        if (k == first) px = 14;
        const float w = (332.f - (last - first - 1) * 5) * need(k) / sum, py = 166 + k / per * 32.f;
        s.rect(px, py, w, 28, q.lit ? AMBER : WHITE, 5, q.lit ? 255 : 16);
        s.text(px + 7, py, w, 28, F_TITLE, A_LEFT, q.lit ? BLACK : DIM, L"%ls", q.l); s.text(px, py, w - 7, 28, F_NUM, A_RIGHT, q.lit ? BLACK : WHITE, q.fmt, q.val);
        px += w + 5;
    }
    s.h = n > per ? 238.f : 206.f;
}

// ---------- telemetria: wykres i inputy, razem albo osobno ----------
template <int K>  // osobne tablice dla kazdego panelu, zeby jeden nie nadpisal drugiemu punktow
inline void traceLines(Scene& s, const Data& d, float x0, float width) {
    static PathData thr, brk, str;
    const Trace& t = d.trace;
    PathData* p[3] = {&thr, &brk, &str};
    for (int i = 0; i < Trace::N; i++) {
        const int j = (t.pos + i) % Trace::N;
        const float x = x0 + i * width / (Trace::N - 1), val[3] = {t.thr[j], t.brk[j], (t.str[j] + 1) / 2};
        for (int k = 0; k < 3; k++) { p[k]->x[i] = x; p[k]->y[i] = 94 - 78 * val[k]; }
    }
    for (auto* q : p) {
        q->n = Trace::N;
        unsigned h = 2166136261u;  // wersja = skrot tresci: stojace auto nie wymusza rysowania
        for (int i = 0; i < Trace::N; i++) h = (h ^ (unsigned)(int)(q->y[i] * 8)) * 16777619u;
        q->version = (int)h;
    }
    for (int i = 0; i < 5; i++) s.rect(x0, 16 + i * 19.5f, width, 1, WHITE, 0, 14);
    s.path(&str, 1.4f, DIM, 170); s.path(&thr, 2, GREEN); s.path(&brk, 2, d.t.mABSActive ? AMBER : RED);
}
struct Pedal { double v; COLORREF c; const wchar_t* l; };
inline void pedals(const Data& d, Pedal (&p)[3]) {
    p[0] = {clampd(d.t.mUnfilteredClutch, 0, 1), BLUE, L"S"}; p[1] = {clampd(d.t.mUnfilteredBrake, 0, 1), d.t.mABSActive ? AMBER : RED, L"H"}; p[2] = {clampd(d.t.mUnfilteredThrottle, 0, 1), GREEN, L"G"};
}
inline void buildInputs(Scene& s, const Data& d) {
    s.reset(440, 108);
    traceLines<0>(s, d, 16, 336);
    Pedal p[3]; pedals(d, p);
    for (int i = 0; i < 3; i++) {
        const float x = 368 + i * 20.f, h = (float)(p[i].v * 66);
        s.rect(x, 16, 13, 66, LINE, 4); if (h >= 1) s.rect(x, 82 - h, 13, h, p[i].c, 4);
        s.text(x - 4, 85, 21, 14, F_TITLE, A_CENTER, DIM, L"%ls", p[i].l);
    }
}
inline void buildTrace(Scene& s, const Data& d) { s.reset(330, 108); traceLines<1>(s, d, 14, 302); }
inline void buildBars(Scene& s, const Data& d) {
    s.reset(104, 108);
    Pedal p[3]; pedals(d, p);
    for (int i = 0; i < 3; i++) {
        const float x = 12 + i * 29.f, h = (float)(p[i].v * 50);
        s.text(x - 4, 7, 30, 14, F_TITLE, A_CENTER, p[i].v > 0.005 ? WHITE : FAINT, L"%.0f", p[i].v * 100);
        s.rect(x, 23, 22, 50, LINE, 4); if (h >= 1) s.rect(x, 73 - h, 22, h, p[i].c, 4);
        s.text(x - 4, 75, 30, 14, F_TITLE, A_CENTER, DIM, L"%ls", p[i].l);
    }
    // Kierownica: od srodka w strone skretu.
    const float st = (float)clampd(d.t.mUnfilteredSteering, -1, 1) * 40, w = std::fabs(st);
    s.rect(12, 94, 80, 5, LINE, 2.5f); if (w >= 1) s.rect(st < 0 ? 52 - w : 52, 94, w, 5, WHITE, 2.5f); s.rect(51, 91, 2, 11, DIM);
}

// ---------- okrazenia i sektory ----------
inline void buildLaps(Scene& s, const Data& d) {
    const View& v = d.v; wchar_t b[16];
    s.reset(290, 226 + HIST * 21.f + 10);
    wchar_t tt[24]; _snwprintf(tt, 24, L"OKRĄŻENIE %d", v.lap); s.title(tt);
    if (d.t.mLapInvalidated) s.chip(202, 8, 74, 18, RED, WHITE, F_TITLE, L"NIEWAŻNE");
    const double now = d.t.mElapsedTime - d.t.mLapStartET;
    if (now > 0 && now < 5999) { const int ds = (int)(now * 10); if (ds >= 600) s.text(14, 28, 200, 42, F_BIG, A_LEFT, WHITE, L"%d:%02d.%d", ds / 600, ds / 10 % 60, ds % 10); else s.text(14, 28, 200, 42, F_BIG, A_LEFT, WHITE, L"%d.%d", ds / 10, ds % 10); }
    else s.text(14, 28, 200, 42, F_BIG, A_LEFT, FAINT, L"–");
    const struct { const wchar_t* l; double t; COLORREF c; } r[] = {{L"Ostatnie", v.last, WHITE}, {L"Najlepsze", v.best, GREEN}, {L"Idealne", v.ideal, PURPLE}, {L"Przewidywane", v.pred, v.pred > 0 && v.delta < 0 ? GREEN : WHITE}};
    for (int i = 0; i < 4; i++) { lapText(b, r[i].t); valueRow(s, 72 + i * 22.f, r[i].l, r[i].t > 0 ? r[i].c : FAINT, b); }
    for (int i = 0; i < 3; i++) {
        const float x = 12 + i * 90.f; const int c = v.sectColor[i];
        s.rect(x, 166, 86, 40, WHITE, 6, 14);
        s.text(x, 168, 86, 16, F_TITLE, A_CENTER, DIM, L"S%d", i + 1);
        s.text(x, 184, 86, 19, F_TEXT, A_CENTER, c == SEC_CLASS ? PURPLE : c == SEC_BEST ? GREEN : c == SEC_SLOW ? AMBER : FAINT, c ? L"%.3f" : L"–", v.sect[i]);
    }
    s.text(14, 211, 40, 14, F_TITLE, A_LEFT, FAINT, L"NR"); s.text(50, 211, 70, 14, F_TITLE, A_RIGHT, FAINT, L"CZAS"); s.text(126, 211, 60, 14, F_TITLE, A_RIGHT, FAINT, L"RÓŻNICA"); s.text(190, 211, 86, 14, F_TITLE, A_RIGHT, FAINT, v.hasVe ? L"ENERGIA" : L"PALIWO");
    for (int i = 0; i < HIST; i++) {
        const float y = 227 + i * 21.f;
        if (!(i & 1)) s.rect(6, y, 278, 21, WHITE, 4, 9);
        if (i >= v.histN) { s.text(14, y, 30, 21, F_SMALL, A_LEFT, FAINT, L"–"); continue; }
        const LapRec& h = v.hist[i]; const bool best = h.ok && v.best > 0 && h.time <= v.best + 5e-4;
        lapText(b, h.time);
        s.text(14, y, 30, 21, F_SMALL, A_LEFT, DIM, L"%d", h.lap); s.text(42, y, 78, 21, F_TEXT, A_RIGHT, best ? PURPLE : h.ok ? WHITE : RED, L"%ls", b);
        if (v.best > 0 && !best) s.text(126, y, 60, 21, F_SMALL, A_RIGHT, DIM, L"%+.2f", h.time - v.best);
        s.text(190, y, 86, 21, F_SMALL, A_RIGHT, DIM, v.hasVe ? L"%.2f%%" : L"%.2f L", v.hasVe ? h.ve : h.fuel);
    }
}

// ---------- paliwo i energia ----------
inline void buildFuel(Scene& s, const Data& d) {
    const View& v = d.v;
    s.reset(290, 300);
    s.title(L"PALIWO I ENERGIA");
    const auto top = [&](float x, const wchar_t* l, double now, const wchar_t* unit, double frac, bool on) {
        s.text(x, 32, 60, 26, F_TITLE, A_LEFT, DIM, L"%ls", l);
        if (on) s.text(x + 40, 28, 86, 28, F_MID, A_RIGHT, WHITE, L"%.1f%ls", now, unit); else s.text(x + 40, 28, 86, 28, F_MID, A_RIGHT, FAINT, L"–");
        s.bar(x, 58, 126, 5, on ? frac : 0, frac < 0.12 ? RED : frac < 0.25 ? AMBER : WHITE);
    };
    top(14, L"PALIWO", v.fuel, L" L", d.t.mFuelCapacity > 0 ? v.fuel / d.t.mFuelCapacity : 0.5, true);
    top(150, L"ENERGIA", v.ve, L"%", v.ve / 100, v.hasVe);
    const auto num = [&](float x, float y, bool on, double val, const wchar_t* f, COLORREF c) { if (on) s.text(x, y, 62, 21, F_TEXT, A_RIGHT, c, f, val); else s.text(x, y, 62, 21, F_TEXT, A_RIGHT, FAINT, L"–"); };
    const wchar_t* l[] = {L"Na okrążenie", L"Ostatnie okr.", L"Starczy na okr.", L"Dolać do mety"};
    for (int i = 0; i < 4; i++) s.text(14, 72 + i * 22.f, 130, 21, F_SMALL, A_LEFT, DIM, L"%ls", l[i]);
    const auto col = [&](float x, bool on, double lap, double last, double laps, double need) {
        num(x, 72, on && lap > 0, lap, L"%.2f", WHITE); num(x, 94, on && last > 0, last, L"%.2f", lap > 0 && last > lap * 1.03 ? AMBER : lap > 0 && last < lap * 0.97 ? GREEN : WHITE);
        num(x, 116, on && lap > 0, laps, L"%.1f", laps < 1.5 ? RED : laps < 3 ? AMBER : WHITE);
        if (on && lap > 0 && v.canFinishCalc) { if (need > 0) num(x, 138, true, std::ceil(need * 10) / 10, L"+%.1f", AMBER); else s.text(x, 138, 62, 21, F_TEXT, A_RIGHT, GREEN, L"OK"); } else num(x, 138, false, 0, L"", FAINT);
    };
    col(142, true, v.fuelLap, v.histN ? v.hist[0].fuel : 0, v.fuelLaps, v.fuelNeed); col(214, v.hasVe, v.veLap, v.histN ? v.hist[0].ve : 0, v.veLaps, v.veNeed);

    // Oszczedzanie: ile wolno zuzyc, zeby przejechac okrazenie lub dwa wiecej.
    s.rect(10, 166, 270, 94, BLACK, 7, 120);
    const double lap = v.hasVe ? v.veLap : v.fuelLap, now = v.hasVe ? v.ve : v.fuel, full = v.hasVe ? 100 : d.t.mFuelCapacity;
    s.text(20, 169, 172, 18, F_TITLE, A_LEFT, DIM, v.hasVe ? L"OSZCZĘDZANIE ENERGII" : L"OSZCZĘDZANIE PALIWA");
    s.text(196, 169, 74, 18, F_SMALL, A_RIGHT, FAINT, v.hasVe ? L"%% na okr." : L"L na okr.");
    const wchar_t* q[] = {L"Okrążeń", L"Cel", L"Zmiana"};
    for (int i = 0; i < 3; i++) s.text(20, 189 + i * 22.f, 70, 22, F_SMALL, A_LEFT, DIM, L"%ls", q[i]);
    const int base = lap > 0 ? (int)std::floor(now / lap) : 0;
    for (int i = 0; i < 3; i++) {
        const float x = 84 + i * 62.f; const int n = base + i;
        if (lap <= 0 || n < 1) { for (int k = 0; k < 3; k++) s.text(x, 189 + k * 22.f, 62, 22, F_TEXT, A_RIGHT, FAINT, L"–"); continue; }
        const double goal = now / n, diff = goal - lap;
        s.text(x, 189, 62, 22, F_TEXT, A_RIGHT, i ? DIM : WHITE, L"%d", n); s.text(x, 211, 62, 22, F_TEXT, A_RIGHT, WHITE, L"%.2f", goal);
        s.text(x, 233, 62, 22, F_TEXT, A_RIGHT, diff >= 0 ? GREEN : -diff / lap < 0.08 ? AMBER : RED, L"%+.2f", diff);
    }
    s.rect(10, 265, 270, 27, WHITE, 7, 14);
    s.text(20, 265, 170, 27, F_SMALL, A_LEFT, DIM, L"Okr. do mety / z baku"); 
    if (v.canFinishCalc) s.text(150, 265, 62, 27, F_TEXT, A_RIGHT, WHITE, L"%.1f", v.lapsToGo); else s.text(150, 265, 62, 27, F_TEXT, A_RIGHT, FAINT, L"–");
    if (lap > 0 && full > 0) s.text(208, 265, 64, 27, F_TEXT, A_RIGHT, WHITE, L"%.1f", full / lap); else s.text(208, 265, 64, 27, F_TEXT, A_RIGHT, FAINT, L"–");
}

// ---------- strategia ----------
inline void buildStrategy(Scene& s, const Data& d) {
    const View& v = d.v; const Strategy& st = v.st;
    s.reset(290, 154); wchar_t b[28] = L"–";
    s.title(L"STRATEGIA");
    if (!st.ok) {
        s.text(14, 34, 262, 40, F_SMALL, A_LEFT, DIM, v.race ? L"Zbieram dane o zużyciu" : L"Pojawi się w wyścigu");
        if (d.rest.pitTime > 0) { _snwprintf(b, 28, L"~%.0f s", d.rest.pitTime); valueRow(s, 70, L"Czas postoju", WHITE, b); }
        s.h = 100; return;
    }
    if (!st.stops) s.chip(168, 8, 108, 20, GREEN, BLACK, F_TITLE, L"BEZ POSTOJU");
    else if (st.pitIn > 0) { _snwprintf(b, 28, L"BOKS ZA %d OKR.", st.pitIn); s.chip(158, 8, 118, 20, st.pitIn <= 2 ? AMBER : LINE, st.pitIn <= 2 ? BLACK : WHITE, F_TITLE, b); }
    else s.chip(176, 8, 100, 20, RED, WHITE, F_TITLE, L"BOKS TERAZ");
    if (st.stops) { if (v.hasVe) _snwprintf(b, 28, L"%.0f%%  (%.0f L)", st.setVe, st.setFuel); else _snwprintf(b, 28, L"%.0f L  (+%.0f)", st.setFuel, st.addFuel); } else wcscpy(b, L"–");
    valueRow(s, 34, L"Ustaw w boksie", st.stops ? WHITE : FAINT, b);
    if (!v.hasVe || (!st.ratioKnown && !st.stops)) valueRow(s, 56, L"Fuel ratio", FAINT, L"–");
    else {
        const bool low = st.ratioKnown && st.stops && st.ratioNeed > st.ratio + 0.001;
        if (!st.ratioKnown) _snwprintf(b, 28, L"ustaw %.2f", st.ratio); else if (low) _snwprintf(b, 28, L"%.2f, zmień na %.2f", st.ratio, st.ratioNeed); else _snwprintf(b, 28, L"%.2f", st.ratio);
        valueRow(s, 56, L"Fuel ratio", low ? AMBER : WHITE, b);
    }
    _snwprintf(b, 28, L"%d", st.stops); if (st.stops && d.rest.pitTime > 0) _snwprintf(b, 28, L"%d  ·  ~%.0f s", st.stops, d.rest.pitTime);
    valueRow(s, 78, L"Postoje", WHITE, b);
    if (v.out.ok && st.stops) { _snwprintf(b, 28, v.out.lost > 0 ? L"P%d  (–%d)" : L"P%d", v.out.classPlace, v.out.lost); valueRow(s, 100, L"Po postoju", v.out.lost > 3 ? AMBER : WHITE, b); } else valueRow(s, 100, L"Po postoju", FAINT, L"–");
    if (st.lift) { _snwprintf(b, 28, L"cel %.2f%ls/okr.", st.target, st.liftVe ? L"%" : L" L"); valueRow(s, 122, L"Oszczędzanie", AMBER, b); } else valueRow(s, 122, L"Oszczędzanie", GREEN, L"nie trzeba");
}

// ---------- opony ----------
inline COLORREF heat(double t, double opt) {  // zielony w normie, dalej plynnie: niebieski = za zimna, czerwony = za goraca
    const double off = t - opt, k = clampd((std::fabs(off) - TYRE_OK) / (off < 0 ? 25 : 20), 0, 1);
    const COLORREF to = off < 0 ? BLUE : RED;
    const auto mix = [&](int a, int b) { return (int)(a + (b - a) * k); };
    return RGB(mix(GetRValue(GREEN), GetRValue(to)), mix(GetGValue(GREEN), GetGValue(to)), mix(GetBValue(GREEN), GetBValue(to)));
}
inline bool g_rawTyres = false;  // pokaz surowe temperatury warstw, do porownania z ekranem gry
inline void buildTyres(Scene& s, const Data& d) {
    s.reset(330, 226);
    s.title(L"OPONY");
    static const wchar_t* const COMP[] = {L"Miękkie", L"Średnie", L"Twarde", L"Deszczowe"};
    const int ct = d.t.mWheels[0].mCompoundType;
    if (ct < 4) { s.tyre(238, 17, ct); s.text(250, 7, 70, 20, F_SMALL, A_LEFT, WHITE, L"%ls", COMP[ct]); }
    const double left = d.v.lapsToGo > 0 && d.v.race ? d.v.lapsToGo : 0;
    for (int i = 0; i < 4; i++) {
        const auto& w = d.t.mWheels[i];
        const bool r = i & 1; const float y = i & 2 ? 132.f : 36.f, bx = r ? 198.f : 84.f, tx = r ? 250.f : 6.f;
        const double temp = tyreC(w), wear = clampd(w.mWear, 0, 1) * 100, opt = tyreOpt(w), lap = d.v.wearLap[i];
        const UINT al = r ? A_LEFT : A_RIGHT;
        s.text(bx - 8, y - 1, 64, 15, F_SMALL, A_CENTER, DIM, L"%.0f kPa", w.mPressure);
        if (w.mDetached || w.mFlat) { s.rect(bx, y + 16, 48, 62, RED, 7); s.text(bx, y + 16, 48, 62, F_SMALL, A_CENTER, WHITE, w.mDetached ? L"BRAK" : L"KAPEĆ"); }
        else {
            // Trzy pasy bieznika: wewnatrz, srodek, zewnatrz.
            // Kolor wynika z pokazanej liczby; pasy roznia sie tylko o tyle, o ile rozni sie powierzchnia (sama stygnie na prostych).
            const double mean = (w.mTemperature[0] + w.mTemperature[1] + w.mTemperature[2]) / 3;
            const COLORREF z[3] = {heat(temp + w.mTemperature[0] - mean, opt), heat(temp + w.mTemperature[1] - mean, opt), heat(temp + w.mTemperature[2] - mean, opt)};
            for (int k = 0; k < 3; k++) s.rect(bx + k * 16.5f, y + 16, 15, 62, z[k], 4, 225);
            s.text(bx, y + 16, 48, 62, F_NUM, A_CENTER, WHITE, g_rawTyres ? L"%.1f" : L"%.0f°", temp);
        }
        if (g_rawTyres) {
            s.text(tx, y + 16, 74, 17, F_SMALL, al, WHITE, L"pow. %.1f", surfaceC(w)); s.text(tx, y + 33, 74, 17, F_SMALL, al, WHITE, L"wewn. %.1f", innerC(w));
            s.text(tx, y + 50, 74, 17, F_SMALL, al, WHITE, L"kark. %.1f", carcassC(w)); s.text(tx, y + 67, 74, 17, F_SMALL, al, DIM, L"opt. %.1f", opt);
            continue;
        }
        s.text(tx, y + 14, 74, 22, F_NUM, al, wear < 30 ? RED : wear < 55 ? AMBER : WHITE, L"%.0f%%", wear);
        if (lap > 0) {
            s.text(tx, y + 35, 74, 17, F_SMALL, al, DIM, L"–%.2f / okr.", lap);
            const double end = wear - lap * left;
            if (left > 0) s.text(tx, y + 51, 74, 17, F_SMALL, al, end < 25 ? RED : end < 45 ? AMBER : DIM, end > 0 ? L"%.0f%% meta" : L"nie starczy", end);
        } else s.text(tx, y + 35, 74, 17, F_SMALL, al, FAINT, L"mierzę...");
        // Hamulec: slupek przy kole.
        const float hx = r ? 185.f : 137.f; const double bt = brakeC(w); const float bh = (float)(clampd(bt / 900, 0.04, 1) * 44);
        s.rect(hx, y + 34, 8, 44, LINE, 3); s.rect(hx, y + 78 - bh, 8, bh, bt > 750 ? RED : bt > 620 ? AMBER : bt < 150 ? BLUE : GREEN, 3);
        s.text(r ? 165.f : 135.f, y + 17, 30, 15, F_TITLE, r ? A_RIGHT : A_LEFT, DIM, L"%.0f", bt);
    }
}

// ---------- deska z oponami: dwa panele na jednym tle ----------
inline void buildCombo(Scene& s, const Data& d) {
    static Scene tyres;
    buildTyres(tyres, d); buildDash(s, d);
    const float h = std::fmax(tyres.h, s.h);
    s.shift(330, (h - s.h) / 2); tyres.shift(0, (h - tyres.h) / 2);
    s.append(tyres);
    s.w = 690; s.h = h;
    s.rect(330, 16, 1, h - 32, WHITE, 0, 30);
}

// ---------- mapa ----------
inline void buildMap(Scene& s, const Data& d) {
    s.reset(290, 223);
    const TrackMap& m = d.map;
    static PathData path;
    static int built = -1; static char builtFor[64];
    static double k = 1, ox = 0, oy = 0;
    if (built != m.version || strcmp(builtFor, m.name)) {
        built = m.version; strcpy(builtFor, m.name);
        const double w = std::fmax(1, m.maxX - m.minX), h = std::fmax(1, m.maxZ - m.minZ);
        k = std::fmin(246 / w, 180 / h);
        ox = 145 - (m.minX + m.maxX) / 2 * k; oy = 112 + (m.minZ + m.maxZ) / 2 * k;  // z swiata rosnie w gore mapy
        path.n = 0;
        for (int i = 0; i <= TrackMap::N; i++) {
            const int j = i % TrackMap::N;
            if (!m.has[j] && m.ready()) continue;  // pojedyncza dziura: laczymy
            path.x[path.n] = m.has[j] ? (float)(m.x[j] * k + ox) : NAN;
            path.y[path.n] = m.has[j] ? (float)(oy - m.z[j] * k) : NAN;
            path.n++;
        }
        path.version = m.version;
    }
    s.keep = 145;  // mapa zostaje na srodku, bez rozciagania
    if (m.filled < 2) { s.text(0, 86, 290, 50, F_TEXT, A_CENTER, DIM, L"Mapa pojawi się po okrążeniu"); return; }
    s.path(&path, 8, BLACK, 170);
    s.path(&path, 4, RGB(150, 155, 166));
    if (!m.ready()) { s.text(12, 198, 266, 18, F_SMALL, A_CENTER, DIM, L"Uczę się toru: %d%%", m.filled * 100 / TrackMap::N); }
    else if (m.has[0] && m.has[2]) {  // linia mety
        const float x = (float)(m.x[0] * k + ox), y = (float)(oy - m.z[0] * k);
        float dx = (float)((m.x[2] - m.x[0]) * k), dy = (float)(-(m.z[2] - m.z[0]) * k);
        const float l = std::sqrt(dx * dx + dy * dy);
        if (l > 0) { dx *= 7 / l; dy *= 7 / l; s.line(x - dy, y + dx, x + dy, y - dx, 2.5f, RED); }
    }
    const LMUVehicleScoring* me = nullptr;
    for (int i = d.count - 1; i >= 0; i--) {
        const auto& c = d.veh[i];
        if (c.mIsPlayer) { me = &c; continue; }
        if (c.mInGarageStall || c.mFinishStatus >= 2) continue;
        const float x = (float)(c.mPos.x * k + ox), y = (float)(oy - c.mPos.z * k);
        if (c.mInPits) { s.dot(x, y, 5, FAINT); continue; }
        const bool rival = d.v.rel[REL_SIDE].car && !strncmp(c.mVehicleClass, d.v.rel[REL_SIDE].car->mVehicleClass, 32);  // nasza klasa z miejscem
        s.dot(x, y, rival ? 16.f : 9.f, classLook(c.mVehicleClass).color);
        if (rival) { int place = 1; for (int j = 0; j < d.count; j++) place += !strncmp(d.veh[j].mVehicleClass, c.mVehicleClass, 32) && d.veh[j].mPlace < c.mPlace; s.text(x - 9, y - 8.5f, 18, 17, F_TITLE, A_CENTER, WHITE, L"%d", place); }
    }
    if (me) {
        const float x = (float)(me->mPos.x * k + ox), y = (float)(oy - me->mPos.z * k);
        s.dot(x, y, 20, WHITE); s.dot(x, y, 16, g_me); s.text(x - 9, y - 8.5f, 18, 17, F_TITLE, A_CENTER, WHITE, L"%d", d.v.classPlace);
    }
}

// ---------- pogoda ----------
inline const wchar_t* skyName(int k) {
    static const wchar_t* const N[] = {L"Bezchmurnie", L"Lekkie chmury", L"Częściowe chmury", L"Duże zachmurzenie", L"Pochmurno", L"Mżawka",
                                       L"Lekki deszcz", L"Lekki deszcz", L"Deszcz", L"Ulewa", L"Burza"};
    return k >= 0 && k <= 10 ? N[k] : L"Pogoda";
}
inline void buildWeather(Scene& s, const Data& d) {
    const auto& in = d.info; const bool fc = d.rest.fc[0].sky >= 0;
    s.reset(290, fc ? 128.f : 78.f);
    s.title(L"POGODA"); s.text(120, 7, 156, 20, F_SMALL, A_RIGHT, WHITE, L"%ls", skyName(in.mCloudCoverage));
    const double rain = clampd(in.mRaining, 0, 1) * 100;
    static const wchar_t* const GRIP[] = {L"zielony", L"niski", L"średni", L"wysoki", L"pełny"};
    static const wchar_t* const H[] = {L"TOR", L"POW.", L"DESZCZ", L"MOKRO", L"GRIP"};
    const double val[] = {in.mTrackTemp, in.mAmbientTemp, rain, d.v.wet};
    for (int i = 0; i < 5; i++) {
        const float x = 8 + i * 55.f;
        s.text(x, 31, 54, 15, F_TITLE, A_CENTER, DIM, L"%ls", H[i]);
        if (i < 4) s.text(x, 45, 54, 24, F_NUM, A_CENTER, i > 1 && val[i] > 0.5 ? BLUE : WHITE, i < 2 ? L"%.0f°" : L"%.0f%%", val[i]);
        else s.text(x, 45, 54, 24, F_SMALL, A_CENTER, WHITE, L"%ls", in.mTrackGripLevel < 5 ? GRIP[in.mTrackGripLevel] : L"–");
    }
    if (!fc) return;
    // Prognoza: 5 punktow sesji; podswietlony ten, w ktorym jestesmy.
    const int now = in.mEndET > 1 ? (int)clampd(in.mCurrentET / in.mEndET * 5, 0, 4) : 0;
    static const wchar_t* const W[] = {L"START", L"25%", L"50%", L"75%", L"META"};
    for (int i = 0; i < 5; i++) {
        const float x = 10 + i * 54.4f; const auto& f = d.rest.fc[i];
        s.rect(x, 76, 51, 43, WHITE, 6, i == now ? 52 : 14);
        const float h = (float)(f.rain / 100 * 43); if (h >= 1) s.rect(x, 119 - h, 51, h, BLUE, 6, 100);
        s.text(x, 78, 51, 16, F_TITLE, A_CENTER, i == now ? WHITE : DIM, L"%ls", W[i]); s.text(x, 94, 51, 22, F_TEXT, A_CENTER, WHITE, L"%.0f%%", f.rain);
    }
}

// ---------- radar ----------
inline void buildRadar(Scene& s, const Data& d) {
    s.reset(150, 190);
    const float cx = 75, cy = 95, m = 6.2f;  // piksele na metr
    s.keep = cx;
    for (float r : {38.f, 76.f}) for (int i = 0; i < 24; i++) { const float a = i * 0.2618f, b = a + 0.16f; s.line(cx + r * std::cos(a) * .85f, cy + r * std::sin(a), cx + r * std::cos(b) * .85f, cy + r * std::sin(b), 1, WHITE, 26); }
    bool left = false, right = false;
    for (int i = 0; i < d.radar.n; i++) {
        const RadarCar c = {std::floor(d.radar.car[i].right * 10) / 10, std::floor(d.radar.car[i].ahead * 10) / 10};
        const bool side = std::fabs(c.ahead) < 5.0f;
        left |= besideOf(c) == 1; right |= besideOf(c) == 2;
        s.rect(cx + c.right * m - 6.5f, cy - c.ahead * m - 15, 13, 30, side ? RED : std::fabs(c.ahead) < 9 ? AMBER : RGB(196, 202, 214), 4);
    }
    s.keep = 0;
    if (left) s.grad(4, 14, 34, 162, RED, 210, RED, 0, 5);
    if (right) s.grad(112, 14, 34, 162, RED, 0, RED, 210, 5);
    s.keep = cx;
    s.rect(cx - 6.5f, cy - 15, 13, 30, WHITE, 4);
}

// ---------- uszkodzenia ----------
inline bool anyDamage(const Data& d) {
    for (int x : d.t.mDentSeverity) if (x) return true;
    for (const auto& w : d.t.mWheels) if (w.mFlat || w.mDetached) return true;
    return d.t.mDetached || d.rest.aero > 0.005 || d.rest.susp > 0.005 || (d.engine != ENG_OK && !(d.engine == ENG_OFF && d.pits));  // zgaszony w boksie to nie awaria
}
inline void buildDamage(Scene& s, const Data& d) {
    s.reset(240, 186);
    s.title(L"USZKODZENIA");
    // Schemat auta jak w HUD-zie LMU. Obrys: szary = w porzadku, zolty = lekko, czerwony = mocno; brak czesci lub kola miga.
    const COLORREF OKC = RGB(118, 122, 134);
    const auto state = [&](double x) { return x > 0.2 ? RED : x > 0.005 ? AMBER : OKC; };
    // Kolejnosc wgniecen w LMU: 0 przod, dalej przeciwnie do wskazowek zegara (1 = lewy przod).
    const auto dent = [&](int k) { const int v = d.t.mDentSeverity[k]; return v > 1 ? RED : v ? AMBER : OKC; };
    const auto edge = [&](float x, float y, float x2, float y2, COLORREF c) { s.line(x, y, x2, y2, c == OKC ? 2.6f : 3.6f, c); };
    const float L = 34, R = 86, M = L + R;
    s.keep = 60;
    for (int side = 0; side < 2; side++) {
        const auto X = [&](float x) { return side ? M - x : x; };
        const COLORREF f = dent(side ? 7 : 1), m = dent(side ? 6 : 2), r = dent(side ? 5 : 3);
        edge(X(35), 48, X(39), 42, f); edge(X(39), 42, X(46), 38.5f, f); edge(X(46), 38.5f, X(50), 38, f);  // blotnik przedni
        edge(X(L), 85, X(L), 106, m);                                                                      // bok
        edge(X(35), 142, X(37), 147, r); edge(X(37), 147, X(43), 149.5f, r);                                // blotnik tylny
    }
    edge(54, 38, 66, 38, dent(0)); edge(47, 149.5f, 73, 149.5f, dent(4));
    s.rect(28, 155, 64, 8, d.t.mDetached ? (d.blink ? RED : LINE) : state(d.rest.aero), 3);                 // skrzydlo
    for (int i = 0; i < 4; i++) {
        const auto& w = d.t.mWheels[i]; const bool right = i & 1; const float y = i & 2 ? 110.f : 52.f;
        const double temp = tyreC(w), opt = tyreOpt(w), bt = brakeC(w);
        const COLORREF tyre = w.mDetached ? (d.blink ? RED : LINE) : w.mFlat ? RED : heat(temp, opt);
        s.rect(right ? 85.f : 18.f, y, 17, 29, tyre, 3);
        s.rect(right ? 77.f : 38.f, y + 5, 5, 19, bt > 750 ? RED : bt > 620 ? AMBER : bt < 150 ? BLUE : GREEN, 2);
        const COLORREF c = state(d.rest.suspW[i] >= 0 ? d.rest.suspW[i] : 0); const float a = right ? 72.f : 48.f, b = right ? 65.f : 55.f;
        s.line(a, y + 9, b, y + 14.5f, c == OKC ? 2.2f : 3.2f, c); s.line(b, y + 14.5f, a, y + 20, c == OKC ? 2.2f : 3.2f, c);  // zawieszenie
    }
    s.keep = 0;
    const auto row = [&](float y, const wchar_t* l, double x) {
        s.text(112, y, 80, 20, F_SMALL, A_LEFT, DIM, L"%ls", l);
        if (x < 0) s.text(166, y, 60, 20, F_TEXT, A_RIGHT, FAINT, L"–"); else s.text(166, y, 60, 20, F_TEXT, A_RIGHT, x > 0.005 ? state(x) : GREEN, L"%.0f%%", x * 100);
    };
    row(54, L"Aero", d.rest.aero); row(84, L"Zawieszenie", d.rest.susp);
    // Zielona = pracuje; czerwona = wylaczony, przegrzany albo bez mocy, z krotkim powodem.
    static const wchar_t* const WHY[] = {L"", L"wyłączony", L"przegrzany", L"brak mocy"};
    s.engine(150, 114, 1.7f, 2.8f, d.engine == ENG_OK ? GREEN : RED);
    if (d.engine != ENG_OK) s.text(122, 152, 104, 18, F_SMALL, A_CENTER, RED, L"%ls", WHY[d.engine]);
}

// ---------- po postoju ----------
inline void buildPitOut(Scene& s, const Data& d) {
    const PitOut& o = d.v.out;
    s.reset(330, 124);
    s.title(L"PO POSTOJU");
    if (!o.ok) { s.text(12, 44, 306, 40, F_SMALL, A_CENTER, FAINT, L"tylko w wyścigu"); return; }
    s.text(170, 7, 146, 20, F_SMALL, A_RIGHT, DIM, o.measured ? L"strata %.0f s" : L"strata ok. %.0f s", o.loss);
    s.text(10, 40, 80, 42, F_BIG, A_CENTER, WHITE, L"P%d", o.classPlace);
    if (o.lost > 0) { s.arrow(36, 96, false, RED); s.text(44, 86, 40, 20, F_TEXT, A_LEFT, RED, L"%d", o.lost); } else s.text(10, 86, 80, 20, F_SMALL, A_CENTER, GREEN, L"bez strat");
    // Miedzy kim wyjedziesz na tor (dowolna klasa).
    const struct { const LMUVehicleScoring* c; double gap; float y; } row[2] = {{o.ahead, o.gapAhead, 34}, {o.behind, -o.gapBehind, 90}};
    for (const auto& q : row) {
        s.rect(96, q.y, 226, 26, WHITE, 5, 14);
        if (!q.c) { s.text(96, q.y, 226, 26, F_SMALL, A_CENTER, FAINT, L"pusto"); continue; }
        wchar_t name[24], num[8]; driverName(*q.c, name); carNumber(*q.c, num);
        s.chip(102, q.y + 4, 34, 18, classLook(q.c->mVehicleClass).color, WHITE, F_TEXT, num[0] ? num + 1 : L"–");
        s.text(142, q.y, 122, 26, F_TEXT, A_LEFT | A_CUT, WHITE, L"%ls", name);
        s.text(262, q.y, 52, 26, F_TEXT, A_RIGHT, std::fabs(q.gap) < 2 ? AMBER : DIM, L"%+.1f", q.gap);
    }
    s.rect(96, 63, 226, 24, g_me, 5); s.text(108, 63, 180, 24, F_TEXT, A_LEFT, WHITE, L"Ty");
}

// ---------- podpowiedz w trybie ustawiania ----------
inline void buildHint(Scene& s, const Data& d) {
    s.reset(500, 138);
    s.text(10, 8, 480, 24, F_HEAD, A_CENTER, DIM, L"USTAWIASZ UKŁAD");
    s.chip(165, 34, 170, 26, g_me, WHITE, F_NUM, d.layoutName);
    s.text(10, 68, 250, 18, F_SMALL, A_RIGHT, DIM, L"przeciągnij = przesuń  ·  "); s.text(260, 68, 230, 18, F_SMALL, A_LEFT, DIM, L" bok = rozciągnij");
    s.text(10, 88, 250, 18, F_SMALL, A_RIGHT, DIM, L"kółko = rozmiar  ·  "); s.text(260, 88, 230, 18, F_SMALL, A_LEFT, DIM, L" prawy przycisk = menu");
    s.text(10, 110, 480, 20, F_TEXT, A_CENTER, WHITE, L"Esc = gotowe");
}
