// Zawartosc paneli. Kazda funkcja tylko opisuje, co narysowac; wspolrzedne dla 1920x1080, skaluje je Canvas.
#pragma once
#include "logic.h"
#include "ui.h"

struct Rest {  // dane z lokalnego REST gry; -1 = brak
    double ratio = 0, pitTime = 0, aero = -1, susp = -1;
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
    const LMUVehicleScoring* veh; int count;
    Cue cue; Rest rest; Trace trace; Radar radar; TrackMap map;
    bool blink;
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
inline ClassLook classLook(const char* c) {
    if (!strncmp(c, "Hyper", 5)) return {RGB(224, 32, 48), L"HYPERCAR"};
    if (!strncmp(c, "LMP2", 4)) return {RGB(34, 104, 232), L"LMP2"};
    if (!strncmp(c, "LMP3", 4)) return {RGB(140, 58, 206), L"LMP3"};
    if (!strncmp(c, "GTE", 3)) return {RGB(232, 120, 20), L"LMGTE"};
    if (!strncmp(c, "GT3", 3) || !strncmp(c, "LMGT3", 5)) return {RGB(14, 146, 84), L"LMGT3"};
    return {RGB(100, 108, 122), L"KLASA"};
}
inline void classBadge(Scene& s, float x, float y, const LMUVehicleScoring& c, int place) {
    s.rect(x, y, 28, 18, classLook(c.mVehicleClass).color, 4);
    s.text(x, y, 28, 18, F_TEXT, A_CENTER, WHITE, L"%d", place);
}

// ---------- glowny ----------
inline void buildMain(Scene& s, const Data& d) {
    const View& v = d.v;
    s.reset(380, 118);
    s.text(14, 7, 90, 15, F_TITLE, A_LEFT, DIM, v.classCars < v.cars ? L"KLASA" : L"POZYCJA");
    s.text(14, 20, 100, 38, F_BIG, A_LEFT, WHITE, L"P%d", v.classPlace);
    if (v.classCars < v.cars) s.text(14, 57, 100, 16, F_SMALL, A_LEFT, DIM, L"ogólnie P%d / %d", v.place, v.cars);
    else s.text(14, 57, 100, 16, F_SMALL, A_LEFT, DIM, L"z %d aut", v.cars);

    s.text(120, 7, 140, 15, F_TITLE, A_CENTER, DIM, L"DELTA");
    s.rect(120, 60, 140, 8, LINE, 4);
    if (v.hasDelta) {
        const double x = clampd(v.delta, -99.99, 99.99);
        const COLORREF c = x <= -0.005 ? GREEN : x >= 0.005 ? RED : WHITE;
        s.text(120, 20, 140, 38, F_BIG, A_CENTER, c, L"%+.2f", x);
        const float w = (float)(clampd(std::fabs(x), 0, 1.5) / 1.5 * 70);
        if (w >= 1) s.rect(x < 0 ? 190 : 190 - w, 60, w, 8, c, 4);
        s.rect(189, 57, 2, 14, WHITE);
    } else {
        s.text(120, 20, 140, 38, F_BIG, A_CENTER, FAINT, L"–.––");
        s.rect(189, 57, 2, 14, FAINT);
    }

    if (v.timeLeft >= 0) {
        const int t = (int)v.timeLeft;
        s.text(266, 7, 100, 15, F_TITLE, A_RIGHT, DIM, L"DO KOŃCA");
        if (t >= 3600) s.text(256, 20, 110, 38, F_BIG, A_RIGHT, WHITE, L"%d:%02d", t / 3600, t / 60 % 60);
        else s.text(256, 20, 110, 38, F_BIG, A_RIGHT, t < 300 ? AMBER : WHITE, L"%02d:%02d", t / 60, t % 60);
        s.text(266, 57, 100, 16, F_SMALL, A_RIGHT, DIM, t >= 3600 ? L"godz  ·  okr. %d" : L"okrążenie %d", v.lap);
    } else {
        s.text(266, 7, 100, 15, F_TITLE, A_RIGHT, DIM, L"OKRĄŻENIE");
        if (v.maxLaps) s.text(256, 20, 110, 38, F_BIG, A_RIGHT, WHITE, L"%d/%d", v.lap < v.maxLaps ? v.lap : v.maxLaps, v.maxLaps);
        else s.text(256, 20, 110, 38, F_BIG, A_RIGHT, WHITE, L"%d", v.lap);
    }

    // Dol: flaga lub kara, a gdy spokoj - czasy okrazen.
    COLORREF bar = 0, ink = BLACK;
    const wchar_t* msg = nullptr;
    if (v.fcy) { bar = AMBER; msg = L"FULL COURSE YELLOW"; }
    else if (v.blue) { bar = BLUE; ink = WHITE; msg = L"NIEBIESKA FLAGA"; }
    else if (v.yellow) { bar = AMBER; msg = L"ŻÓŁTA FLAGA"; }
    else if (v.penalties > 0) { bar = RED; ink = WHITE; msg = L"MASZ KARĘ DO ODBYCIA"; }
    if (msg) {
        s.rect(8, 80, 364, 30, bar, 5);
        s.text(8, 80, 364, 30, F_NUM, A_CENTER, ink, L"%ls", msg);
        return;
    }
    const struct { const wchar_t* l; double t; COLORREF c; } col[3] = {
        {L"OSTATNIE", v.last, WHITE}, {L"NAJLEPSZE", v.best, PURPLE}, {L"PRZEWIDYWANE", v.pred, v.pred > 0 && v.delta < 0 ? GREEN : WHITE}};
    for (int i = 0; i < 3; i++) {
        const float x = 8 + i * 122.f;
        wchar_t b[16]; lapText(b, col[i].t);
        s.rect(x, 78, 120, 33, WHITE, 5, 12);
        s.text(x, 79, 120, 14, F_TITLE, A_CENTER, DIM, L"%ls", col[i].l);
        s.text(x, 91, 120, 19, F_TEXT, A_CENTER, col[i].t > 0 ? col[i].c : FAINT, L"%ls", b);
    }
}

// ---------- pasek LIFT ----------
inline void buildLift(Scene& s, const Data& d) {
    const Strategy& st = d.v.st;
    s.reset(380, 46);
    if (d.cue.state == CUE_LIFT || d.cue.state == CUE_COAST) {
        const bool lift = d.cue.state == CUE_LIFT;
        s.rect(0, 0, 380, 46, lift ? RED : GREEN);
        s.text(0, 0, 380, 46, F_BIG, A_CENTER, lift ? WHITE : BLACK, lift ? L"LIFT!" : L"TOCZ SIĘ");
    } else if (d.cue.state == CUE_SOON) {
        s.rect(0, 0, 380, 46, AMBER);
        s.text(0, 0, 380, 46, F_BIG, A_CENTER, BLACK, L"LIFT ZA %d m", d.cue.meters);
    } else if (!st.lift) {  // widoczne tylko w trybie ustawiania
        s.text(0, 0, 380, 46, F_TEXT, A_CENTER, DIM, L"Pasek LIFT (teraz nie trzeba)");
    } else {
        if (st.liftM > 0) s.text(12, 4, 356, 22, F_NUM, A_CENTER, AMBER, L"LIFT %d m wcześniej", st.liftM);
        else s.text(12, 4, 356, 22, F_NUM, A_CENTER, AMBER, L"LIFTUJ");
        s.text(12, 25, 356, 16, F_SMALL, A_CENTER, DIM, L"oszczędź %.2f%ls na okr.", st.saving, st.liftVe ? L"%" : L" L");
    }
}

// ---------- klasyfikacja ----------
inline void buildStandings(Scene& s, const Data& d) {
    const View& v = d.v;
    s.reset(410, 30);
    s.title(L"KLASYFIKACJA");
    s.text(258, 5, 62, 19, F_TITLE, A_RIGHT, FAINT, v.race ? L"STRATA" : L"RÓŻNICA");
    s.text(336, 5, 64, 19, F_TITLE, A_RIGHT, FAINT, v.race ? L"OSTATNIE" : L"NAJLEPSZE");
    float y = 27;
    int zebra = 0;
    for (int i = 0; i < v.standN; i++) {
        const StandRow& r = v.stand[i];
        const ClassLook look = classLook(r.car->mVehicleClass);
        if (r.header) {
            if (i) y += 5;
            s.grad(6, y, 398, 19, look.color, 200, look.color, 0, 4);
            s.text(14, y, 120, 19, F_TITLE, A_LEFT, WHITE, L"%ls", look.name);
            s.text(330, y, 68, 19, F_TITLE, A_RIGHT, DIM, L"%d AUT", r.count);
            y += 21; zebra = 0;
            continue;
        }
        const LMUVehicleScoring& c = *r.car;
        if (r.player) s.grad(6, y, 398, 23, g_accent, 110, g_accent, 14, 4);
        else if (zebra++ & 1) s.rect(6, y, 398, 23, WHITE, 4, 9);
        const bool out = c.mFinishStatus >= 2;
        const COLORREF ink = out ? FAINT : WHITE;
        classBadge(s, 10, y + 2.5f, c, r.classPlace);
        wchar_t num[8], name[24], lap[16];
        carNumber(c, num); driverName(c, name);
        s.text(42, y, 34, 23, F_SMALL, A_LEFT, DIM, L"%ls", num);
        s.text(78, y, 142, 23, F_TEXT, A_LEFT | A_CUT, ink, L"%ls", name);
        if (out) s.text(222, y, 34, 23, F_SMALL, A_CENTER, FAINT, L"DNF");
        else if (c.mInPits || c.mInGarageStall) s.pill(224, y + 4, 30, 15, AMBER, BLACK, F_TITLE, L"PIT");
        else if (c.mNumPitstops > 0) s.text(222, y, 34, 23, F_SMALL, A_CENTER, FAINT, L"%d×", c.mNumPitstops);
        if (r.classPlace == 1) s.text(258, y, 62, 23, F_SMALL, A_RIGHT, DIM, L"lider");
        else if (r.lapsDown > 0) s.text(258, y, 62, 23, F_TEXT, A_RIGHT, ink, L"+%d okr.", r.lapsDown);
        else if (r.gap > 0) s.text(258, y, 62, 23, F_TEXT, A_RIGHT, ink, r.gap < 100 ? L"+%.1f" : L"+%.0f", r.gap);
        else s.text(258, y, 62, 23, F_TEXT, A_RIGHT, FAINT, L"–");
        const double t = v.race ? c.mLastLapTime : c.mBestLapTime;
        lapText(lap, t);
        const bool pb = v.race && t > 0 && t <= c.mBestLapTime + 5e-4;
        s.text(336, y, 64, 23, F_TEXT, A_RIGHT, t <= 0 ? FAINT : r.classBest && (pb || !v.race) ? PURPLE : pb ? GREEN : DIM, L"%ls", lap);
        y += 23;
    }
    s.h = y + 7;
}

// ---------- auta w poblizu ----------
inline void buildRelative(Scene& s, const Data& d) {
    const View& v = d.v;
    s.reset(410, REL_SIDE * 2 * 26 + 26 + 10);
    for (int i = 0; i < REL_SIDE * 2 + 1; i++) {
        const RelRow& r = v.rel[i];
        const float y = 5 + i * 26.f;
        if (r.player) s.grad(6, y, 398, 25, g_accent, 110, g_accent, 14, 4);
        else if (i & 1) s.rect(6, y, 398, 25, WHITE, 4, 9);
        if (!r.used) continue;
        const COLORREF c = r.player ? WHITE : r.pit ? DIM : r.lapDiff > 0 ? RGB(255, 122, 122) : r.lapDiff < 0 ? RGB(112, 176, 255) : WHITE;
        wchar_t name[24], num[8];
        driverName(*r.car, name); carNumber(*r.car, num);
        classBadge(s, 10, y + 3.5f, *r.car, r.classPlace);
        s.text(42, y, 34, 25, F_SMALL, A_LEFT, DIM, L"%ls", num);
        s.text(78, y, 200, 25, F_TEXT, A_LEFT | A_CUT, c, L"%ls", name);
        if (r.pit) s.pill(290, y + 5, 30, 15, AMBER, BLACK, F_TITLE, L"PIT");
        if (!r.player) {
            const bool close = std::fabs(r.gap) < 1 && !r.pit;
            s.rect(336, y + 3.5f, 62, 18, close ? AMBER : WHITE, 4, close ? 255 : 20);
            s.text(336, y + 3.5f, 56, 18, F_TEXT, A_RIGHT, close ? BLACK : c, L"%+.1f", r.gap);
        }
    }
}

// ---------- deska rozdzielcza ----------
inline void buildDash(Scene& s, const Data& d) {
    const auto& t = d.t;
    s.reset(380, 152);
    const double rpm = t.mEngineMaxRPM > 0 ? clampd(t.mEngineRPM / t.mEngineMaxRPM, 0, 1) : 0;
    const bool shift = rpm > 0.965;
    for (int i = 0; i < 15; i++) {  // diody obrotow od 65% zakresu
        const bool on = shift ? d.blink : rpm > 0.65 + i * 0.021;
        const COLORREF c = shift ? BLUE : i < 6 ? GREEN : i < 11 ? AMBER : RED;
        s.rect(10 + i * 24.15f, 9, 21, 8, on ? c : LINE, 3);
    }
    const double kmh = std::sqrt(t.mLocalVel.x * t.mLocalVel.x + t.mLocalVel.y * t.mLocalVel.y + t.mLocalVel.z * t.mLocalVel.z) * 3.6;
    s.text(14, 24, 110, 40, F_BIG, A_LEFT, WHITE, L"%.0f", kmh);
    s.text(14, 60, 110, 16, F_TITLE, A_LEFT, DIM, L"KM/H");
    if (t.mGear > 0) s.text(140, 19, 100, 64, F_HUGE, A_CENTER, shift ? BLUE : WHITE, L"%d", t.mGear);
    else s.text(140, 19, 100, 64, F_HUGE, A_CENTER, t.mGear ? RED : DIM, t.mGear ? L"R" : L"N");
    s.text(256, 24, 110, 40, F_BIG, A_RIGHT, WHITE, L"%.0f", std::floor(t.mEngineRPM / 50) * 50);  // co 50, zeby cyfry dalo sie czytac
    s.text(256, 60, 110, 16, F_TITLE, A_RIGHT, DIM, L"OBR/MIN");

    if (t.mSpeedLimiterActive || t.mSpeedLimiter) s.pill(10, 80, 360, 17, d.blink ? AMBER : RGB(150, 110, 20), BLACK, F_TITLE, L"OGRANICZNIK PRĘDKOŚCI");
    else if (t.mElectricBoostMotorState > 0) {  // hybryda
        const bool regen = t.mElectricBoostMotorState == 3, push = t.mElectricBoostMotorState == 2;
        s.text(14, 80, 60, 17, F_TITLE, A_LEFT, DIM, L"BATERIA");
        s.bar(76, 85, 220, 7, t.mBatteryChargeFraction, regen ? GREEN : push ? g_accent : BLUE);
        s.text(300, 80, 66, 17, F_SMALL, A_RIGHT, regen ? GREEN : push ? g_accent : DIM, L"%ls%.0f%%", regen ? L"+ " : push ? L"– " : L"", t.mBatteryChargeFraction * 100);
    }

    // Ustawienia z kierownicy: pokazujemy tylko to, co auto ma. TC i ABS swieca, gdy dzialaja.
    struct Tile { const wchar_t* l; double val; const wchar_t* fmt; bool on, lit; } tile[] = {
        {L"TC", (double)t.mTC, L"%.0f", t.mTCMax > 0, t.mTCActive},
        {L"SLIP", (double)t.mTCSlip, L"%.0f", t.mTCSlipMax > 0, false},
        {L"CUT", (double)t.mTCCut, L"%.0f", t.mTCCutMax > 0, false},
        {L"ABS", (double)t.mABS, L"%.0f", t.mABSMax > 0, t.mABSActive},
        {L"BB", (1 - t.mRearBrakeBias) * 100, L"%.1f", t.mRearBrakeBias > 0, false},
        {L"MIG", (double)t.mMigration, L"%.0f", t.mMigrationMax > 0, false},
        {L"MAPA", (double)t.mMotorMap, L"%.0f", t.mMotorMapMax > 0, false},
        {L"ARB P", (double)t.mFrontAntiSway, L"%.0f", t.mFrontAntiSwayMax > 0, false},
        {L"ARB T", (double)t.mRearAntiSway, L"%.0f", t.mRearAntiSwayMax > 0, false}};
    int n = 0, i = 0;
    for (const auto& x : tile) n += x.on;
    const float w = n ? (360.f - (n - 1) * 4) / n : 0;
    for (const auto& x : tile) {
        if (!x.on) continue;
        const float px = 10 + i++ * (w + 4);
        s.rect(px, 103, w, 40, x.lit ? AMBER : WHITE, 5, x.lit ? 255 : 14);
        s.text(px, 105, w, 14, F_TITLE, A_CENTER, x.lit ? BLACK : DIM, L"%ls", x.l);
        s.text(px, 118, w, 22, F_NUM, A_CENTER, x.lit ? BLACK : WHITE, x.fmt, x.val);
    }
}

// ---------- pedaly ----------
inline void buildInputs(Scene& s, const Data& d) {
    s.reset(300, 92);
    static PathData thr, brk, str;
    const Trace& t = d.trace;
    PathData* p[3] = {&thr, &brk, &str};
    for (int i = 0; i < Trace::N; i++) {
        const int j = (t.pos + i) % Trace::N;
        const float x = 10 + i * 222.f / (Trace::N - 1), val[3] = {t.thr[j], t.brk[j], (t.str[j] + 1) / 2};
        for (int k = 0; k < 3; k++) { p[k]->x[i] = x; p[k]->y[i] = 80 - 68 * val[k]; }
    }
    for (auto* q : p) {
        q->n = Trace::N;
        unsigned h = 2166136261u;  // wersja = skrot tresci: stojace auto nie wymusza rysowania
        for (int i = 0; i < Trace::N; i++) h = (h ^ (unsigned)(int)(q->y[i] * 8)) * 16777619u;
        q->version = (int)h;
    }
    for (int i = 0; i < 3; i++) s.rect(10, 12 + i * 34.f, 222, 1, WHITE, 0, 16);
    s.path(&str, 1.3f, DIM, 150);
    s.path(&thr, 2, GREEN);
    s.path(&brk, 2, d.t.mABSActive ? AMBER : RED);
    const struct { double v; COLORREF c; } bar[3] = {{d.t.mUnfilteredClutch, BLUE}, {d.t.mUnfilteredBrake, d.t.mABSActive ? AMBER : RED}, {d.t.mUnfilteredThrottle, GREEN}};
    for (int i = 0; i < 3; i++) {
        const float x = 242 + i * 17.f, h = (float)(clampd(bar[i].v, 0, 1) * 68);
        s.rect(x, 12, 12, 68, LINE, 3);
        if (h >= 1) s.rect(x, 80 - h, 12, h, bar[i].c, 3);
    }
}

// ---------- paliwo ----------
inline void fuelColumn(Scene& s, float x, double now, double lap, double laps, double need, bool finish, const wchar_t* unit) {
    const float w = 88;
    s.text(x, 28, w, 22, F_NUM, A_RIGHT, WHITE, L"%.1f%ls", now, unit);
    if (lap > 0) {
        s.text(x, 50, w, 22, F_TEXT, A_RIGHT, WHITE, L"%.2f%ls", lap, unit);
        s.text(x, 72, w, 22, F_NUM, A_RIGHT, laps < 1.5 ? RED : laps < 3 ? AMBER : WHITE, L"%.1f", laps);
    } else {
        s.text(x, 50, w, 22, F_TEXT, A_RIGHT, FAINT, L"–");
        s.text(x, 72, w, 22, F_NUM, A_RIGHT, FAINT, L"–");
    }
    if (lap <= 0 || !finish) s.text(x, 100, w, 22, F_NUM, A_RIGHT, FAINT, L"–");
    else if (need > 0) s.text(x, 100, w, 22, F_NUM, A_RIGHT, AMBER, L"+%.1f%ls", std::ceil(need * 10) / 10, unit);
    else s.text(x, 100, w, 22, F_NUM, A_RIGHT, GREEN, L"OK");
}
inline void buildFuel(Scene& s, const Data& d) {
    const View& v = d.v;
    s.reset(270, 130);
    if (v.canFinishCalc) { wchar_t b[28]; _snwprintf(b, 28, L"META ZA %.1f", v.lapsToGo); b[27] = 0; s.title(b); }
    else s.title(L"ZUŻYCIE");
    s.text(96, 5, 72, 19, F_TITLE, A_RIGHT, DIM, L"PALIWO");
    s.text(188, 5, 72, 19, F_TITLE, A_RIGHT, DIM, L"ENERGIA");
    const wchar_t* l[] = {L"Zostało", L"Na okrążenie", L"Okrążeń", L"Dolać do mety"};
    const float y[] = {28, 50, 72, 100};
    for (int i = 0; i < 4; i++) s.text(12, y[i], 90, 22, F_SMALL, A_LEFT, DIM, L"%ls", l[i]);
    s.rect(12, 96, 246, 1, LINE);
    fuelColumn(s, 80, v.fuel, v.fuelLap, v.fuelLaps, v.fuelNeed, v.canFinishCalc, L" L");
    if (v.hasVe) fuelColumn(s, 172, v.ve, v.veLap, v.veLaps, v.veNeed, v.canFinishCalc, L"%");
    else for (float yy : y) s.text(172, yy, 88, 22, F_NUM, A_RIGHT, FAINT, L"–");
}

// ---------- strategia ----------
inline void buildStrategy(Scene& s, const Data& d) {
    const View& v = d.v; const Strategy& st = v.st;
    s.reset(270, 152);
    const wchar_t* l[] = {L"W boksie ustaw", v.hasVe ? L"Da to paliwa" : L"Dolejesz", L"Fuel ratio", L"Czas postoju"};
    for (int i = 0; i < 4; i++) s.text(12, 28 + i * 22.f, 110, 22, F_SMALL, A_LEFT, DIM, L"%ls", l[i]);
    s.rect(12, 118, 246, 1, LINE);
    s.text(12, 122, 60, 22, F_SMALL, A_LEFT, DIM, L"Lift");
    const float x = 110, w = 150;
    if (d.rest.pitTime > 0 && (!st.ok || st.stops)) s.text(x, 94, w, 22, F_TEXT, A_RIGHT, WHITE, L"~%.0f s", d.rest.pitTime);
    else s.text(x, 94, w, 22, F_TEXT, A_RIGHT, FAINT, L"–");
    if (!st.ok) {
        s.title(v.race ? L"STRATEGIA: ZBIERAM DANE" : L"STRATEGIA: W WYŚCIGU");
        for (float y : {28.f, 50.f, 72.f, 122.f}) s.text(x, y, w, 22, F_TEXT, A_RIGHT, FAINT, L"–");
        return;
    }
    wchar_t t[28]; _snwprintf(t, 28, L"POSTOJE: %d", st.stops); t[27] = 0;
    s.title(t);
    if (st.stops > 0) {
        if (st.pitIn > 0) s.text(130, 5, 130, 19, F_TEXT, A_RIGHT, st.pitIn <= 2 ? AMBER : WHITE, L"boks za %d okr.", st.pitIn);
        else s.pill(174, 6, 86, 17, RED, WHITE, F_TITLE, L"BOKS TERAZ");
        if (v.hasVe) {
            s.text(x, 28, w, 22, F_NUM, A_RIGHT, WHITE, L"%.0f%%", st.setVe);
            s.text(x, 50, w, 22, F_TEXT, A_RIGHT, WHITE, L"%.0f L (+%.0f)", st.setFuel, st.addFuel);
        } else {
            s.text(x, 28, w, 22, F_NUM, A_RIGHT, WHITE, L"%.0f L", st.setFuel);
            s.text(x, 50, w, 22, F_TEXT, A_RIGHT, WHITE, L"+%.0f L", st.addFuel);
        }
    } else {
        s.text(x, 28, w, 22, F_TEXT, A_RIGHT, GREEN, L"bez postoju");
        s.text(x, 50, w, 22, F_TEXT, A_RIGHT, FAINT, L"–");
    }
    if (!v.hasVe || (!st.ratioKnown && !st.stops)) s.text(x, 72, w, 22, F_TEXT, A_RIGHT, FAINT, L"–");
    else if (!st.ratioKnown) s.text(x, 72, w, 22, F_TEXT, A_RIGHT, WHITE, L"ustaw %.2f", st.ratio);
    else if (st.stops && st.ratioNeed > st.ratio + 0.001) s.text(x, 72, w, 22, F_TEXT, A_RIGHT, AMBER, L"%.2f » %.2f", st.ratio, st.ratioNeed);
    else s.text(x, 72, w, 22, F_TEXT, A_RIGHT, WHITE, L"%.2f", st.ratio);
    if (st.lift) s.text(60, 122, 200, 22, F_TEXT, A_RIGHT, AMBER, L"cel %.2f%ls/okr.", st.target, st.liftVe ? L"%" : L" L");
    else s.text(60, 122, 200, 22, F_TEXT, A_RIGHT, GREEN, L"nie trzeba");
}

// ---------- opony ----------
inline COLORREF heat(double t, double opt) {  // niebieski - zielony - czerwony, plynnie
    const double x = clampd((t - opt) / 25, -1, 1);
    const auto mix = [](COLORREF a, COLORREF b, double k) {
        return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * k), (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * k), (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * k));
    };
    const double k = clampd((std::fabs(x) - 0.3) / 0.7, 0, 1);
    return mix(GREEN, x < 0 ? BLUE : RED, k);
}
inline void buildTyres(Scene& s, const Data& d) {
    s.reset(270, 164);
    s.title(L"OPONY");
    static const wchar_t* const COMP[] = {L"SOFT", L"MEDIUM", L"HARD", L"WET"};
    static const COLORREF CC[] = {RGB(240, 70, 70), AMBER, WHITE, BLUE};
    const int ct = d.t.mWheels[0].mCompoundType;
    if (ct < 4) s.text(70, 5, 80, 19, F_TITLE, A_LEFT, CC[ct], L"%ls", COMP[ct]);
    double worst = 0;
    for (double w : d.v.wearLap) worst = std::fmax(worst, w);
    if (worst > 0) s.text(140, 5, 120, 19, F_SMALL, A_RIGHT, DIM, L"–%.1f%% na okr.", worst);
    for (int i = 0; i < 4; i++) {
        const auto& w = d.t.mWheels[i];
        const float x = i & 1 ? 138.f : 8.f, y = i & 2 ? 94.f : 28.f;
        const double temp = w.mTireCarcassTemperature - 273.15, wear = clampd(w.mWear, 0, 1) * 100;
        const double opt = w.mOptimalTemp > 20 && w.mOptimalTemp < 200 ? w.mOptimalTemp : 85;
        s.rect(x, y, 124, 62, WHITE, 5, 11);
        if (w.mDetached || w.mFlat) {
            s.rect(x, y, 124, 62, RED, 5, 70);
            s.text(x, y, 124, 40, F_NUM, A_CENTER, WHITE, w.mDetached ? L"BRAK KOŁA" : L"KAPEĆ");
        } else {
            for (int k = 0; k < 3; k++) s.rect(x + 7 + k * 9.f, y + 8, 8, 28, heat(w.mTemperature[k] - 273.15, opt), 2);  // lewa, srodek, prawa
            s.text(x + 40, y + 5, 40, 20, F_NUM, A_LEFT, heat(temp, opt), L"%.0f°", temp);
            s.text(x + 74, y + 5, 44, 20, F_NUM, A_RIGHT, wear < 30 ? RED : wear < 55 ? AMBER : WHITE, L"%.0f%%", wear);
            s.bar(x + 40, y + 29, 78, 5, wear / 100, wear < 30 ? RED : wear < 55 ? AMBER : GREEN);
        }
        s.text(x + 7, y + 41, 60, 17, F_SMALL, A_LEFT, DIM, L"%.0f kPa", w.mPressure);
        s.text(x + 60, y + 41, 58, 17, F_SMALL, A_RIGHT, DIM, L"ham. %.0f°", w.mBrakeTemp);
    }
}

// ---------- okrazenia i sektory ----------
inline void buildLaps(Scene& s, const Data& d) {
    const View& v = d.v;
    s.reset(270, 82 + HIST * 20.f + 8);
    s.title(L"OKRĄŻENIA");
    wchar_t b[16];
    if (v.ideal > 0) { lapText(b, v.ideal); s.text(110, 5, 150, 19, F_SMALL, A_RIGHT, PURPLE, L"idealne %ls", b); }
    for (int i = 0; i < 3; i++) {
        const float x = 8 + i * 86.f;
        const int c = v.sectColor[i];
        const COLORREF bg = c == SEC_CLASS ? PURPLE : c == SEC_BEST ? GREEN : c == SEC_SLOW ? AMBER : WHITE;
        s.rect(x, 28, 82, 34, bg, 5, c ? 44 : 10);
        s.rect(x + 6, 59, 70, 2, bg, 1, c ? 255 : 30);
        s.text(x, 29, 82, 13, F_TITLE, A_CENTER, DIM, L"S%d", i + 1);
        if (c) s.text(x, 41, 82, 18, F_TEXT, A_CENTER, WHITE, L"%.3f", v.sect[i]);
        else s.text(x, 40, 82, 18, F_TEXT, A_CENTER, FAINT, L"–");
    }
    s.text(12, 65, 30, 16, F_TITLE, A_LEFT, FAINT, L"NR");
    s.text(40, 65, 70, 16, F_TITLE, A_RIGHT, FAINT, L"CZAS");
    s.text(116, 65, 50, 16, F_TITLE, A_RIGHT, FAINT, L"RÓŻN.");
    s.text(170, 65, 90, 16, F_TITLE, A_RIGHT, FAINT, v.hasVe ? L"ENERGIA" : L"PALIWO");
    for (int i = 0; i < HIST; i++) {
        const float y = 82 + i * 20.f;
        if (i & 1) s.rect(6, y, 258, 20, WHITE, 4, 9);
        if (i >= v.histN) { s.text(12, y, 30, 20, F_SMALL, A_LEFT, FAINT, L"–"); continue; }
        const LapRec& h = v.hist[i];
        const bool best = h.ok && v.best > 0 && h.time <= v.best + 5e-4;
        lapText(b, h.time);
        s.text(12, y, 30, 20, F_SMALL, A_LEFT, DIM, L"%d", h.lap);
        s.text(40, y, 70, 20, F_TEXT, A_RIGHT, best ? PURPLE : h.ok ? WHITE : RED, L"%ls", b);
        if (v.best > 0 && !best) s.text(116, y, 50, 20, F_SMALL, A_RIGHT, DIM, L"%+.2f", h.time - v.best);
        if (v.hasVe) s.text(170, y, 90, 20, F_SMALL, A_RIGHT, DIM, L"%.2f%%", h.ve);
        else s.text(170, y, 90, 20, F_SMALL, A_RIGHT, DIM, L"%.2f L", h.fuel);
    }
}

// ---------- mapa ----------
inline void buildMap(Scene& s, const Data& d) {
    s.reset(270, 230);
    const TrackMap& m = d.map;
    static PathData path;
    static int built = -1; static char builtFor[64];
    static double k = 1, ox = 0, oy = 0;
    if (built != m.version || strcmp(builtFor, m.name)) {
        built = m.version; strcpy(builtFor, m.name);
        const double w = std::fmax(1, m.maxX - m.minX), h = std::fmax(1, m.maxZ - m.minZ);
        k = std::fmin(234 / w, 194 / h);
        ox = 135 - (m.minX + m.maxX) / 2 * k; oy = 115 + (m.minZ + m.maxZ) / 2 * k;  // z swiata rosnie w gore mapy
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
    if (m.filled < 2) { s.text(0, 90, 270, 50, F_TEXT, A_CENTER, DIM, L"Mapa pojawi się po okrążeniu"); return; }
    s.path(&path, 7, BLACK, 200);
    s.path(&path, 3, RGB(206, 212, 224));
    if (!m.ready()) { s.text(12, 206, 246, 18, F_SMALL, A_CENTER, DIM, L"Uczę się toru: %d%%", m.filled * 100 / TrackMap::N); }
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
        s.dot((float)(c.mPos.x * k + ox), (float)(oy - c.mPos.z * k), c.mInPits ? 5 : 8, c.mInPits ? FAINT : classLook(c.mVehicleClass).color);
    }
    if (me) {
        const float x = (float)(me->mPos.x * k + ox), y = (float)(oy - me->mPos.z * k);
        s.dot(x, y, 15, WHITE); s.dot(x, y, 10, g_accent);
    }
}

// ---------- pogoda ----------
inline const wchar_t* skyName(int k) {
    static const wchar_t* const N[] = {L"Bezchmurnie", L"Lekkie chmury", L"Częściowe chmury", L"Duże zachmurzenie", L"Pochmurno", L"Mżawka",
                                       L"Lekki deszcz", L"Lekki deszcz", L"Deszcz", L"Ulewa", L"Burza"};
    return k >= 0 && k <= 10 ? N[k] : L"Pogoda";
}
inline void buildWeather(Scene& s, const Data& d) {
    const auto& in = d.info;
    const bool fc = d.rest.fc[0].sky >= 0;
    s.reset(270, fc ? 116.f : 72.f);
    s.title(skyName(in.mCloudCoverage));
    const int tod = (int)clampd(in.mTimeOfDay, 0, 86399);
    s.text(180, 5, 80, 19, F_TEXT, A_RIGHT, WHITE, L"%02d:%02d", tod / 3600, tod / 60 % 60);
    const double rain = clampd(in.mRaining, 0, 1) * 100;
    static const wchar_t* const GRIP[] = {L"zielony", L"niski", L"średni", L"wysoki", L"pełny"};
    const struct { const wchar_t* l; wchar_t v[12]; COLORREF c; } cell[5] = {{L"TOR", {}, WHITE}, {L"POWIETRZE", {}, WHITE}, {L"DESZCZ", {}, rain > 0.5 ? BLUE : WHITE},
                                                           {L"MOKRO", {}, d.v.wet > 1 ? BLUE : WHITE}, {L"GRIP", {}, WHITE}};
    for (int i = 0; i < 5; i++) {
        const float x = 6 + i * 52.f;
        s.text(x, 27, 50, 15, F_TITLE, A_CENTER, FAINT, L"%ls", i == 1 ? L"POW." : cell[i].l);
        const COLORREF c = cell[i].c;
        if (i == 0) s.text(x, 41, 50, 22, F_NUM, A_CENTER, c, L"%.0f°", in.mTrackTemp);
        else if (i == 1) s.text(x, 41, 50, 22, F_NUM, A_CENTER, c, L"%.0f°", in.mAmbientTemp);
        else if (i == 2) s.text(x, 41, 50, 22, F_NUM, A_CENTER, c, L"%.0f%%", rain);
        else if (i == 3) s.text(x, 41, 50, 22, F_NUM, A_CENTER, c, L"%.0f%%", d.v.wet);
        else s.text(x, 41, 50, 22, F_SMALL, A_CENTER, c, L"%ls", in.mTrackGripLevel < 5 ? GRIP[in.mTrackGripLevel] : L"–");
    }
    if (!fc) return;
    // Prognoza: 5 punktow sesji; podswietlony ten, w ktorym jestesmy.
    const int now = in.mEndET > 1 ? (int)clampd(in.mCurrentET / in.mEndET * 5, 0, 4) : 0;
    static const wchar_t* const W[] = {L"START", L"25%", L"50%", L"75%", L"META"};
    for (int i = 0; i < 5; i++) {
        const float x = 8 + i * 51.2f;
        const auto& f = d.rest.fc[i];
        s.rect(x, 69, 49, 39, i == now ? g_accent : WHITE, 5, i == now ? 60 : 11);
        s.text(x, 70, 49, 15, F_TITLE, A_CENTER, DIM, L"%ls", W[i]);
        s.text(x, 84, 49, 20, F_TEXT, A_CENTER, f.rain > 50 ? BLUE : f.rain > 15 ? AMBER : WHITE, L"%.0f%%", f.rain);
    }
}

// ---------- radar ----------
inline void buildRadar(Scene& s, const Data& d) {
    s.reset(150, 190);
    const float cx = 75, cy = 95, m = 6.2f;  // piksele na metr
    bool left = false, right = false;
    for (int i = 0; i < d.radar.n; i++) {
        const RadarCar c = {std::floor(d.radar.car[i].right * 10) / 10, std::floor(d.radar.car[i].ahead * 10) / 10};
        const bool side = std::fabs(c.ahead) < 5.0f;
        left |= besideOf(c) == 1;
        right |= besideOf(c) == 2;
        const float dist = std::fabs(c.ahead);
        s.rect(cx + c.right * m - 6.5f, cy - c.ahead * m - 15, 13, 30, side ? RED : dist < 9 ? AMBER : RGB(190, 198, 212), 4);
    }
    if (left) s.rect(5, 14, 6, 162, RED, 3);
    if (right) s.rect(139, 14, 6, 162, RED, 3);
    s.rect(cx - 6.5f, cy - 15, 13, 30, g_accent, 4);
}

// ---------- uszkodzenia ----------
inline bool anyDamage(const Data& d) {
    for (int x : d.t.mDentSeverity) if (x) return true;
    for (const auto& w : d.t.mWheels) if (w.mFlat || w.mDetached) return true;
    return d.t.mDetached || d.rest.aero > 0.005 || d.rest.susp > 0.005 || d.t.mOverheating;
}
inline void buildDamage(Scene& s, const Data& d) {
    s.reset(140, 152);
    s.title(L"USZKODZENIA");
    // Kolejnosc wgniecen w LMU: 0 przod, dalej przeciwnie do wskazowek zegara (1 = lewy przod).
    static const struct { int k; float x, y, w, h; } P[] = {{1, 45, 28, 12, 18}, {0, 59, 28, 22, 10}, {7, 83, 28, 12, 18}, {2, 45, 50, 9, 26},
                                                            {6, 86, 50, 9, 26}, {3, 45, 80, 12, 18}, {4, 59, 88, 22, 10}, {5, 83, 80, 12, 18}};
    for (const auto& p : P) {
        const int sev = p.k == 4 && d.t.mDetached ? 2 : d.t.mDentSeverity[p.k];
        s.rect(p.x, p.y, p.w, p.h, sev > 1 ? RED : sev ? AMBER : RGB(64, 72, 88), 3);
    }
    for (int i = 0; i < 4; i++) {
        const auto& w = d.t.mWheels[i];
        s.rect(i & 1 ? 99.f : 33.f, i & 2 ? 76.f : 32.f, 8, 18, w.mDetached || w.mFlat ? RED : FAINT, 2);
    }
    const auto row = [&](float y, const wchar_t* l, double x) {
        s.text(12, y, 70, 18, F_SMALL, A_LEFT, DIM, L"%ls", l);
        if (x < 0) s.text(70, y, 58, 18, F_TEXT, A_RIGHT, FAINT, L"–");
        else s.text(70, y, 58, 18, F_TEXT, A_RIGHT, x > 0.2 ? RED : x > 0.005 ? AMBER : GREEN, L"%.0f%%", x * 100);
    };
    if (d.t.mOverheating) s.pill(12, 106, 116, 17, RED, WHITE, F_TITLE, L"PRZEGRZANIE");
    else row(106, L"Aero", d.rest.aero);
    row(126, L"Zawieszenie", d.rest.susp);
}

// ---------- po postoju ----------
inline void buildPitOut(Scene& s, const Data& d) {
    const PitOut& o = d.v.out;
    s.reset(300, 112);
    s.title(L"PO POSTOJU");
    if (!o.ok) { s.text(12, 40, 276, 40, F_TEXT, A_CENTER, FAINT, L"tylko w wyścigu"); return; }
    s.text(150, 5, 140, 19, F_SMALL, A_RIGHT, DIM, o.measured ? L"strata %.0f s" : L"strata ok. %.0f s", o.loss);
    s.text(12, 30, 80, 40, F_BIG, A_CENTER, WHITE, L"P%d", o.classPlace);
    s.text(12, 70, 80, 16, F_SMALL, A_CENTER, DIM, L"w klasie");
    if (o.lost > 0) s.text(12, 87, 80, 18, F_TEXT, A_CENTER, RED, L"–%d", o.lost);
    else s.text(12, 87, 80, 18, F_SMALL, A_CENTER, GREEN, L"bez strat");
    // Miedzy kim wyjedziesz na tor (dowolna klasa).
    const struct { const LMUVehicleScoring* c; int place; double gap; float y; } row[2] = {{o.ahead, o.aheadPlace, o.gapAhead, 30}, {o.behind, o.behindPlace, -o.gapBehind, 78}};
    for (const auto& q : row) {
        s.rect(100, q.y, 192, 25, WHITE, 5, 12);
        if (!q.c) { s.text(100, q.y, 192, 25, F_SMALL, A_CENTER, FAINT, L"pusto"); continue; }
        wchar_t name[24]; driverName(*q.c, name);
        classBadge(s, 104, q.y + 3.5f, *q.c, q.place);
        s.text(138, q.y, 98, 25, F_TEXT, A_LEFT | A_CUT, WHITE, L"%ls", name);
        const bool close = std::fabs(q.gap) < 2;
        s.text(236, q.y, 50, 25, F_TEXT, A_RIGHT, close ? AMBER : DIM, L"%+.1f", q.gap);
    }
    s.grad(100, 57, 192, 19, g_accent, 110, g_accent, 14, 5);
    s.text(108, 57, 180, 19, F_TITLE, A_LEFT, WHITE, L"TY");
}

// ---------- podpowiedz w trybie ustawiania ----------
inline void buildHint(Scene& s, const Data& d) {
    s.reset(500, 104);
    s.text(10, 8, 480, 26, F_NUM, A_CENTER, WHITE, L"USTAWIASZ UKŁAD:");
    s.pill(165, 34, 170, 22, g_accent, BLACK, F_TEXT, d.layoutName);
    s.text(10, 62, 250, 16, F_SMALL, A_RIGHT, DIM, L"przeciągnij = przesuń  ·  ");
    s.text(260, 62, 230, 16, F_SMALL, A_LEFT, DIM, L" kółko = rozmiar panelu");
    s.text(10, 81, 250, 16, F_SMALL, A_RIGHT, DIM, L"prawy przycisk = menu  ·  ");
    s.text(260, 81, 230, 16, F_SMALL, A_LEFT, g_accent, L" Ctrl+Shift+F9 = gotowe");
}
