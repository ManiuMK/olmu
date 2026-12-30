// LMU Overlay - lekki overlay do Le Mans Ultimate.
// Tylko odczyt danych, ktore gra sama udostepnia. Rysuje na CPU i tylko wtedy, gdy cos sie zmieni.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <algorithm>
#include <winhttp.h>
#include "panels.h"
#include "pitmenu.h"
#include "engineer.h"
#include "voice.h"
#include "ai.h"
#include "talk.h"
#include "update.h"

COLORREF g_accent = RGB(0, 214, 190), g_me = RGB(222, 28, 42);

// ---------- odczyt pamieci gry ----------
class Reader {
    HANDLE map_ = nullptr;
    const LMUObjectOut* d_ = nullptr;
    mutable int idx_ = 0;
public:
    bool open() {
        if (d_) return true;
        map_ = OpenFileMappingW(FILE_MAP_READ, FALSE, L"LMU_Data");
        if (!map_) return false;
        d_ = (const LMUObjectOut*)MapViewOfFile(map_, FILE_MAP_READ, 0, 0, sizeof(LMUObjectOut));
        if (!d_) close();
        return d_ != nullptr;
    }
    void close() {
        if (d_) UnmapViewOfFile(d_);
        if (map_) CloseHandle(map_);
        d_ = nullptr; map_ = nullptr;
    }
    double et() const { return *(const volatile double*)&d_->scoring.scoringInfo.mCurrentET; }
    bool onTrack() const { return *(const volatile bool*)&d_->scoring.scoringInfo.mInRealtime; }
    // Kopiuje tylko uzywane fragmenty. false = gra wlasnie zapisywala, sprobuj za chwile.
    bool read(Snapshot& s) const {
        const auto& sc = d_->scoring;
        const auto& tl = d_->telemetry;
        const double before = et();
        s.info = sc.scoringInfo;
        s.count = s.info.mNumVehicles;
        if (s.count < 1 || s.count > LMU_MAX_VEHICLES) return false;
        memcpy(s.veh, sc.vehScoringInfo, sizeof(s.veh[0]) * s.count);
        int id = 0; bool found = false;
        for (int i = 0; i < s.count && !found; i++) if (s.veh[i].mIsPlayer) { id = s.veh[i].mID; found = true; }
        if (!found) return false;
        int idx = tl.playerVehicleIdx;
        if (idx >= LMU_MAX_VEHICLES || tl.telemInfo[idx].mID != id) {
            for (idx = 0; idx < s.count && tl.telemInfo[idx].mID != id; idx++) {}
            if (idx == s.count) return false;
        }
        s.tele = tl.telemInfo[idx];
        idx_ = idx;
        for (int i = 0; i < s.count; i++) {  // opony, energia i marka kazdego auta
            int j = i;
            if (tl.telemInfo[j].mID != s.veh[i].mID) for (j = 0; j < s.count && tl.telemInfo[j].mID != s.veh[i].mID; j++) {}
            CarX& x = s.x[i]; x = {255, 0, {}};
            char model[31] = {}, team[65] = {}; memcpy(team, s.veh[i].mVehicleName, 64);
            if (j < s.count) { const auto& t = tl.telemInfo[j]; x.comp = t.mWheels[0].mCompoundType; x.ve = t.mVirtualEnergy; memcpy(model, t.mVehicleModel, 30); }
            brandOf(model, team, x.brand);
        }
        MemoryBarrier();
        return s.info.mCurrentET == before && et() == before && s.tele.mID == id;
    }
    // Szybki podglad telemetrii gracza (kilka liczb), miedzy pelnymi odczytami.
    const LMUVehicleTelemetry& live() const { return d_->telemetry.telemInfo[idx_]; }
    const LMUVehicleTelemetry& live(int i) const { return d_->telemetry.telemInfo[i]; }
};

// ---------- REST gry ----------
// LMU wystawia na localhost:6397 menu pitstopu, uszkodzenia i prognoze. Tylko pytamy (GET), niczego nie zmieniamy.
// Osobny watek, bo odpowiedz moze sie spoznic; miedzy pytaniami spi.
class RestPoller {
    SRWLOCK lock_ = SRWLOCK_INIT;
    Rest data_;
    volatile LONG wanted_ = 0, session_ = 0;
    HANDLE thread_ = nullptr;

    static DWORD get(HINTERNET con, const wchar_t* path, char* buf, DWORD cap) {
        DWORD len = 0;
        HINTERNET req = WinHttpOpenRequest(con, L"GET", path, nullptr, nullptr, nullptr, 0);
        if (req && WinHttpSendRequest(req, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(req, nullptr)) {
            DWORD got = 0, status = 0, sz = sizeof status;
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &sz, nullptr);
            while (status == 200 && len < cap - 1 && WinHttpReadData(req, buf + len, cap - 1 - len, &got) && got) len += got;
        }
        if (req) WinHttpCloseHandle(req);
        buf[len] = 0;
        return len;
    }
    void loop() {
        constexpr DWORD CAP = 256 * 1024;
        char* b = (char*)HeapAlloc(GetProcessHeap(), 0, CAP);
        if (!b) return;
        HINTERNET ses = WinHttpOpen(L"LMU-Overlay", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0);
        if (!ses) return;
        WinHttpSetTimeouts(ses, 1000, 1000, 1000, 2000);
        HINTERNET con = WinHttpConnect(ses, L"localhost", 6397, 0);
        if (!con) return;
        LONG fcSession = -1;
        for (int n = 0;; Sleep(3000)) {
            if (!InterlockedExchange(&wanted_, 0)) continue;
            Rest r;
            AcquireSRWLockShared(&lock_); r = data_; ReleaseSRWLockShared(&lock_);
            r.ratio = pitmenu::fuelRatio(b, get(con, L"/rest/garage/PitMenu/receivePitMenu", b, CAP));
            r.pitTime = pitmenu::number(b, get(con, L"/rest/strategy/pitstop-estimate", b, CAP), 0, "total");
            const DWORD len = get(con, L"/rest/garage/UIScreen/DriverHandOffStintEnd", b, CAP);
            r.aero = pitmenu::number(b, len, -1, "wearables", "body", "aero");
            r.susp = pitmenu::maxOf(b, len, -1, "wearables", "suspension");
            for (double& x : r.suspW) x = -1;
            pitmenu::listOf(b, len, r.suspW, 4, "wearables", "suspension");
            const LONG session = InterlockedCompareExchange(&session_, 0, 0);
            if (session != fcSession || n++ % 20 == 0) {  // prognoza raz na minute
                fcSession = session;
                const DWORD l = get(con, L"/rest/sessions/weather", b, CAP);
                const char* kind = session >= 10 ? "RACE" : session >= 5 && session <= 8 ? "QUALIFY" : "PRACTICE";
                static const char* const NODE[] = {"START", "NODE_25", "NODE_50", "NODE_75", "FINISH"};
                for (int i = 0; i < 5; i++) {
                    r.fc[i].sky = (int)pitmenu::number(b, l, -1, kind, NODE[i], "WNV_SKY", "currentValue");
                    r.fc[i].temp = pitmenu::number(b, l, 0, kind, NODE[i], "WNV_TEMPERATURE", "currentValue");
                    r.fc[i].rain = clampd(pitmenu::number(b, l, 0, kind, NODE[i], "WNV_RAIN_CHANCE", "currentValue"), 0, 100);
                }
            }
            AcquireSRWLockExclusive(&lock_); data_ = r; ReleaseSRWLockExclusive(&lock_);
        }
    }
    static DWORD WINAPI run(void* self) { ((RestPoller*)self)->loop(); return 0; }

public:
    Rest get(int session) {
        InterlockedExchange(&session_, session);
        InterlockedExchange(&wanted_, 1);
        if (!thread_) thread_ = CreateThread(nullptr, 128 * 1024, run, this, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
        AcquireSRWLockShared(&lock_);
        const Rest r = data_;
        ReleaseSRWLockShared(&lock_);
        return r;
    }
};

// ---------- panele i okna ----------
enum { P_MAIN, P_LIFT, P_STAND, P_REL, P_DASH, P_INPUT, P_FUEL, P_STRAT, P_TYRES, P_LAPS, P_MAP, P_WEATHER, P_RADAR, P_DAMAGE, P_PITOUT, P_SESSION, P_COMBO, P_TRACE, P_BARS, P_HINT, P_COUNT };
constexpr int P_MENU = P_HINT;  // tyle paneli jest w menu; podpowiedz widac tylko przy ustawianiu
struct PanelDef {
    const wchar_t *key, *label;
    int w, h, x, y;  // najwiekszy rozmiar i pozycja dla 1920x1080
    int every;       // najkrotszy odstep miedzy odswiezeniami w ms; oko i tak nie zauwazy szybszych zmian strat czy opon
    void (*build)(Scene&, const Data&);
};
constexpr PanelDef DEFS[P_COUNT] = {
    {L"dash", L"Delta, flagi i kary", 300, 140, 810, 16, 150, buildMain},
    {L"lift", L"Pasek LIFT (gdy trzeba)", 360, 46, 780, 164, 0, buildLift},
    {L"standings", L"Klasyfikacja", 600, 720, 16, 92, 1000, buildStandings},
    {L"relative", L"Auta w pobliżu", 440, 203, 1126, 861, 150, buildRelative},
    {L"cockpit", L"Deska: bieg, obroty, TC/ABS", 360, 238, 754, 826, 0, buildDash},
    {L"inputs", L"Pedały i kierownica", 440, 108, 1126, 743, 0, buildInputs},
    {L"fuel", L"Paliwo i energia", 290, 300, 1614, 367, 500, buildFuel},
    {L"strategy", L"Strategia i tankowanie", 290, 154, 1614, 677, 500, buildStrategy},
    {L"tyres", L"Opony", 330, 226, 16, 838, 1000, buildTyres},
    {L"laps", L"Okrążenia i sektory", 290, 341, 1614, 16, 100, buildLaps},
    {L"map", L"Mapa toru", 290, 223, 1614, 841, 500, buildMap},
    {L"weather", L"Pogoda i prognoza", 290, 128, 1314, 16, 2000, buildWeather},
    {L"radar", L"Radar (gdy ktoś jest obok)", 150, 190, 885, 620, 0, buildRadar},
    {L"damage", L"Uszkodzenia (gdy są)", 240, 186, 1360, 154, 500, buildDamage},
    {L"pitout", L"Po postoju (gdy czeka cię boks)", 330, 124, 16, 702, 500, buildPitOut},
    {L"session", L"Sesja: czas, pozycja, okrążenie", 500, 66, 16, 16, 500, buildSession},
    {L"combo", L"Deska z oponami (zamiast dwóch osobnych)", 690, 238, 424, 826, 0, buildCombo},
    {L"trace", L"Telemetria: sam wykres", 330, 108, 1126, 743, 0, buildTrace},
    {L"bars", L"Telemetria: same inputy", 104, 108, 1462, 743, 0, buildBars},
    {L"hint", L"", 500, 138, 710, 440, 0, buildHint},
};

struct Panel {
    HWND hwnd = nullptr;
    bool visible = false;
    Canvas canvas;
    bool stale = true;
    ULONGLONG drawn = 0;

    void show(bool on) {
        if (on == visible) return;
        visible = on;
        // Kolejnosc "zawsze na wierzchu" odswiezamy przy kazdym pokazaniu.
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | (on ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
    }
};

// ---------- aplikacja ----------
constexpr UINT WM_TRAY = WM_APP + 1, WM_VOICE = WM_APP + 2, WM_AI = WM_APP + 3, WM_UPDATE = WM_APP + 4;
// Osobny uklad paneli na trening, kwalifikacje i wyscig.
struct Place { bool enabled; int x, y, size, wide = 100; bool split = false; int rows = 0, others = OTHERS_MAX; };  // split: tylko telemetria, wykres i inputy osobno
  // rows: ilu kierowcow (klasyfikacja: z naszej klasy, 0 = samo; auta w poblizu: z kazdej strony), others: z innych klas
  // size: caly panel, wide: sama szerokosc (w procentach)
constexpr int WIDE_MAX = 250;
constexpr int LAYOUTS = 3;
constexpr struct { const wchar_t *key, *label, *title; } LAYOUT_DEF[LAYOUTS] = {
    {L"practice", L"Trening", L"TRENING"}, {L"qualify", L"Kwalifikacje", L"KWALIFIKACJE"}, {L"race", L"Wyścig", L"WYŚCIG"}};
constexpr int SCALES[] = {75, 100, 125, 150, 200}, LAYOUT = 3;
enum { ID_EDIT = 1, ID_EXIT, ID_RESET, ID_FOCUS, ID_AUTO, ID_COPY, ID_VOICE, ID_SPOTTER, ID_BEEP, ID_TEST, ID_RADIO, ID_WINVOICE, ID_PANEL = 100, ID_SCALE = 200, ID_LAYOUT = 300, ID_PROFILE = 320, ID_PNEW = 345, ID_PREN, ID_PDEL, ID_PMENU, ID_ASK_OK, ID_ASK_NO, ID_TONE = 400, ID_HUMOR = 500, ID_AIMODE = 520, ID_MODEL = 540, ID_KEY = 560, ID_AITEST, ID_TALK = 580, ID_LEARN, ID_UNLEARN, ID_EARS, ID_AIERR, ID_GETVOICE, ID_LOGIN, ID_UPDATE = 600, ID_AUTOUPDATE, ID_LAUNCHER = 620, ID_GAME, ID_AUTOSTART, ID_FOLDER, ID_SEND, ID_ACCENT = 630, ID_ASK = 640, ID_ME = 650, ID_ALIGN = 660, ID_MENU = 670, ID_DONE, ID_PLAIN, ID_SPLIT, ID_RAW, ID_ROWS = 1000, ID_OTHERS = 1020, ID_SIDE = 1030, ID_NAV = 700, ID_SLIDE = 720, ID_PICK = 740, ID_THUMB = 760, ID_LAPS = 800, ID_EDGE = 900 };
constexpr const wchar_t* HUMOR[] = {L"Poważny", L"Czasem zażartuje", L"Komik"};
enum { AI_OFF, AI_KEY, AI_3LAPS, AI_LAP, AI_MODES };
constexpr const wchar_t* AI_MODE[AI_MODES] = {L"Wyłączone", L"Tylko gdy pytam (rozmowa, Ctrl+Shift+F10)", L"Gdy pytam, co 3 okrążenia i na mecie", L"Gdy pytam, co okrążenie i na mecie"};
constexpr struct { Provider who; const char *id, *alt; const wchar_t* label; } MODELS[] = {
    {CLAUDE, "claude-opus-5-6", nullptr, L"Claude Opus 5.6 (płatny, najdowcipniejszy)"},
    {CLAUDE, "claude-haiku-5-5", nullptr, L"Claude Haiku 5.5 (płatny, tani)"},
    {GROQ, "openai/gpt-oss-120b", "qwen/qwen3.8-27b", L"Groq GPT-OSS 120B (darmowy)"},
    {GROQ, "qwen/qwen3.8-27b", "openai/gpt-oss-120b", L"Groq Qwen 3.8 27B (darmowy)"},
    {CLAUDE_PLAN, "opus", "sonnet", L"Claude z abonamentu: Opus (najmądrzejszy)"},
    {CLAUDE_PLAN, "sonnet", "haiku", L"Claude z abonamentu: Sonnet (pośredni)"},
    {CLAUDE_PLAN, "haiku", "sonnet", L"Claude z abonamentu: Haiku (najszybszy)"}};
constexpr int FREE_MODEL = 2;
constexpr struct { int semitones; const wchar_t* label; } TONES[] = {{-2, L"Głęboki"}, {-1, L"Niski"}, {1, L"Domyślny"}, {2, L"Trochę wyższy"}, {3, L"Wysoki"}};

static Panel g_panel[P_COUNT];
static Scene g_last[P_COUNT];  // co jest teraz na ekranie
static Place g_place[LAYOUTS][P_COUNT];
static int g_layout = 2;               // uklad widoczny teraz
static bool g_autoLayout = true;
static Voice g_voice;
static Engineer g_engineer;
static Joker g_joker;
static LiveAi g_ai;
static int g_aiMode = AI_OFF, g_aiModel = FREE_MODEL, g_aiSaid = 0;
static bool g_aiOffByUser = false;      // sam wybral "Wylaczone": wtedy nic nie wysylamy, nawet w rozmowie
static std::string g_aiError;          // ostatni blad AI, widoczny w menu
static std::string g_aiRecent[6];
static Speech* g_aiReady = nullptr;     // komentarz czekajacy na spokojna chwile
static ULONGLONG g_aiReadyAt = 0, g_aiPause = 0;
static bool g_aiAsked = false, g_aiTest = false, g_aiLimitShown = false;  // czy prosil o to kierowca (wtedy zawsze odpowiadamy)
static std::vector<Speech*> g_aiParts;  // dalszy ciag czytanej odpowiedzi
static int g_serial = 0; static bool g_keepError = false;
enum TalkState { TALK_WAIT = -1, TALK_IDLE, TALK_RECORD, TALK_HEAR, TALK_THINK };
static Mic g_mic;
static TalkButton g_btn;
static TalkState g_talk = TALK_IDLE;
static bool g_talkHands = false, g_talkHotkey = false, g_talkWaitSaid = false;
static std::vector<int16_t> g_talkPcm;
static std::string g_talkAsk;
static chat::Turn g_turns[4];
static int g_turnN = 0;
static ULONGLONG g_userUntil = 0;  // do kiedy komunikaty dotycza ostatniego klikniecia w menu
static ULONGLONG g_talkAt = 0, g_turnAt = 0, g_learnUntil = 0;

static bool g_voiceOn = true, g_spotterOn = true, g_beepOn = true;
static Reader g_reader;
static Logic g_logic;
static RestPoller g_rest;
static Snapshot g_snap;
static Data g_data, g_demo;
static Scene g_scene;
static HWND g_main;
static UINT g_taskbarMsg, g_period;
static wchar_t g_ini[MAX_PATH], g_dir[MAX_PATH];
static int g_scale = 100, g_opacity = 88, g_maxSaving = 8;
static double g_ratioIni = 0;
static Updater g_update;
static bool g_autoUpdate = true, g_updateFound = false, g_updateReady = false;  // updateReady: jest nowsza wersja, czekamy z pytaniem, az nie bedzie jazdy
static ULONGLONG g_updateAt = 0;
static bool g_edit = false, g_hideUnfocused = true, g_live = false, g_haveView = false;
static double g_lastEt = -1;
static ULONGLONG g_lastChange = 0;

static const wchar_t* g_iniAt = g_ini;  // plik, na ktorym dzialaja iniGet i iniStr; profil podstawia tu swoj
struct At { std::wstring file; explicit At(const std::wstring& f) : file(f) { g_iniAt = file.c_str(); } ~At() { g_iniAt = g_ini; } At(const At&) = delete; };
int iniGet(const wchar_t* sec, const wchar_t* key, int def) { return GetPrivateProfileIntW(sec, key, def, g_iniAt); }
void iniStr(const wchar_t* sec, const wchar_t* key, const wchar_t* fmt, ...) {
    wchar_t b[32] = {};
    va_list ap; va_start(ap, fmt); _vsnwprintf(b, 31, fmt, ap); va_end(ap);
    WritePrivateProfileStringW(sec, key, b, g_iniAt);
}

Place& place(int i) { return g_place[g_layout][i]; }
// Telemetria jest albo jednym panelem, albo dwoma; tego drugiego wariantu nie ma wtedy nigdzie na listach.
bool exists(int i) { const bool split = place(P_INPUT).split; return i == P_INPUT ? !split : i == P_TRACE || i == P_BARS ? split : true; }
double panelScale(int i) { return g_scale / 100.0 * place(i).size / 100.0; }
double panelW(int i) { return DEFS[i].w * place(i).wide / 100.0; }  // szerokosc po rozciagnieciu, przed skala
void buildPanel(int i, Scene& s, const Data& d) {
    if (i == P_STAND) { g_own = place(i).rows; g_others = place(i).others; } else if (i == P_REL) g_side = place(i).rows;
    DEFS[i].build(s, d); s.stretch(place(i).wide / 100.f);
}
int px(double v, double k) { return (int)std::floor(v * k + 0.5); }

// Wyglad overlayow: to, co sklada sie na profil.
void saveLook() {
    iniStr(L"overlay", L"layout", L"%d", LAYOUT);
    iniStr(L"overlay", L"scale", L"%d", g_scale);
    iniStr(L"overlay", L"opacity", L"%d", g_opacity);
    iniStr(L"overlay", L"accent", L"%02X%02X%02X", GetRValue(g_accent), GetGValue(g_accent), GetBValue(g_accent));
    iniStr(L"overlay", L"my_row", L"%02X%02X%02X", GetRValue(g_me), GetGValue(g_me), GetBValue(g_me));
    iniStr(L"overlay", L"auto_layout", L"%d", g_autoLayout);
    for (int k = 0; k < LAYOUTS; k++) for (int i = 0; i < P_MENU; i++) {
        const Place& p = g_place[k][i];
        wchar_t sec[40], b[140]; _snwprintf(sec, 40, L"%ls.%ls", LAYOUT_DEF[k].key, DEFS[i].key);
        int n = _snwprintf(b, 138, i == P_INPUT ? L"enabled=%d\nx=%d\ny=%d\nsize=%d\nwidth=%d\nsplit=%d\n" : L"enabled=%d\nx=%d\ny=%d\nsize=%d\nwidth=%d\n", p.enabled, p.x, p.y, p.size, p.wide, p.split);
        if (n <= 0 || n >= 138) continue;
        if (i == P_STAND || i == P_REL) { const int m = i == P_STAND ? _snwprintf(b + n, 138 - n, L"drivers=%d\nother_classes=%d\n", p.rows, p.others) : _snwprintf(b + n, 138 - n, L"drivers=%d\n", p.rows); if (m > 0 && n + m < 138) n += m; }
        for (int c = 0; c < n; c++) if (b[c] == L'\n') b[c] = 0;  // cala sekcja naraz: kilka razy mniej zapisow na dysk
        b[n] = 0;
        WritePrivateProfileSectionW(sec, b, g_iniAt);
    }
}
void saveSettings() {
    saveLook();
    iniStr(L"overlay", L"hide_when_unfocused", L"%d", g_hideUnfocused);
    iniStr(L"strategy", L"fuel_ratio", L"%.2f", g_ratioIni);
    iniStr(L"strategy", L"max_saving_percent", L"%d", g_maxSaving);
    iniStr(L"overlay", L"last_layout", L"%d", g_layout);
    iniStr(L"overlay", L"auto_update", L"%d", g_autoUpdate);
    iniStr(L"voice", L"enabled", L"%d", g_voiceOn);
    iniStr(L"voice", L"spotter", L"%d", g_spotterOn);
    iniStr(L"voice", L"lift_beep", L"%d", g_beepOn);
    iniStr(L"voice", L"volume", L"%d", g_voice.volume);
    iniStr(L"voice", L"rate", L"%d", g_voice.rate);
    iniStr(L"voice", L"humor", L"%d", g_joker.level);
    iniStr(L"ai", L"mode", L"%d", g_aiMode);
    iniStr(L"talk", L"device", L"%d", g_btn.device);
    iniStr(L"talk", L"button", L"%d", g_btn.button);
    iniStr(L"ai", L"model", L"%d", g_aiModel);
    iniStr(L"ai", L"off_by_user", L"%d", g_aiOffByUser);
    iniStr(L"voice", L"radio", L"%d", (int)g_voice.radio);
    iniStr(L"voice", L"pitch", L"%d", g_voice.tone);
    iniStr(L"voice", L"windows_voice", L"%d", (int)g_voice.useWindows);
}

void applySize(int i) {
    Panel& p = g_panel[i];
    const double k = panelScale(i);
    p.canvas.resize(px(panelW(i), k), px(DEFS[i].h, k), k);
    p.stale = true;
    SetWindowPos(p.hwnd, nullptr, place(i).x, place(i).y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void defaultPositions() {
    const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    for (int i = 0; i < P_COUNT; i++) {  // zachowuje odstep od najblizszej krawedzi (dziala tez na 21:9)
        const auto& d = DEFS[i];
        const double k = panelScale(i);
        const int w = px(panelW(i), k), h = px(d.h, k), mid = d.x + d.w / 2;
        place(i).x = mid < 640 ? px(d.x, k) : mid > 1500 ? sw - px(1920 - d.x - d.w, k) - w : sw / 2 + px(d.x - 960, k);
        place(i).y = d.y < 640 && d.x < 1500 ? px(d.y, k) : d.y < 500 ? px(d.y, k) : sh - px(1080 - d.y - d.h, k) - h;
    }
}

bool loadLook() {  // true = zapis ze starszego wygladu: polozenia ustawione od nowa
    const int sh = GetSystemMetrics(SM_CYSCREEN);
    const bool fresh = iniGet(L"overlay", L"layout", 0) != LAYOUT;
    g_scale = (int)clampd(iniGet(L"overlay", L"scale", sh * 10 / 108), 50, 300);
    if (fresh) g_scale = (int)clampd(sh * 10 / 108, 60, 300);  // nowy wyglad: inne wymiary, wiec polozenia od nowa; wlaczone panele zostaja
    g_opacity = (int)clampd(iniGet(L"overlay", L"opacity", 88), 0, 100);
    if (fresh) g_opacity = 88;
    wchar_t b[16];
    GetPrivateProfileStringW(L"overlay", L"accent", L"00D6BE", b, 16, g_iniAt);
    const unsigned long c = wcstoul(b, nullptr, 16);
    g_accent = RGB(c >> 16 & 255, c >> 8 & 255, c & 255);
    GetPrivateProfileStringW(L"overlay", L"my_row", L"DE1C2A", b, 16, g_iniAt);
    const unsigned long r = wcstoul(b, nullptr, 16);
    g_me = RGB(r >> 16 & 255, r >> 8 & 255, r & 255);
    g_autoLayout = iniGet(L"overlay", L"auto_layout", 1) != 0;
    const int shown = g_layout;
    for (g_layout = 0; g_layout < LAYOUTS; g_layout++) {
        // Wspolne sekcje ze starszej wersji ([fuel], [map]...) sa punktem wyjscia dla wszystkich trzech ukladow.
        for (int i = 0; i < P_COUNT; i++) {
            wchar_t sec[40]; _snwprintf(sec, 40, L"%ls.%ls", LAYOUT_DEF[g_layout].key, DEFS[i].key);
            const bool on = iniGet(DEFS[i].key, L"enabled", i != P_COMBO) && !(i == P_STRAT && g_layout != 2);  // strategia ma sens w wyscigu
            place(i).enabled = i == P_HINT || iniGet(sec, L"enabled", on) != 0;
            place(i).split = i == P_INPUT && iniGet(sec, L"split", 0) != 0;
            place(i).rows = i == P_STAND ? (int)clampd(iniGet(sec, L"drivers", 0), 0, OWN_MAX) : i == P_REL ? (int)clampd(iniGet(sec, L"drivers", REL_SIDE), 1, REL_SIDE) : 0;
            place(i).others = (int)clampd(iniGet(sec, L"other_classes", OTHERS_MAX), 0, OTHERS_MAX);
            place(i).wide = i == P_HINT || fresh ? 100 : (int)clampd(iniGet(sec, L"width", 100), 100, WIDE_MAX);
            place(i).size = i == P_HINT || fresh ? 100 : (int)clampd(iniGet(sec, L"size", iniGet(DEFS[i].key, L"size", 100)), 50, 200);
        }
        defaultPositions();
        if (!fresh) for (int i = 0; i < P_MENU; i++) {
            wchar_t sec[40]; _snwprintf(sec, 40, L"%ls.%ls", LAYOUT_DEF[g_layout].key, DEFS[i].key);
            Place& p = place(i);
            const int x = iniGet(sec, L"x", iniGet(DEFS[i].key, L"x", p.x)), y = iniGet(sec, L"y", iniGet(DEFS[i].key, L"y", p.y));
            // Nowy panel laczony staje tam, gdzie gracz ma deske: ten sam rozmiar, prawy i dolny brzeg.
            if (i == P_COMBO && iniGet(sec, L"x", -99999) == -99999) {
                const Place& q = place(P_DASH); p.size = q.size; const double k = panelScale(i);
                p.x = std::max(0, q.x + px(panelW(P_DASH) - DEFS[i].w, k)); p.y = q.y;
                continue;
            }
            // Monitor mogl zniknac od ostatniego razu - wtedy zostaje pozycja domyslna.
            if (MonitorFromPoint({x + 40, y + 20}, MONITOR_DEFAULTTONULL)) { p.x = x; p.y = y; }
        }
    }
    g_layout = shown;
    return fresh;
}

bool loadSettings() {  // true = nowy uklad
    const bool fresh = loadLook();
    g_hideUnfocused = iniGet(L"overlay", L"hide_when_unfocused", 1) != 0;
    wchar_t b[16];
    GetPrivateProfileStringW(L"strategy", L"fuel_ratio", L"0", b, 16, g_ini);
    for (wchar_t* q = b; *q; q++) if (*q == L',') *q = L'.';
    g_ratioIni = clampd(wcstod(b, nullptr), 0, 2);  // 0 = czytaj z menu pitstopu w grze
    g_maxSaving = (int)clampd(iniGet(L"strategy", L"max_saving_percent", 8), 0, 20);
    g_logic.setMaxSaving(g_maxSaving / 100.0);
    g_voiceOn = iniGet(L"voice", L"enabled", 1) != 0;
    g_spotterOn = iniGet(L"voice", L"spotter", 1) != 0;
    g_beepOn = iniGet(L"voice", L"lift_beep", 1) != 0;
    g_voice.volume = (int)clampd(iniGet(L"voice", L"volume", 90), 0, 100);
    g_voice.rate = (int)clampd((int)iniGet(L"voice", L"rate", 1), -10, 10);
    g_joker.level = (int)clampd(iniGet(L"voice", L"humor", 2), 0, 2);
    g_aiMode = (int)clampd(iniGet(L"ai", L"mode", AI_OFF), 0, AI_MODES - 1);
    g_aiModel = (int)clampd(iniGet(L"ai", L"model", FREE_MODEL), 0, (int)ARRAYSIZE(MODELS) - 1);
    g_aiOffByUser = iniGet(L"ai", L"off_by_user", 0) != 0;
    g_btn.device = iniGet(L"talk", L"device", 0);
    g_btn.button = iniGet(L"talk", L"button", 0);
    g_autoUpdate = iniGet(L"overlay", L"auto_update", 1) != 0;
    g_update.testPort = iniGet(L"overlay", L"test_update_port", 0);
    g_ai.testPort = iniGet(L"ai", L"test_port", 0);
    g_ai.testPlan = iniGet(L"ai", L"test_plan", 0) != 0;
    g_voice.radio = iniGet(L"voice", L"radio", 1) != 0;
    g_voice.tone = (int)clampd((int)iniGet(L"voice", L"pitch", 1), -8, 8);
    g_voice.useWindows = iniGet(L"voice", L"windows_voice", 0) != 0;
    if (iniGet(L"voice", L"log", 0)) _snwprintf(g_voice.logPath, MAX_PATH - 1, L"%lsvoice.log", g_dir);
    g_layout = (int)clampd(iniGet(L"overlay", L"last_layout", 2), 0, LAYOUTS - 1);
    return fresh;
}

// ---------- mapy torow na dysku (folder "maps") ----------
struct MapFile { char magic[8]; float x[TrackMap::N], z[TrackMap::N]; BYTE has[TrackMap::N]; };
void mapPath(const char* track, wchar_t (&out)[MAX_PATH + 80]) {
    char safe[65] = {};
    for (int i = 0; i < 63 && track[i]; i++) safe[i] = isalnum((unsigned char)track[i]) ? track[i] : '_';
    _snwprintf(out, MAX_PATH + 79, L"%lsmaps\\%hs.map", g_dir, safe);
    out[MAX_PATH + 79] = 0;
}
void loadMap(TrackMap& m, const char* track) {
    m.reset(track);
    static MapFile f; wchar_t path[MAX_PATH + 80]; DWORD got = 0;
    mapPath(m.name, path);
    const HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    if (ReadFile(h, &f, sizeof f, &got, nullptr) && got == sizeof f && !memcmp(f.magic, "LMUMAP1", 8))
        for (int i = 0; i < TrackMap::N; i++) if (f.has[i]) m.add((i + 0.5) / TrackMap::N, f.x[i], f.z[i]);
    CloseHandle(h);
}
void saveMap(const TrackMap& m) {
    static MapFile f; wchar_t path[MAX_PATH + 80]; DWORD put = 0;
    memset(&f, 0, sizeof f); memcpy(f.magic, "LMUMAP1", 8);
    for (int i = 0; i < TrackMap::N; i++) if (m.has[i]) { f.x[i] = m.x[i]; f.z[i] = m.z[i]; f.has[i] = 1; }
    _snwprintf(path, MAX_PATH, L"%lsmaps", g_dir);
    CreateDirectoryW(path, nullptr);
    mapPath(m.name, path);
    const HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    WriteFile(h, &f, sizeof f, &put, nullptr);
    CloseHandle(h);
}

// ---------- przykladowe dane do ustawiania paneli bez gry ----------
void makeDemo(Data& d) {
    static LMUVehicleScoring car[24];
    static const char* const NAME[] = {"Anna Nowak", "Marco Rossi", "Tom Smith", "Ty", "Luc Martin", "Jan Kowalski", "Max Weber", "Ola Wrona",
                                       "Kenji Sato", "Paul Durand", "Eva Lind", "Rui Costa"};
    View& v = d.v;
    memset(&v, 0, sizeof v); memset(&d.t, 0, sizeof d.t); memset(&d.info, 0, sizeof d.info); memset(car, 0, sizeof car);
    for (int i = 0; i < 24; i++) {
        auto& c = car[i];
        const int cls = i < 8 ? 0 : i < 13 ? 1 : 2;
        strcpy(c.mVehicleClass, cls == 0 ? "Hyper" : cls == 1 ? "LMP2" : "GT3");
        strcpy(c.mDriverName, i == 18 ? "Ty" : NAME[(i * 5 + 1) % 12 == 3 ? 0 : (i * 5 + 1) % 12]);
        sprintf(c.mVehicleName, "Zespol 2026 #%d:WEC", 5 + i * 7 % 93);
        c.mPlace = (BYTE)(i + 1); c.mBestLapTime = (cls == 0 ? 207 : cls == 1 ? 217 : 237.9) + i % 5 * 0.31;
        c.mLastLapTime = c.mBestLapTime + (i % 4) * 0.42; c.mNumPitstops = (short)(i % 3 ? 1 : 0); c.mInPits = i == 16;
        const double a = 0.6 + i * 0.255;
        c.mPos = {(620 + 90 * std::sin(3 * a)) * std::cos(a), 0, (400 + 70 * std::cos(2 * a)) * std::sin(a)};
        c.mIsPlayer = i == 18;
    }
    static CarX cx[24];
    static const char* const BR[] = {"FER", "POR", "TOY", "BMW", "CAD", "PEU", "ALP", "AMR", "ORE", "ORE", "ORE", "ORE", "ORE", "COR", "BMW", "FER", "MCL", "POR", "AMR", "FOR", "LEX", "MER", "BMW", "FER"};
    for (int i = 0; i < 24; i++) { cx[i] = {(uint8_t)(i * 7 % 5 % 3), 0.18f + (i * 37 % 80) / 100.f, {}}; strcpy(cx[i].brand, BR[i]); }
    cx[18] = {1, 0.38f, {'A', 'M', 'R', 0}};
    car[15].mNumPenalties = 1;
    d.x = cx; d.veh = car; d.count = 24;
    v.race = v.hasDelta = v.hasVe = v.canFinishCalc = true;
    v.place = 19; v.cars = 24; v.classPlace = 6; v.classCars = 11;
    v.delta = -0.34; v.last = 238.412; v.best = 237.905; v.pred = 237.565; v.timeLeft = 2535; v.lap = 9;
    v.fuel = 45.2; v.fuelLap = 3.12; v.fuelLaps = 14.5; v.lapsToGo = 10.6; v.fuelNeed = -12.1;
    v.ve = 38; v.veLap = 4.21; v.veLaps = 9.0; v.veNeed = 6.6;
    v.st = {true, 1, 6, 64, 53, 41, 0.83, 0.80, true, true, true, 4.05, 0.16, 35};
    v.out = {true, true, 9, 3, 62, &car[7], &car[21], 8, 9, 1.6, 4.8};
    v.wet = 0; v.histN = HIST; v.ideal = 237.612;
    const double sec[] = {71.204, 84.930, 81.771}; const int sc[] = {SEC_BEST, SEC_SLOW, SEC_CLASS};
    for (int i = 0; i < 3; i++) { v.sect[i] = sec[i]; v.sectColor[i] = sc[i]; }
    const double lt[] = {238.412, 237.905, 238.877, 241.020, 239.114};
    for (int i = 0; i < HIST; i++) v.hist[i] = {8 - i, lt[i], 3.12, 4.21 + i * 0.03, i != 3};
    const int show[] = {-1, 0, 1, 2, -2, 8, 9, 10, -3, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23};
    for (int i : show) {
        const int f = i == -1 ? 0 : i == -2 ? 8 : 13, first = i < 0 ? f : i < 8 ? 0 : i < 13 ? 8 : 13;
        StandRow r{};
        r.car = &car[i < 0 ? f : i]; r.header = i < 0; r.count = i == -1 ? 8 : i == -2 ? 5 : 11;
        if (i >= 0) { r.player = i == 18; r.classPlace = i - first + 1; r.gap = (i - first) * 7.3; r.classBest = i == first; r.interval = i == first ? 0 : 7.3 - i % 3; r.gained = i % 5 - 2; }
        else r.gap = car[f].mBestLapTime;
        v.stand[v.standN++] = r;
    }
    const struct { int car; double gap; int lap; } R[] = {{2, 6.8, 1}, {16, 3.1, 0}, {17, 0.8, 0}, {18, 0, 0}, {19, -1.4, 0}, {9, -4.4, 1}, {21, -9.7, -1}};
    for (int i = 0; i < REL_SIDE * 2 + 1; i++) {
        const auto& c = car[R[i].car];
        v.rel[i] = {true, i == REL_SIDE, (bool)c.mInPits, c.mPlace, R[i].car < 8 ? R[i].car + 1 : R[i].car < 13 ? R[i].car - 7 : R[i].car - 12, R[i].lap, R[i].gap, &c};
    }
    auto& t = d.t;
    const double temp[] = {88, 91, 68, 108}, wear[] = {0.82, 0.79, 0.86, 0.5};
    for (int i = 0; i < 4; i++) {
        auto& w = t.mWheels[i];
        w.mTireCarcassTemperature = temp[i] + 273.15; w.mWear = wear[i]; w.mPressure = 178 + i; w.mBrakeTemp = 410 + 15 * i + 273.15;
        w.mOptimalTemp = 87 + 273.15f; w.mCompoundType = 1; v.wearLap[i] = 1.3 + i * 0.2;
        for (int k = 0; k < 3; k++) { w.mTemperature[k] = temp[i] + 273.15 + (k - 1) * 9 - 2; w.mTireInnerLayerTemperature[k] = temp[i] + 273.15 + 2; }
    }
    t.mGear = 5; t.mEngineRPM = 7420; t.mEngineMaxRPM = 8500; t.mLocalVel.z = -66.4; t.mUnfilteredThrottle = 0.86; t.mUnfilteredSteering = -0.35;
    t.mTC = 5; t.mTCMax = 11; t.mTCSlip = 4; t.mTCSlipMax = 9; t.mTCCut = 3; t.mTCCutMax = 9; t.mABS = 4; t.mABSMax = 9; t.mTCActive = true;
    t.mRearBrakeBias = 0.455; t.mMotorMap = 2; t.mMotorMapMax = 9; t.mElectricBoostMotorState = 2; t.mBatteryChargeFraction = 0.64;
    t.mFrontAntiSway = 3; t.mFrontAntiSwayMax = 5; t.mRearAntiSway = 2; t.mRearAntiSwayMax = 5;
    t.mDentSeverity[1] = 2; t.mDentSeverity[2] = 1;
    d.info.mTrackTemp = 31; d.info.mAmbientTemp = 22; d.info.mTimeOfDay = 57600; d.info.mEndET = 100; d.info.mCurrentET = 45; d.info.mCloudCoverage = 2; d.info.mTrackGripLevel = 3;
    d.rest = Rest(); d.rest.ratio = 0.83; d.rest.pitTime = 58; d.rest.aero = 0.06; d.rest.susp = 0.08; d.rest.suspW[0] = 0.08; d.rest.suspW[1] = d.rest.suspW[2] = d.rest.suspW[3] = 0;
    const double rain[] = {0, 5, 20, 60, 35};
    for (int i = 0; i < 5; i++) { d.rest.fc[i].sky = 2; d.rest.fc[i].rain = rain[i]; }
    d.trace = Trace();
    for (int i = 0; i < Trace::N; i++) {
        const double p = i % 75 / 75.0;
        d.trace.add(p < 0.5 ? 1 : p < 0.72 ? 0 : clampd((p - 0.72) * 5, 0, 1), p > 0.5 && p < 0.7 ? clampd(1 - (p - 0.5) * 4, 0, 1) : 0, std::sin(i / 14.0) * 0.5);
    }
    d.radar.n = 2; d.radar.car[0] = {-2.4f, 1.5f}; d.radar.car[1] = {0.6f, 10.5f};
    d.cue = {CUE_SOON, 120}; d.engine = ENG_OK; d.pits = false;
    t.mElapsedTime = 500; t.mLapStartET = 358.8; t.mFuelCapacity = 100; t.mHeadlights = true; t.mEngineWaterTemp = 88; t.mEngineOilTemp = 104; v.limits = 1; v.limitsMax = 4; d.info.mSession = 10;
    d.map.reset("demo");
    for (int i = 0; i < TrackMap::N; i++) {
        const double a = i * 6.28319 / TrackMap::N;
        d.map.add((i + 0.5) / TrackMap::N, (620 + 90 * std::sin(3 * a)) * std::cos(a), (400 + 70 * std::cos(2 * a)) * std::sin(a));
    }
    d.blink = true;
}

// ---------- zywe AI ----------
void balloon(const wchar_t* title, const wchar_t* text);
void popup(const wchar_t* title, const wchar_t* text);
static bool g_loginDone = false;  // sprawdzamy zaraz po probie logowania: nie pytaj w kolko

void askAi(const char* event, const Data& d) {
    if (g_ai.busy() || g_aiReady) return;
    g_keepError = false;
    const char* cls = "";
    for (int i = 0; i < d.count; i++) if (d.veh[i].mIsPlayer) cls = d.veh[i].mVehicleClass;
    char safe[33] = {}; memcpy(safe, cls, 32);
    const int n = g_aiSaid < 6 ? g_aiSaid : 6;
    const auto& m = MODELS[g_aiModel];
    const std::string f = banter::facts(d.v, d.t, d.info, safe);
    AiJob job;
    job.provider = m.who;
    if (m.who == CLAUDE_PLAN) { job.body = banter::userText(event, f, g_aiRecent, n); job.model = m.id; job.model2 = m.alt; }
    else if (m.who == GROQ) {
        job.body = banter::groqRequest(m.id, event, f, g_aiRecent, n);
        job.alt = banter::groqRequest(m.alt, event, f, g_aiRecent, n);
    } else {
        job.body = banter::request(m.id, event, f, g_aiRecent, n);
        job.fallbackHeader = banter::hasFallback(m.id);
    }
    g_ai.ask(job);
}
void dropAi() {
    if (g_aiReady) { if (g_aiReady->pcm) HeapFree(GetProcessHeap(), 0, g_aiReady->pcm); delete g_aiReady; g_aiReady = nullptr; }
}
void dropParts() {
    for (Speech* p : g_aiParts) { if (p->pcm) HeapFree(GetProcessHeap(), 0, p->pcm); delete p; }
    g_aiParts.clear();
}
// Nowe pytanie przerywa poprzednia odpowiedz.
void hushAi() { g_serial++; dropAi(); dropParts(); g_ai.hush(); g_voice.cut(); }
void spareJoke() {  // AI milczy, a kierowca pytal: ratuje nas nagrany zart
    if (const wchar_t* t = g_joker.draw(J_IDLE, GetTickCount64() / 1000.0)) g_voice.say(t, false, g_main, WM_VOICE);
}
bool talkResult(WPARAM result, Speech* s);
void planState(int s);   // 1 zalogowany, 0 nie, -1 nie wiadomo
bool quietCheck();       // true = to bylo ciche sprawdzenie, bez okienek
std::wstring aiErrorText(const wchar_t* hint) {
    wchar_t w[330] = {};
    MultiByteToWideChar(CP_UTF8, 0, g_aiError.c_str(), -1, w, 329);
    return w[0] ? std::wstring(hint) + L"\n\nPowód podany przez AI:\n" + w : hint;
}
// Logowaniem zajmuje sie sam Claude Code we wlasnym oknie; po jego zamknieciu od razu sprawdzamy, czy sie udalo.
void loginPlan(bool ask) {
    static volatile LONG busy = 0;
    if (InterlockedCompareExchange(&busy, 1, 0)) return;
    const HANDLE t = CreateThread(nullptr, 0, [](LPVOID ask) -> DWORD {
        const std::wstring exe = LiveAi::claudeExe();
        const bool go = !exe.empty() && (!ask || MessageBoxW(nullptr,
            L"Claude Code jest, ale nikt nie jest zalogowany.\n\nOtworzyć logowanie teraz? W przeglądarce wybierz konto z abonamentem Claude (Pro, Max lub wyższy). Hasła overlay nie widzi.",
            L"LMU Overlay: Claude z abonamentu", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND) == IDYES);
        bool ran = false;
        if (go) {
            std::wstring cmd = L"\"" + exe + L"\" auth login --claudeai";
            if (!_wcsicmp(exe.c_str() + exe.size() - 4, L".cmd")) cmd = L"cmd.exe /d /s /c \"" + cmd + L"\"";
            wchar_t home[MAX_PATH]; const DWORD n = GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH);
            STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
            ran = CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr, n && n < MAX_PATH ? home : nullptr, &si, &pi);
            if (ran) { CloseHandle(pi.hThread); WaitForSingleObject(pi.hProcess, 15 * 60 * 1000); CloseHandle(pi.hProcess); }
        }
        InterlockedExchange(&busy, 0);
        if (ran) PostMessageW(g_main, WM_COMMAND, ID_LOGIN + 9, 0);
        else if (exe.empty()) PostMessageW(g_main, WM_COMMAND, ID_KEY, 0);  // brak programu: pokaz, jak go zainstalowac
        return 0;
    }, (LPVOID)(INT_PTR)ask, 0, nullptr);
    if (t) CloseHandle(t); else busy = 0;
}
// Pelny obraz: co dziala, a czego brakuje. Pokazywany po kliknieciu "Sprawdz Claude Code".
void showCheck(WPARAM r) {
    if (r == LiveAi::BAD_KEY && !g_loginDone) { loginPlan(true); return; }
    g_loginDone = false;
    const bool found = r != LiveAi::NO_PLAN, voice = g_ai.voiceInstalled(), ears = g_ai.earsInstalled();
    std::wstring t = !found ? L"[BRAK] Claude Code: nie znaleziono.\nZainstaluj go, potem kliknij: Żywe AI > Zaloguj do Claude."
                   : r == LiveAi::BAD_KEY ? L"[UWAGA] Claude Code: jest, ale logowanie się nie udało.\nSpróbuj jeszcze raz: Żywe AI > Zaloguj do Claude."
                   : r == LiveAi::OK ? L"[OK] Claude Code: zainstalowany i zalogowany." : L"[UWAGA] Claude Code: jest, ale nie odpowiada.\nUruchom w terminalu polecenie: claude i zobacz, co pokazuje. Może wymagać aktualizacji.";
    t += voice ? L"\n\n[OK] Głos AI (folder ai): jest." : L"\n\n[BRAK] Głos AI: niepobrany.\nGłos i dźwięk > Żywe AI > Pobierz głos AI.";
    t += ears ? L"\n\n[OK] Rozumienie mowy: jest." : L"\n\n[BRAK] Rozumienie mowy: niepobrane (potrzebne tylko do rozmowy).\nGłos i dźwięk > Rozmowa z inżynierem > Pobierz rozumienie mowy.";
    if (r == LiveAi::OK && voice) t += L"\n\nWszystko gotowe. Kliknij teraz: Żywe AI > Test: powiedz coś.";
    popup(L"Sprawdzenie AI", t.c_str());
}
void onAi(WPARAM result, Speech* s) {
    if (s && s->part) { g_aiParts.push_back(s); if (s->serial != g_serial) dropParts(); return; }
    if (s && s->check) {
        delete s;
        planState(result == LiveAi::OK ? 1 : result == LiveAi::BAD_KEY ? 0 : -1);
        if (quietCheck()) return;
        if (result == LiveAi::OK) { g_aiPause = 0; if (g_aiMode == AI_OFF) { g_aiMode = AI_KEY; g_aiOffByUser = false; } saveSettings(); } showCheck(result); return; }
    if (talkResult(result, s)) return;
    dropAi();
    if (!g_keepError) g_aiError = result == LiveAi::OK || result == LiveAi::SILENT ? "" : g_ai.lastError;
    const bool asked = g_aiAsked; g_aiAsked = false;
    if (result == LiveAi::OK) { g_aiReady = s; g_aiReadyAt = GetTickCount64(); return; }
    delete s;
    switch (result) {
        case LiveAi::NO_KEY: balloon(L"Żywe AI: brak klucza", L"Prawy przycisk na ikonie > Głos i dźwięk > Żywe AI > Klucz API."); g_aiMode = AI_OFF; break;
        case LiveAi::BAD_KEY: balloon(L"Żywe AI: klucz odrzucony", L"Sprawdź klucz API i wpisz go jeszcze raz w menu Żywe AI."); g_aiMode = AI_OFF; break;
        case LiveAi::NO_CREDIT: balloon(L"Żywe AI: brak środków", L"Doładuj konto na platform.claude.com. Na razie zostają nagrane żarty."); g_aiMode = AI_OFF; break;
        case LiveAi::NO_VOICE: balloon(L"Żywe AI: brak głosu", L"Prawy przycisk na ikonie > Głos i dźwięk > Żywe AI > Pobierz głos AI."); g_aiMode = AI_OFF; break;
        case LiveAi::LIMIT:
            g_aiPause = GetTickCount64() + 1800000;  // limit wyczerpany: przez pol godziny nie pytamy sami z siebie
            if (g_aiTest || !g_aiLimitShown) balloon(L"Żywe AI: limit wyczerpany", L"Do odnowienia limitu zostają nagrane żarty. Overlay sam spróbuje później.");
            g_aiLimitShown = true;
            break;
        case LiveAi::NO_PLAN:
            balloon(L"Żywe AI: Claude Code nie odpowiada", aiErrorText(L"Kliknij Żywe AI > Sprawdź, czy wszystko działa. Mógł się też skończyć limit abonamentu, wtedy trzeba poczekać.").c_str());
            g_aiPause = GetTickCount64() + 1800000;
            break;
        case LiveAi::GONE: balloon(L"Żywe AI: model niedostępny", L"Wybierz inny model w menu Głos i dźwięk > Żywe AI."); g_aiMode = AI_OFF; break;
        case LiveAi::OFFLINE: g_aiPause = GetTickCount64() + 120000; if (g_aiTest) balloon(L"Żywe AI: brak odpowiedzi", L"Nie udało się połączyć. Sprawdź internet i spróbuj za chwilę."); break;
    }
    if (asked) spareJoke();
    g_aiTest = false;
}
// Komentarz czeka, az nikogo nie bedzie przy boku i nie trzeba liftowac; po 15 s jest juz nieaktualny.
void playAi(bool calm) {
    wchar_t w[1000] = {};
    if (!g_aiReady) {
        if (g_aiParts.empty() || !calm) return;
        for (Speech* p : g_aiParts) {
            const int n = MultiByteToWideChar(CP_UTF8, 0, p->text.c_str(), -1, w, 999); w[n] = 0;
            g_voice.sayPcm(p->pcm, p->samples, w, g_main, WM_VOICE); p->pcm = nullptr;
        }
        dropParts();
        return;
    }
    if (GetTickCount64() - g_aiReadyAt > 15000) { hushAi(); return; }
    if (!calm) return;
    MultiByteToWideChar(CP_UTF8, 0, g_aiReady->text.c_str(), -1, w, 999);
    for (int i = 5; i > 0; i--) g_aiRecent[i] = g_aiRecent[i - 1];
    g_aiRecent[0] = g_aiReady->text; g_aiSaid++;
    g_voice.sayPcm(g_aiReady->pcm, g_aiReady->samples, w, g_main, WM_VOICE);
    g_aiReady->pcm = nullptr;
    dropAi();
    g_aiTest = false;
}
void aiEvents(const View& v) {  // kiedy AI odzywa sie samo
    static int lap = -1, session = -1; static bool finished = false;
    const int now = v.histN ? v.hist[0].lap : 0;
    if (session != g_snap.info.mSession) { session = g_snap.info.mSession; lap = now; finished = v.finished; return; }
    const bool newLap = now != lap && v.histN, end = v.finished && !finished;
    lap = now; finished = v.finished;
    if (g_aiMode < AI_3LAPS || GetTickCount64() < g_aiPause || g_talk != TALK_IDLE) return;
    if (end) askAi("kierowca właśnie skończył wyścig; podsumuj z humorem", g_data);
    else if (newLap && !v.finished && (g_aiMode == AI_LAP || now % 3 == 0)) askAi("kierowca właśnie skończył okrążenie", g_data);
}
void talkKey() {  // Ctrl+Shift+F10: "co slychac?"
    if (g_aiMode == AI_OFF) { spareJoke(); return; }
    if (!g_demo.count) makeDemo(g_demo);
    g_aiAsked = true;
    askAi("kierowca pyta przez radio, co słychać", g_live ? g_data : g_demo);
}

// Okienko na klucz; teksty zaleza od uslugi (przekazanej w lParam).
INT_PTR CALLBACK keyProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static Provider who = GROQ;
    if (m == WM_INITDIALOG) {
        who = (Provider)l;
        const bool groq = who == GROQ;
        SetWindowTextW(h, groq ? L"Żywe AI: darmowy klucz Groq" : L"Żywe AI: klucz Claude");
        SetDlgItemTextW(h, 110, groq ? L"Komentarze wymyśla darmowe AI z Groq. Załóż konto na console.groq.com (bez karty płatniczej) i utwórz klucz API. Jest limit dzienny."
                                     : L"Komentarze wymyśla Claude (Anthropic). Potrzebny jest własny klucz API z platform.claude.com; użycie jest płatne z twojego konta.");
        SetDlgItemTextW(h, 111, groq ? L"Klucz zostaje na tym komputerze, zaszyfrowany przez Windows w pliku groq.key." : L"Klucz zostaje na tym komputerze, zaszyfrowany przez Windows w pliku ai.key.");
        SetDlgItemTextW(h, 112, groq ? L"Wklej klucz (zaczyna się od gsk_):" : L"Wklej klucz (zaczyna się od sk-ant-):");
        SetDlgItemTextW(h, 113, groq ? L"Rada: utwórz osobny klucz tylko dla overlaya. Limit zobaczysz na swoim koncie Groq." : L"Rada: utwórz osobny klucz tylko dla overlaya i ustaw na koncie limit wydatków.");
        SetForegroundWindow(h);
        return TRUE;
    }
    if (m != WM_COMMAND) return FALSE;
    if (LOWORD(w) == IDCANCEL) { EndDialog(h, 0); return TRUE; }
    if (LOWORD(w) == 103) { ShellExecuteW(h, L"open", who == GROQ ? L"https://console.groq.com/keys" : L"https://platform.claude.com/settings/keys", nullptr, nullptr, SW_SHOWNORMAL); return TRUE; }
    if (LOWORD(w) == 102) { g_ai.forgetKey(who); g_aiMode = AI_OFF; EndDialog(h, 0); return TRUE; }
    if (LOWORD(w) == IDOK) {
        wchar_t k[256] = {};
        GetDlgItemTextW(h, 101, k, 256);
        const wchar_t* s = k;
        while (*s && *s <= L' ') s++;
        const wchar_t* start = who == GROQ ? L"gsk_" : L"sk-ant-";
        const bool right = !wcsncmp(s, start, wcslen(start)), ok = right && g_ai.saveKey(who, s);
        SecureZeroMemory(k, sizeof k);
        if (ok) EndDialog(h, 1);
        else MessageBoxW(h, right ? L"Nie da się zapisać klucza w folderze overlaya." : L"To nie jest klucz do tej usługi. Sprawdź, czy wybrany jest właściwy model.", L"LMU Overlay", MB_ICONWARNING);
        return TRUE;
    }
    return FALSE;
}
// Po zapisaniu klucza AI wlacza sie od razu; darmowe rzadziej, zeby limit starczyl na dluzej.
bool keyDialog() {
    const Provider who = MODELS[g_aiModel].who;
    if (who == CLAUDE_PLAN) {
        if (!g_ai.hasKey(who)) {
            if (MessageBoxW(g_main, L"Ta opcja używa programu Claude Code i limitów twojego abonamentu Claude (Pro, Max lub wyższy), bez klucza API.\n\n"
                            L"1. Zainstaluj Claude Code.\n2. Kliknij w overlayu: Żywe AI > Zaloguj do Claude.\n\nOtworzyć stronę z instrukcją?",
                            L"Claude z abonamentu", MB_YESNO | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND) == IDYES)
                ShellExecuteW(nullptr, L"open", L"https://code.claude.com/docs/en/setup", nullptr, nullptr, SW_SHOWNORMAL);
            return false;
        }
        if (g_aiMode == AI_OFF) g_aiMode = AI_3LAPS;
        g_aiPause = 0;
        return true;
    }
    if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(30), g_main, keyProc, who) != 1) return false;
    if (g_aiMode == AI_OFF) g_aiMode = who == GROQ ? AI_3LAPS : AI_KEY;
    g_aiPause = 0; g_aiLimitShown = false;
    return true;
}

void setPeriod(UINT ms);

// ---------- rozmowa z inzynierem ----------
// Trzymasz przycisk i mowisz -> rozpoznanie mowy na tym komputerze -> odpowiedz AI (albo z danych) -> glos.
void sayClip(const wchar_t* t) { g_voice.say(t, false, g_main, WM_VOICE); }
const Data& talkData() { if (!g_demo.count) makeDemo(g_demo); return g_live ? g_data : g_demo; }
chat::Extra talkExtra(const Data& d) {
    chat::Extra x{d.rest.pitTime, d.rest.aero, d.rest.susp, {}, d.rest.fc[0].sky >= 0};
    for (int i = 0; i < 5; i++) x.rain[i] = d.rest.fc[i].rain;
    return x;
}
void talkStart(bool hands, bool hotkey) {
    if (g_talk != TALK_IDLE) return;
    if (!g_ai.voiceInstalled() || !g_ai.earsInstalled()) {
        if (!hotkey) balloon(L"Rozmowa: czegoś brakuje", g_ai.voiceInstalled() ? L"Głos i dźwięk > Rozmowa z inżynierem > Pobierz rozumienie mowy." : L"Głos i dźwięk > Żywe AI > Pobierz głos AI.");
        return;
    }
    if (!g_mic.start()) { balloon(L"Rozmowa: brak mikrofonu", L"Podłącz mikrofon i sprawdź Ustawienia Windows > Prywatność > Mikrofon > Aplikacje klasyczne."); return; }
    g_talk = TALK_RECORD; g_talkHands = hands; g_talkHotkey = hotkey; g_talkAt = GetTickCount64(); g_talkWaitSaid = false;
    hushAi();
    g_voice.hold = true;
    if (!hotkey) g_voice.blip(true);
    g_ai.warmUp();
    setPeriod(33);
}
void talkAnswerLocally() {  // bez AI: odpowiedz prosto z danych
    const Data& d = talkData();
    AiJob job; job.serial = g_serial;
    if (g_live || g_edit) job.say = chat::local(g_talkAsk, d.v, d.t, d.info, talkExtra(d));
    if (job.say.empty()) { sayClip(L"Tego nie wiem."); g_talk = TALK_IDLE; return; }
    g_talkWaitSaid = true;  // to trwa chwile, bez zapowiedzi
    if (g_ai.ask(job)) g_talk = TALK_THINK; else g_talk = TALK_IDLE;
}
bool talkUsesAi() { return g_ai.hasKey(MODELS[g_aiModel].who) && !(g_aiMode == AI_OFF && g_aiOffByUser); }
void talkThink() {
    const Data& d = talkData();
    const auto& m = MODELS[g_aiModel];
    const ULONGLONG now = GetTickCount64();
    if (now - g_turnAt > 600000) g_turnN = 0;  // stara rozmowa
    // Rozmowa dziala, gdy tylko jest z kim rozmawiac; przerwa po bledzie dotyczy jedynie komentarzy "sam z siebie".
    const bool ready = g_ai.hasKey(m.who);
    if (ready && g_aiMode == AI_OFF && !g_aiOffByUser) { g_aiMode = AI_KEY; saveSettings(); }
    if (g_aiMode == AI_OFF || !ready) { talkAnswerLocally(); return; }
    char cls[33] = {};
    for (int i = 0; i < d.count; i++) if (d.veh[i].mIsPlayer) memcpy(cls, d.veh[i].mVehicleClass, 32);
    static const char* const DAY[] = {"niedziela", "poniedziałek", "wtorek", "środa", "czwartek", "piątek", "sobota"};
    SYSTEMTIME t; GetLocalTime(&t);
    std::string f; banter::add(f, "Teraz jest %s, %d.%02d.%d, godzina %d:%02d.\n", DAY[t.wDayOfWeek % 7], t.wDay, t.wMonth, t.wYear, t.wHour, t.wMinute);
    if (g_live || g_edit) {
        if (!g_live) f += "Uwaga: to dane przykładowe. Kierowca ustawia panele i nie jest na torze.\n";
        f += chat::facts(d.v, d.t, d.info, cls, talkExtra(d));
    } else f += "Kierowca nie jest teraz na torze, więc nie ma danych z auta ani z wyścigu.\n";
    g_keepError = false;
    AiJob job; job.wholeSystem = true; job.serial = ++g_serial;
    job.provider = m.who;
    if (m.who == CLAUDE_PLAN) { job.body = chat::plan(g_turns, g_turnN, f, g_talkAsk); job.model = m.id; job.model2 = m.alt; }
    else if (m.who == GROQ) { job.body = chat::groq(m.id, g_turns, g_turnN, f, g_talkAsk); job.alt = chat::groq(m.alt, g_turns, g_turnN, f, g_talkAsk); }
    else { job.body = chat::claude(m.id, g_turns, g_turnN, f, g_talkAsk); job.fallbackHeader = banter::hasFallback(m.id); }
    g_talkAt = now;
    if (g_ai.ask(job)) g_talk = TALK_THINK; else talkAnswerLocally();
}
// Pytanie napisane w launcherze.
void talkAsk(const std::string& text) {
    if (text.size() < 2 || g_talk != TALK_IDLE) return;
    hushAi();
    g_aiError.clear(); g_talkAsk = text; g_talkWaitSaid = true; g_talkAt = GetTickCount64();
    g_talk = TALK_WAIT;  // ruszy, gdy tylko AI skonczy to, co robi
    setPeriod(33);
}
// true = wynik nalezal do rozmowy
bool talkResult(WPARAM result, Speech* s) {
    if (s && s->heard) {
        if (g_ai.wasWarmUp()) { delete s; return true; }
        const std::string text = result == LiveAi::HEARD ? s->text : "";
        delete s;
        if (g_talk != TALK_HEAR) return true;
        if (result == LiveAi::NO_EARS) { balloon(L"Rozmowa: nie działa rozumienie mowy", L"Pobierz je jeszcze raz: Głos i dźwięk > Rozmowa > Pobierz rozumienie mowy."); g_talk = TALK_IDLE; return true; }
        wchar_t w[340] = L"[kierowca] ";
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, w + 11, 320); w[339] = 0;
        g_voice.note(w);
        if (text.size() < 3) { sayClip(L"Nie słyszę cię, powtórz."); g_talk = TALK_IDLE; return true; }
        g_talkAsk = text;
        talkThink();
        return true;
    }
    if (g_talk != TALK_THINK) return false;
    if (result == LiveAi::OK) {
        if (g_turnN == 4) { for (int i = 0; i < 3; i++) g_turns[i] = g_turns[i + 1]; g_turnN = 3; }
        g_turns[g_turnN++] = {g_talkAsk, s->text}; g_turnAt = GetTickCount64();
        g_talk = TALK_IDLE;
        return false;  // dalej jak zwykly komentarz: czeka na spokojna chwile i gra
    }
    g_talk = TALK_IDLE;
    if (result == LiveAi::NO_VOICE && !s->text.empty()) {  // nie ma czym przeczytac, ale odpowiedz widac w launcherze
        if (g_turnN == 4) { for (int i = 0; i < 3; i++) g_turns[i] = g_turns[i + 1]; g_turnN = 3; }
        g_turns[g_turnN++] = {g_talkAsk, s->text}; g_turnAt = GetTickCount64();
        delete s;
        return true;
    }
    if (result != LiveAi::NO_VOICE) {
        g_aiError = g_ai.lastError; g_keepError = true;  // odpowiedz z danych go nie kasuje
        sayClip(L"Sztuczna inteligencja nie odpowiada. Mówię prosto z danych.");
        talkAnswerLocally();
    }
    return false;      // komunikat o bledzie (klucz, limit) pokaze onAi
}
void talkTick() {
    const ULONGLONG now = GetTickCount64();
    if (g_btn.learning && now > g_learnUntil) { g_btn.learning = false; g_btn.listen(g_main); balloon(L"Przycisk rozmowy", L"Nic nie wciśnięto, zostaje poprzednie ustawienie."); }
    if (g_talk == TALK_RECORD) {
        const bool silence = g_mic.poll();
        const bool held = g_talkHotkey ? (GetAsyncKeyState(VK_F10) & 0x8000) != 0 : g_btn.down();
        const double sec = (now - g_talkAt) / 1000.0;
        if (sec < 15 && (g_talkHands ? !silence && sec < 9 : held)) return;
        g_mic.stop();
        g_voice.hold = false;
        if (!g_talkHands && sec < 0.35) { g_talk = TALK_IDLE; if (g_talkHotkey) talkKey(); return; }  // samo klikniecie
        g_voice.blip(false);
        g_talkPcm.swap(g_mic.pcm);
        g_talk = g_talkPcm.size() > Mic::RATE / 4 ? TALK_HEAR : TALK_IDLE;
        g_talkAt = now;
        if (g_talk == TALK_IDLE) sayClip(L"Nie słyszę cię, powtórz.");
    }
    if (g_talk == TALK_WAIT && !g_ai.busy()) talkThink();
    if (g_talk == TALK_HEAR && !g_talkPcm.empty()) { AiJob j; j.mic = g_talkPcm; if (g_ai.ask(j)) g_talkPcm.clear(); }
    if ((g_talk == TALK_THINK || g_talk == TALK_HEAR) && !g_talkWaitSaid && now - g_talkAt > 2500) { g_talkWaitSaid = true; if (!talkUsesAi()) sayClip(L"Chwila, sprawdzam."); }  // AI odpowiada bez zapowiedzi
}

// ---------- aktualizacje ----------
// Sami pytamy tylko, gdy nikt nie jedzie; po recznym kliknieciu odpowiadamy zawsze. Bez zgody nic sie nie instaluje.
bool launcherAsk(int what, bool open);                         // pytanie w launcherze; false = jest zamkniety
bool launcherNote(const wchar_t* text, COLORREF c);            // krotki komunikat w launcherze; false = jest zamkniety
void updateTick() {
    const ULONGLONG now = GetTickCount64();
    if (g_autoUpdate && !g_live && now >= g_updateAt) { g_updateAt = now + 12ULL * 3600 * 1000; g_update.check(false); }
    if (!g_updateReady || g_live || g_talk != TALK_IDLE) return;
    g_updateReady = false;
    if (launcherAsk(ID_UPDATE + 10, false)) return;
    CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
        const std::wstring v(g_update.found.version.begin(), g_update.found.version.end());
        const std::wstring t = L"Jest nowa wersja " + v + L" (masz " + std::wstring(LMU_VERSION, LMU_VERSION + strlen(LMU_VERSION)) + L").\n\nPobrać i zainstalować teraz? Overlay sam się zamknie i uruchomi ponownie, ustawienia zostaną.";
        if (MessageBoxW(nullptr, t.c_str(), L"LMU Overlay: aktualizacja", MB_YESNO | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND) == IDYES) PostMessageW(g_main, WM_COMMAND, ID_UPDATE + 10, 0);
        return 0;
    }, nullptr, 0, nullptr);
}
void onUpdate(WPARAM e) {
    if (e == Updater::NEWER) { g_updateFound = true; if (g_update.asked) launcherAsk(ID_UPDATE + 10, true); else g_updateReady = true; return; }
    if (e == Updater::READY) {
        std::wstring dir = g_dir; if (dir.size() > 3) dir.pop_back();     // bez koncowego ukosnika
        const std::wstring args = L"/S /UPDATE /D=" + dir;                // /D musi byc ostatnie i bez cudzyslowow
        if ((INT_PTR)ShellExecuteW(nullptr, L"open", g_update.file.c_str(), args.c_str(), nullptr, SW_SHOWNORMAL) > 32) DestroyWindow(g_main);
        else if (!launcherNote(L"Nie udało się uruchomić instalatora.", RED)) popup(L"aktualizacja", L"Nie udało się uruchomić instalatora.");
        return;
    }
    if (!g_update.asked) return;  // automatyczne sprawdzenie milczy, gdy nie ma nowosci albo internetu
    if (e == Updater::CURRENT) g_updateFound = false;
    const wchar_t* t = e == Updater::CURRENT ? L"Masz najnowszą wersję " LMU_WVERSION L"."
                     : e == Updater::BAD_FILE ? L"Pobrany plik nie zgadza się z sumą kontrolną, więc go usunąłem. Spróbuj jeszcze raz."
                                              : L"Nie udało się połączyć z GitHubem. Sprawdź internet i spróbuj za chwilę.";
    if (!launcherNote(t, e == Updater::CURRENT ? GREEN : RED)) popup(L"aktualizacja", t);
}

// ---------- petla ----------
bool wanted(int i, const Data& d) {  // czy panel ma teraz cos do powiedzenia
    if (!place(i).enabled || !exists(i)) return false;
    if (g_edit) return true;
    if (i == P_HINT) return false;
    if (i == P_PITOUT) return d.v.out.ok && d.v.st.ok && d.v.st.stops > 0;
    if (i == P_LIFT) return d.v.st.lift;
    if (i == P_RADAR) return d.radar.n > 0;
    if (i == P_DAMAGE) return anyDamage(d);
    return true;
}

void renderAll(const Data& d, ULONGLONG now) {
    for (int i = 0; i < P_COUNT; i++) {
        Panel& p = g_panel[i];
        if ((!p.stale && p.visible && now - p.drawn < (ULONGLONG)DEFS[i].every) || !wanted(i, d)) continue;
        p.drawn = now;
        buildPanel(i, g_scene, d);
        if (!p.stale && g_scene.same(g_last[i])) continue;
        p.canvas.present(p.hwnd, g_scene, (BYTE)(g_opacity * 255 / 100), g_edit);
        Scene& l = g_last[i];
        l.w = g_scene.w; l.h = g_scene.h; l.n = g_scene.n; l.bare = g_scene.bare;
        memcpy(l.op, g_scene.op, sizeof(Op) * g_scene.n);
        p.stale = false;
    }
}

bool gameFocused() {
    static HWND lastWnd = nullptr;
    static bool lastResult = true;
    const HWND fg = GetForegroundWindow();
    if (!fg || fg == lastWnd) return lastResult;
    lastWnd = fg;
    lastResult = true;  // gdy nie da sie sprawdzic procesu, lepiej pokazac niz schowac
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t path[MAX_PATH]; DWORD n = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, path, &n)) {
            const wchar_t* base = wcsrchr(path, L'\\');
            lastResult = !_wcsnicmp(base ? base + 1 : path, L"Le Mans Ultimate", 16);
        }
        CloseHandle(h);
    }
    return lastResult;
}

void setPeriod(UINT ms) {
    if (ms != g_period) { g_period = ms; SetTimer(g_main, 1, ms, nullptr); }
}

// Szybka czesc: telemetria miedzy pelnymi odczytami.
void sampleLive(ULONGLONG now) {
    Data& d = g_data;
    d.t = g_reader.live();
    d.blink = now / 120 & 1;
    const auto& t = d.t;
    const auto& in = g_snap.info;
    const LMUVehicleScoring* me = d.v.rel[REL_SIDE].car;
    const double tet = t.mElapsedTime, age = tet - in.mCurrentET;  // wyniki sa co 0.2 s, telemetria czesciej
    const double sp = std::sqrt(t.mLocalVel.x * t.mLocalVel.x + t.mLocalVel.y * t.mLocalVel.y + t.mLocalVel.z * t.mLocalVel.z);
    double dist = me->mLapDist + (age > 0 && age < 1 ? sp * age : 0);
    if (dist >= in.mLapDist) dist -= in.mLapDist;
    const bool inPit = me->mInPits || me->mInGarageStall, mine = t.mID == me->mID;
    d.cue = g_logic.sample(tet, dist, in.mLapDist, sp, t.mUnfilteredThrottle, t.mUnfilteredBrake, t.mFuel, t.mVirtualEnergy * 100, inPit || d.v.fcy || !mine);
    static EngineWatch engine; d.engine = engine.update(t); d.pits = inPit;
    static double traceEt = 0;
    if (tet != traceEt) { traceEt = tet; d.trace.add(clampd(t.mUnfilteredThrottle, 0, 1), clampd(t.mUnfilteredBrake, 0, 1), clampd(t.mUnfilteredSteering, -1, 1)); }

    // Mapa uczy sie z jazdy; gotowa zapisujemy, wiec nastepnym razem jest od razu.
    if (mine && !inPit && sp > 5 && !d.map.ready() && in.mLapDist > 0) {
        d.map.add(dist / in.mLapDist, t.mPos.x, t.mPos.z);
        if (d.map.ready()) saveMap(d.map);
    }

    d.radar.n = 0;
    int beside = 0;
    if (mine && !inPit && (place(P_RADAR).enabled || (g_voiceOn && g_spotterOn))) {
        for (int i = 0; i < g_snap.count && d.radar.n < 8; i++) {
            const auto& o = g_reader.live(i);
            if (o.mID == t.mID) continue;
            const RadarCar c = toLocal(t.mPos, t.mOri, o.mPos);
            if (std::fabs(c.right) < 9 && std::fabs(c.ahead) < 13 && std::fabs(o.mPos.y - t.mPos.y) < 4) {
                d.radar.car[d.radar.n++] = c;
                beside |= besideOf(c);
            }
        }
    }

    static CueState before = CUE_NONE;
    if (g_beepOn && d.cue.state == CUE_LIFT && before != CUE_LIFT && before != CUE_COAST) g_voice.beep();
    before = d.cue.state;
    if (g_voiceOn) {
        const EngineerIn e{d.v, t, clampd(in.mRaining, 0, 1), d.rest.aero, in.mSession, beside, g_spotterOn, inPit, sp > 15, in.mGamePhase == 5 || in.mGamePhase == 6, &g_joker, d.cue.state != CUE_NONE};
        g_engineer.update(now / 1000.0, e, [](const wchar_t* text, bool urgent) { g_voice.say(text, urgent, g_main, WM_VOICE); });
        aiEvents(d.v);
    }
    playAi(!beside && d.cue.state == CUE_NONE && g_talk == TALK_IDLE);
}

// Tempo tej sesji do wykresu w launcherze. Tylko w pamieci: niczego nie zapisujemy na dysku.
struct LapDot { int lap; double time; bool ok; };
static std::vector<LapDot> g_laps;
void noteLaps(const View& v, int session) {
    static int was = -1;
    if (session != was) { was = session; g_laps.clear(); }
    if (!v.histN || (!g_laps.empty() && g_laps.back().lap == v.hist[0].lap)) return;
    if (!g_laps.empty() && g_laps.back().lap > v.hist[0].lap) g_laps.clear();
    if (g_laps.size() >= 60) g_laps.erase(g_laps.begin());
    g_laps.push_back({v.hist[0].lap, v.hist[0].time, v.hist[0].ok});
}

// ---------- wyrownanie wzgledem ekranu ----------
void tick();
enum Align { AL_LEFT, AL_CENTER, AL_RIGHT, AL_TOP, AL_MIDDLE, AL_BOTTOM, ALIGNS };
constexpr const wchar_t* ALIGN[ALIGNS] = {L"Do lewej", L"Środek w poziomie", L"Do prawej", L"Do góry", L"Środek w pionie", L"Do dołu"};
static int g_target = -1;  // panel, na ktorym otwarto menu
SIZE panelSize(int i) {    // to, co naprawde widac; niektore panele sa nizsze niz ich okno
    static Scene s;
    if (!g_demo.count) makeDemo(g_demo);
    buildPanel(i, s, g_live && !g_edit ? g_data : g_demo);
    const double k = panelScale(i);
    return {px(panelW(i), k), px(s.h < DEFS[i].h ? s.h : DEFS[i].h, k)};
}
RECT screenOf(int x, int y, SIZE s) {  // monitor, na ktorym lezy srodek panelu
    MONITORINFO mi{}; mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromPoint({x + s.cx / 2, y + s.cy / 2}, MONITOR_DEFAULTTONEAREST), &mi);
    return mi.rcMonitor;
}
int alignedPos(Align a, const RECT& r, SIZE s) {
    const int m = px(16, g_scale / 100.0);  // taki sam margines jak w domyslnym ukladzie
    switch (a) {
        case AL_LEFT: return r.left + m;
        case AL_CENTER: return r.left + (r.right - r.left - s.cx) / 2;
        case AL_RIGHT: return r.right - m - s.cx;
        case AL_TOP: return r.top + m;
        case AL_MIDDLE: return r.top + (r.bottom - r.top - s.cy) / 2;
        default: return r.bottom - m - s.cy;
    }
}
void alignPanel(int i, Align a) {
    Place& p = place(i); const SIZE s = panelSize(i); const int v = alignedPos(a, screenOf(p.x, p.y, s), s);
    (a < AL_TOP ? p.x : p.y) = v;
    applySize(i); saveSettings(); tick();
}
// Rozciaganie za lewa albo prawa krawedz: przeciwna zostaje na miejscu. w0, x0 = szerokosc i polozenie przy zlapaniu.
void stretchPanel(int i, bool left, int w0, int x0, int dx) {
    Place& p = place(i); const double full = DEFS[i].w * panelScale(i);
    p.wide = (int)(clampd((w0 + (left ? -dx : dx)) / full * 100, 100, WIDE_MAX) + .5);
    p.x = left ? x0 + w0 - px(panelW(i), panelScale(i)) : x0;
}
// Rozdziela telemetrie na dwa panele tam, gdzie teraz stoi, albo laczy je z powrotem.
void splitInputs() {
    Place &a = place(P_INPUT), &t = place(P_TRACE), &b = place(P_BARS);
    a.split = !a.split;
    if (a.split) {
        t.enabled = b.enabled = a.enabled; t.size = b.size = a.size; t.wide = a.wide; b.wide = 100;
        const double k = panelScale(P_TRACE);
        t.x = a.x; t.y = b.y = a.y; b.x = a.x + px(panelW(P_TRACE), k) + px(6, k);
    } else a.enabled = t.enabled || b.enabled;
    for (int i : {P_INPUT, P_TRACE, P_BARS}) applySize(i);
}
// Przyciaganie przy przesuwaniu; zwraca, do czego sie przykleil (-1 = do niczego).
int snap(int& v, bool vertical, const RECT& r, SIZE s, int reach) {
    for (int a : {1, 0, 2}) { const int t = alignedPos((Align)(a + (vertical ? 3 : 0)), r, s); if (std::abs(v - t) <= reach) { v = t; return a; } }
    return -1;
}

void setLayout(int k) {
    if (k == g_layout) return;
    g_layout = k;
    for (int i = 0; i < P_COUNT; i++) applySize(i);
}

void tick() {
    const ULONGLONG now = GetTickCount64();
    if (g_reader.open()) {
        const double et = g_reader.et();
        // Pierwszy odczyt moze byc pozostaloscia po zamknietej grze: czekamy, az czas ruszy.
        if (g_lastEt < 0) { g_lastEt = et; g_lastChange = 0; }
        if (et != g_lastEt && g_reader.read(g_snap)) {
            g_lastEt = et; g_lastChange = now;
            g_data.rest = g_rest.get(g_snap.info.mSession);
            g_logic.setRatio(g_ratioIni > 0 ? g_ratioIni : g_snap.tele.mVirtualEnergy > 0 ? g_data.rest.ratio : 0);
            g_logic.setPitTime(g_data.rest.pitTime);
            g_haveView = g_logic.update(g_snap, g_data.v);
            // Uklad zmieniamy raz, przy zmianie rodzaju sesji - reczny wybor z menu zostaje do nastepnej sesji.
            static int kindBefore = -1;
            const int ses = g_snap.info.mSession, kind = ses >= 10 ? 2 : ses >= 5 && ses <= 8 ? 1 : 0;
            if (kind != kindBefore) { kindBefore = kind; if (g_autoLayout) setLayout(kind); }
            noteLaps(g_data.v, g_snap.info.mSession);
            g_data.info = g_snap.info; g_data.veh = g_snap.veh; g_data.x = g_snap.x; g_data.count = g_snap.count;
            char track[64]; memcpy(track, g_snap.info.mTrackName, 64); track[63] = 0;
            if (strcmp(track, g_data.map.name)) loadMap(g_data.map, track);
        }
        // Pauza albo gra zamknieta: puszczamy pamiec, zeby nie trzymac jej po grze.
        if (g_lastChange && now - g_lastChange > 3000) g_lastChange = 0;
        g_live = g_lastChange && g_haveView && g_reader.onTrack();
        if (g_live) sampleLive(now);
        if (!g_lastChange) g_reader.close();
    } else {
        g_live = false; g_lastChange = 0;
    }

    if (!g_live) playAi(true);
    talkTick();
    updateTick();

    const bool show = g_edit || (g_live && (!g_hideUnfocused || gameFocused()));
    g_data.layoutName = g_demo.layoutName = LAYOUT_DEF[g_layout].title;
    const Data& d = g_live ? g_data : g_demo;
    static bool wasLive = false;
    if (wasLive != g_live) { wasLive = g_live; for (auto& p : g_panel) p.stale = true; }
    if (show) {
        if (!g_live && !g_demo.count) makeDemo(g_demo);
        renderAll(d, now);
    }
    for (int i = 0; i < P_COUNT; i++) g_panel[i].show(show && wanted(i, d));
    setPeriod(g_live || g_talk != TALK_IDLE || g_btn.learning ? 33 : g_edit ? 250 : 1000);
}

void stepAside(bool on);
void shield(bool on);  // blokada wszystkiego pod overlayami
void setEdit(bool on) {
    const bool change = on != g_edit;
    if (change && on) { stepAside(true); shield(true); }
    g_edit = on;
    for (auto& p : g_panel) {
        const LONG_PTR ex = GetWindowLongPtrW(p.hwnd, GWL_EXSTYLE);
        SetWindowLongPtrW(p.hwnd, GWL_EXSTYLE, on ? ex & ~WS_EX_TRANSPARENT : ex | WS_EX_TRANSPARENT);
        if (on) SetWindowPos(p.hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);  // nad blokade tla
        p.stale = true;
    }
    if (!on) saveSettings();
    tick();
    if (change && !on) { shield(false); stepAside(false); }  // ramki znikaja od razu, dopiero potem oddajemy sterowanie grze
}

void trayIcon(bool add) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n; n.hWnd = g_main; n.uID = 1;
    if (add) {
        n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        n.uCallbackMessage = WM_TRAY;
        n.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
        wcscpy(n.szTip, L"LMU Overlay");
    }
    Shell_NotifyIconW(add ? NIM_ADD : NIM_DELETE, &n);
}

// Zwykle okienko na wierzchu, w osobnym watku, zeby nie zatrzymac overlaya.
void popup(const wchar_t* title, const wchar_t* text) {
    auto* p = new std::wstring[2]{title, text};
    const HANDLE t = CreateThread(nullptr, 0, [](LPVOID a) -> DWORD {
        auto* p = (std::wstring*)a;
        MessageBoxW(nullptr, p[1].c_str(), (L"LMU Overlay: " + p[0]).c_str(), MB_OK | MB_TOPMOST | MB_SETFOREGROUND);
        delete[] p;
        return 0;
    }, p, 0, nullptr);
    if (t) CloseHandle(t); else delete[] p;
}
// Windows w trakcie gry wycisza dymki, wiec na to, co ktos wlasnie kliknal, odpowiadamy okienkiem.
void balloon(const wchar_t* title, const wchar_t* text) {
    if (GetTickCount64() < g_userUntil) { popup(title, text); return; }
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n; n.hWnd = g_main; n.uID = 1; n.uFlags = NIF_INFO; n.dwInfoFlags = NIIF_INFO;
    wcsncpy(n.szInfoTitle, title, 63); wcsncpy(n.szInfo, text, 255);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

#include "profiles.h"
#include "launcher.h"
void stepAside(bool on) { g_launcher.stepAside(on); }
void planState(int s) { g_launcher.plan = s; g_launcher.redraw(); }
bool quietCheck() { const bool q = g_launcher.quiet; g_launcher.quiet = false; return q; }

#include "menu.h"

bool launcherAsk(int what, bool open) {
    if (!g_launcher.visible()) { if (!open) return false; if (g_edit) setEdit(false); g_launcher.open(); }
    g_launcher.ask(what);
    return true;
}
bool launcherNote(const wchar_t* text, COLORREF c) { if (!g_launcher.visible()) return false; g_launcher.note(text, c); return true; }
void profileItems(DarkMenu& d, HMENU m) {
    const auto v = g_profiles.list();
    for (size_t i = 0; i < v.size(); i++) d.add(m, ID_PROFILE + i, v[i].c_str(), v[i] == g_profiles.active ? DarkMenu::CHECK : 0);
    d.line(m);
    d.add(m, ID_PNEW, L"Nowy profil (kopia tego)...", 0, 30); d.add(m, ID_PREN, L"Zmień nazwę...", 0, 31);
    d.add(m, ID_PDEL, L"Usuń ten profil...", v.size() > 1 ? 0 : DarkMenu::OFF, 32);
}
void showProfiles() {  // lista pod przyciskiem w launcherze
    DarkMenu d; profileItems(d, d.root);
    if (const int id = d.show(g_launcher.hwnd ? g_launcher.hwnd : g_main)) PostMessageW(g_main, WM_COMMAND, id, 0);
}
void profileChanged() {
    for (int i = 0; i < P_COUNT; i++) applySize(i);
    saveSettings(); tick(); g_launcher.redraw();
}
void showMenu() {
    DarkMenu d; const HMENU m = d.root; wchar_t b[96];
    const auto on = [](bool x) { return x ? DarkMenu::CHECK : 0; };
    if (g_target >= 0) {  // menu jednego panelu
        const auto& in = Launcher::info(g_target); std::wstring t = in.name; CharUpperBuffW(&t[0], (DWORD)t.size());
        d.add(m, 0, t.c_str(), DarkMenu::HEAD, in.ic); d.line(m);
        const HMENU al = d.sub(m, L"Wyrównaj do ekranu", 23);
        for (int a = 0; a < ALIGNS; a++) { if (a == AL_TOP) d.line(al); d.add(al, ID_ALIGN + a, ALIGN[a], 0, 22 + a); }
        const Place& p = place(g_target);
        _snwprintf(b, 96, L"Przywróć rozmiar i szerokość\t%d%% / %d%%", p.size, p.wide); d.add(m, ID_PLAIN, b, p.size == 100 && p.wide == 100 ? DarkMenu::OFF : 0, 11);
        if (g_target == P_INPUT || g_target == P_TRACE || g_target == P_BARS) d.add(m, ID_SPLIT, place(P_INPUT).split ? L"Połącz wykres i inputy" : L"Rozdziel wykres i inputy", 0, 35);
        if (g_target == P_TYRES || g_target == P_COMBO) d.add(m, ID_RAW, L"Surowe temperatury", on(g_rawTyres), 18);
        if (g_target == P_STAND) {
            const HMENU a = d.sub(m, L"Kierowcy z twojej klasy", 10), o = d.sub(m, L"Kierowcy z innych klas", 10);
            d.add(a, ID_ROWS, L"Automatycznie", on(!p.rows)); d.line(a);
            for (int k : {1, 3, 5, 7, 9, 12, 14}) { _snwprintf(b, 96, L"%d", k); d.add(a, ID_ROWS + k, b, on(p.rows == k)); }
            for (int k = OTHERS_MAX; k >= 0; k--) { if (k) _snwprintf(b, 96, L"%d z każdej", k); d.add(o, ID_OTHERS + k, k ? b : L"Ukryj inne klasy", on(p.others == k)); }
        } else if (g_target == P_REL) {
            const HMENU a = d.sub(m, L"Ile aut pokazać", 10);
            for (int k = REL_SIDE; k; k--) { _snwprintf(b, 96, L"%d przed i %d za tobą", k, k); d.add(a, ID_SIDE + k, b, on(p.rows == k)); }
        }
        d.add(m, ID_PANEL + g_target, L"Ukryj ten overlay", 0, 28);
        d.line(m);
    } else {
        d.add(m, ID_LAUNCHER, L"Otwórz launcher", DarkMenu::MAIN, 0);
        if (!g_edit) d.add(m, ID_EDIT, L"Ustaw overlaye na ekranie\tCtrl+Shift+F9", 0, 2);
        d.line(m);
    }
    profileItems(d, d.sub(m, (L"Profil: " + g_profiles.active).c_str(), 33));
    const HMENU ov = d.sub(m, L"Overlaye", 1);
    for (int i = 0; i < P_MENU; i++) if (exists(i)) d.add(ov, ID_PANEL + i, Launcher::info(i).name, on(place(i).enabled), Launcher::info(i).ic);
    _snwprintf(b, 96, L"Układ: %ls", LAYOUT_DEF[g_layout].label);
    const HMENU la = d.sub(m, b, 2);
    for (int k = 0; k < LAYOUTS; k++) d.add(la, ID_LAYOUT + k, LAYOUT_DEF[k].label, on(k == g_layout));
    d.line(la); d.add(la, ID_AUTO, L"Auto: zmieniaj z sesją", on(g_autoLayout)); d.add(la, ID_COPY, L"Skopiuj ten układ do pozostałych");
    _snwprintf(b, 96, L"Rozmiar wszystkich: %d%%", g_scale);
    const HMENU sc = d.sub(m, b, 27);
    for (int i = 0; i < (int)ARRAYSIZE(SCALES); i++) { _snwprintf(b, 96, L"%d%%", SCALES[i]); d.add(sc, ID_SCALE + i, b, on(SCALES[i] == g_scale)); }
    d.add(m, ID_RESET, L"Przywróć domyślny układ", 0, 11);
    d.line(m);
    if (g_edit) d.add(m, ID_DONE, L"Gotowe, zakończ ustawianie\tEsc", DarkMenu::MAIN, 13);
    else {
        const HMENU vo = d.sub(m, L"Głos inżyniera", 4);
        d.add(vo, ID_VOICE, L"Inżynier mówi", on(g_voiceOn)); d.add(vo, ID_SPOTTER, L"Auta przy boku", on(g_spotterOn) | (g_voiceOn ? 0 : DarkMenu::OFF)); d.add(vo, ID_BEEP, L"Sygnał przy LIFT", on(g_beepOn)); d.add(vo, ID_RADIO, L"Efekt radia", on(g_voice.radio));
        d.line(vo); d.add(vo, ID_TEST, L"Posłuchaj", 0, 14); d.add(vo, ID_NAV + Launcher::VOICE, L"Więcej ustawień głosu...", 0, 6);
        const HMENU ai = d.sub(m, L"AI i rozmowa", 5);
        d.add(ai, ID_TALK, L"Zapytaj teraz (mów po sygnale)", g_ai.earsInstalled() ? 0 : DarkMenu::OFF, 15); d.add(ai, ID_NAV + Launcher::TALK, L"Rozmowa", 0, 3);
        d.line(ai); for (int i = 0; i < AI_MODES; i++) d.add(ai, ID_AIMODE + i, i == AI_OFF ? L"Wyłączone" : i == AI_KEY ? L"Tylko gdy pytam" : i == AI_3LAPS ? L"Też co 3 okrążenia" : L"Też co okrążenie", on(i == g_aiMode));
        d.line(ai); d.add(ai, ID_NAV + Launcher::BRAIN, L"Model, logowanie i klucze...", 0, 6);
        d.add(m, ID_FOCUS, L"Ukryj, gdy gra nie jest na wierzchu", on(g_hideUnfocused));
        d.line(m);
        d.add(m, ID_UPDATE, g_updateFound ? L"Pobierz nową wersję\t" LMU_WVERSION : L"Sprawdź aktualizacje\t" LMU_WVERSION, 0, 12); d.add(m, ID_NAV + Launcher::SETTINGS, L"Ustawienia", 0, 6);
        d.add(m, ID_EXIT, L"Wyłącz overlay", 0, 29);
    }
    const int id = d.show(g_edit ? g_shield.window() : g_main);
    if (id) PostMessageW(g_main, WM_COMMAND, id, 0);
}

void shield(bool on) { g_shield.show(on); }

void testVoice() {  // przy zmianie glosu od razu slychac roznice
    for (const wchar_t* t : {L"Radio działa. Słyszę cię dobrze.", L"Boks za dwa okrążenia.", L"Ustaw energię na 64 procent."}) g_voice.say(t, false, g_main, WM_VOICE);
}

void command(int id) {
    g_userUntil = GetTickCount64() + 90000;
    if (id == ID_EDIT) { setEdit(!g_edit); return; }
    if (id == ID_EXIT) { DestroyWindow(g_main); return; }
    if (id == ID_DONE) { if (g_edit) setEdit(false); return; }
    if (id == ID_MENU) { g_target = -1; showMenu(); return; }
    if (id >= ID_PROFILE && id < ID_PROFILE + Profiles::MOST) {
        const auto v = g_profiles.list(); const size_t k = id - ID_PROFILE;
        if (k < v.size() && g_profiles.use(v[k])) profileChanged();
        return;
    }
    if (id == ID_PMENU) { showProfiles(); return; }
    if (id == ID_PNEW || id == ID_PREN || id == ID_PDEL) { if (g_edit) setEdit(false); g_launcher.open(); g_launcher.ask(id); return; }
    if (id == ID_ASK_OK) { if (g_launcher.answer()) profileChanged(); return; }
    if (id == ID_ASK_NO) { g_launcher.ask(0); return; }
    if (id == ID_PLAIN) { if (g_target >= 0) { place(g_target).size = place(g_target).wide = 100; applySize(g_target); saveSettings(); tick(); } return; }
    if (id == ID_LAUNCHER) {
        if (g_edit) setEdit(false);
        g_launcher.open(); return; }
    if (id == ID_GAME) { ShellExecuteW(nullptr, L"open", L"steam://rungameid/2399420", nullptr, nullptr, SW_SHOWNORMAL); return; }
    if (id == ID_FOLDER) { ShellExecuteW(nullptr, L"open", g_dir, nullptr, nullptr, SW_SHOWNORMAL); return; }
    if (id == ID_AUTOSTART) { Launcher::setAutostart(!Launcher::autostart()); g_launcher.redraw(); return; }
    if (id >= ID_NAV && id < ID_NAV + Launcher::PAGES) { g_launcher.open(id - ID_NAV); return; }
    if (id == ID_SEND) { talkAsk(g_launcher.typed()); g_launcher.redraw(); return; }
    if (id >= ID_ASK && id < ID_ASK + Launcher::CHIPS) {
        char u[300]; WideCharToMultiByte(CP_UTF8, 0, Launcher::CHIP[id - ID_ASK], -1, u, 300, nullptr, nullptr);
        talkAsk(u); g_launcher.redraw(); return;
    }
    g_launcher.redraw();
    if (id >= ID_ROWS && id <= ID_SIDE + REL_SIDE) {
        if (id > ID_SIDE) place(P_REL).rows = id - ID_SIDE;
        else if (id >= ID_OTHERS && id <= ID_OTHERS + OTHERS_MAX) place(P_STAND).others = id - ID_OTHERS;
        else if (id <= ID_ROWS + OWN_MAX) place(P_STAND).rows = id - ID_ROWS;
        g_panel[P_STAND].stale = g_panel[P_REL].stale = true; saveSettings(); tick(); g_launcher.redraw(); return;
    }
    if (id >= ID_ALIGN && id < ID_ALIGN + ALIGNS) { if (g_target >= 0) alignPanel(g_target, (Align)(id - ID_ALIGN)); return; }
    if (id >= ID_ACCENT && id < ID_ACCENT + Launcher::ACCENTS) { g_accent = Launcher::ACCENT[id - ID_ACCENT]; for (auto& p : g_panel) p.stale = true; }
    else if (id >= ID_ME && id < ID_ME + Launcher::ACCENTS) { g_me = Launcher::MINE[id - ID_ME]; for (auto& p : g_panel) p.stale = true; }
    else if (id == ID_FOCUS) g_hideUnfocused = !g_hideUnfocused;
    else if (id == ID_AUTO) g_autoLayout = !g_autoLayout;
    else if (id == ID_COPY) { for (int k = 0; k < LAYOUTS; k++) if (k != g_layout) memcpy(g_place[k], g_place[g_layout], sizeof g_place[k]); }
    else if (id >= ID_LAYOUT && id < ID_LAYOUT + LAYOUTS) setLayout(id - ID_LAYOUT);
    else if (id == ID_VOICE) { g_voiceOn = !g_voiceOn; g_engineer = Engineer(); }
    else if (id == ID_SPOTTER) g_spotterOn = !g_spotterOn;
    else if (id == ID_BEEP) g_beepOn = !g_beepOn;
    else if (id == ID_RADIO) { g_voice.radio = !g_voice.radio; testVoice(); }
    else if (id == ID_WINVOICE) { g_voice.useWindows = !g_voice.useWindows; testVoice(); }
    else if (id >= ID_TONE && id < ID_TONE + (int)ARRAYSIZE(TONES)) { g_voice.tone = TONES[id - ID_TONE].semitones; testVoice(); }
    else if (id >= ID_HUMOR && id < ID_HUMOR + 3) {
        g_joker.level = id - ID_HUMOR;
        if (g_joker.level) spareJoke();
    }
    else if (id >= ID_AIMODE && id < ID_AIMODE + AI_MODES) {
        if (id == ID_AIMODE + AI_OFF || g_ai.hasKey(MODELS[g_aiModel].who) || keyDialog()) g_aiMode = id - ID_AIMODE;
        g_aiOffByUser = id == ID_AIMODE + AI_OFF; g_aiPause = 0;
        if (g_aiMode != AI_OFF && !g_ai.voiceInstalled()) { onAi(LiveAi::NO_VOICE, nullptr); }
    }
    else if (id >= ID_MODEL && id < ID_MODEL + (int)ARRAYSIZE(MODELS)) {
        g_aiModel = id - ID_MODEL; g_aiPause = 0; g_ai.retryAll(); g_aiOffByUser = false; g_aiError.clear();
        if (g_aiMode == AI_OFF && g_ai.hasKey(MODELS[g_aiModel].who)) g_aiMode = AI_KEY;  // wybrany i gotowy = wlaczony
        else if (g_aiMode == AI_OFF && MODELS[g_aiModel].who != CLAUDE_PLAN) keyDialog();
        if (g_aiMode != AI_OFF && !g_ai.hasKey(MODELS[g_aiModel].who) && !keyDialog()) g_aiMode = AI_OFF;
    }
    else if (id == ID_KEY) {
        if (MODELS[g_aiModel].who != CLAUDE_PLAN) keyDialog();
        else {
            AiJob j; j.check = true;
            if (!g_ai.ask(j)) popup(L"Sprawdzenie AI", L"AI właśnie odpowiada. Spróbuj jeszcze raz za chwilę.");
        }
    }
    else if (id == ID_UPDATE) { if (!g_update.check(true)) g_update.asked = true; g_launcher.redraw(); return; }  // juz sprawdza: wynik i tak pokazemy
    else if (id == ID_UPDATE + 10) { g_update.download(); g_launcher.open(); return; }  // postep widac w launcherze
    else if (id == ID_AUTOUPDATE) { g_autoUpdate = !g_autoUpdate; g_updateAt = 0; }
    else if (id == ID_AIERR) { popup(L"Ostatni błąd AI", aiErrorText(L"AI ostatnio nie odpowiedziało.").c_str()); return; }
    else if (id == ID_TALK) { talkStart(true, false); return; }
    else if (id == ID_LEARN) {
        g_btn.learning = true; g_btn.listen(g_main); g_learnUntil = GetTickCount64() + 12000; setPeriod(33);
        balloon(L"Przycisk rozmowy", L"Naciśnij teraz przycisk na kierownicy lub klawisz (masz 12 sekund).");
        return;
    }
    else if (id == ID_LOGIN) { loginPlan(false); return; }
    else if (id == ID_LOGIN + 9) { AiJob j; j.check = true; g_loginDone = g_ai.ask(j); return; }
    else if (id == ID_UNLEARN) { g_btn.device = 0; g_btn.listen(g_main); }
    else if (id == ID_EARS || id == ID_GETVOICE) {
        wchar_t bat[MAX_PATH + 40]; _snwprintf(bat, MAX_PATH + 39, L"%lsai\\pobierz.bat", g_dir); bat[MAX_PATH + 39] = 0;
        if (GetFileAttributesW(bat) == INVALID_FILE_ATTRIBUTES) balloon(L"Brak folderu ai", L"Zainstaluj overlay jeszcze raz instalatorem LMU-Overlay-Setup.exe.");
        else ShellExecuteW(nullptr, L"open", bat, id == ID_EARS ? L"sluch" : L"glos", nullptr, SW_SHOWNORMAL);
        return;
    }
    else if (id == ID_AITEST) {
        if (!g_ai.hasKey(MODELS[g_aiModel].who) && !keyDialog()) return;
        if (g_aiMode == AI_OFF) g_aiMode = AI_KEY;
        if (g_ai.busy() || g_aiReady) { popup(L"Żywe AI", L"AI właśnie odpowiada. Spróbuj jeszcze raz za chwilę."); return; }
        g_aiTest = true;
        talkKey();
    }
    else if (id == ID_TEST) {
        g_voice.beep();
        testVoice();
    }
    else if (id == ID_RESET) {
        for (int i = 0; i < P_COUNT; i++) place(i).size = place(i).wide = 100;
        defaultPositions();
        for (int i = 0; i < P_COUNT; i++) applySize(i);
    }
    else if (id == ID_SPLIT) splitInputs();
    else if (id == ID_RAW) { g_rawTyres = !g_rawTyres; g_panel[P_TYRES].stale = g_panel[P_COMBO].stale = true; }
    else if (id >= ID_PANEL && id < ID_PANEL + P_MENU) {
        bool& on = place(id - ID_PANEL).enabled; on = !on;
        if (id - ID_PANEL == P_COMBO) place(P_DASH).enabled = place(P_TYRES).enabled = !on;  // laczony zastepuje dwa osobne i na odwrot
    }
    else if (id >= ID_SCALE && id < ID_SCALE + (int)ARRAYSIZE(SCALES)) { g_scale = SCALES[id - ID_SCALE]; for (int i = 0; i < P_COUNT; i++) applySize(i); }
    else return;
    saveSettings();
    tick();
}

LRESULT CALLBACK panelProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    static SIZE held{}; static POINT grab{}; static int pull = 0, pullW = 0, pullX = 0;  // pull: 1 = za lewa krawedz, 2 = za prawa
    int i = 0;
    while (i < P_COUNT && g_panel[i].hwnd != h) i++;
    switch (m) {
        case WM_CLOSE: PostMessageW(g_main, WM_CLOSE, 0, 0); return 0;  // zamkniecie panelu = zamkniecie calego overlaya
        case WM_NCHITTEST: {  // caly panel mozna przeciagac, a za boczne krawedzie rozciagac (mysz dostaje tylko w trybie ustawiania)
            RECT r; GetWindowRect(h, &r); const int x = (short)LOWORD(l), e = px(9, g_scale / 100.0);
            return i < P_MENU && (x < r.left + e || x >= r.right - e) ? HTCLIENT : HTCAPTION;
        }
        case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursorW(nullptr, IDC_SIZEWE)); return TRUE; } break;
        case WM_LBUTTONDOWN:
            if (i < P_MENU) { RECT r; GetWindowRect(h, &r); GetCursorPos(&grab); pullW = r.right - r.left; pullX = r.left; pull = grab.x < (r.left + r.right) / 2 ? 1 : 2; SetCapture(h); }
            return 0;
        case WM_MOUSEMOVE:
            if (pull && !(w & MK_LBUTTON)) { pull = 0; ReleaseCapture(); saveSettings(); }  // puszczenie przycisku moglo nas ominac
            if (pull && i < P_MENU) { POINT c; GetCursorPos(&c); const int was = place(i).wide; stretchPanel(i, pull == 1, pullW, pullX, c.x - grab.x); if (place(i).wide != was) { applySize(i); tick(); } }
            return 0;
        case WM_LBUTTONUP: if (pull) { pull = 0; ReleaseCapture(); saveSettings(); if (g_edit) g_shield.focus(); } return 0;
        case WM_CAPTURECHANGED: pull = 0; return 0;
        case WM_NCRBUTTONDOWN: return 0;  // inaczej system czeka tu na puszczenie przycisku i menu nigdy sie nie otwiera
        case WM_NCRBUTTONUP: g_target = i < P_MENU ? i : -1; showMenu(); return 0;
        case WM_ENTERSIZEMOVE: if (i < P_COUNT) { RECT r; GetWindowRect(h, &r); GetCursorPos(&grab); grab.x -= r.left; grab.y -= r.top; held = panelSize(i); } return 0;
        case WM_MOVING: {
            RECT& r = *(RECT*)l; POINT c; GetCursorPos(&c);
            int x = c.x - grab.x, y = c.y - grab.y; const RECT m = screenOf(x, y, held);
            snap(x, false, m, held, 8); snap(y, true, m, held, 8);
            OffsetRect(&r, x - r.left, y - r.top);
            return TRUE;
        }
        case WM_NCLBUTTONDBLCLK: return 0;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_MOUSEWHEEL:
            if (i < P_COUNT && g_edit) {  // kolko nad panelem zmienia jego rozmiar
                place(i).size = (int)clampd(place(i).size + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? 5 : -5), 50, 200);
                applySize(i); tick();
            }
            return 0;
        case WM_KEYDOWN: if (w == VK_ESCAPE && g_edit) PostMessageW(g_main, WM_COMMAND, ID_DONE, 0); return 0;
        case WM_EXITSIZEMOVE:
            if (g_edit) g_shield.focus();  // klawiatura wraca do blokady, zeby Esc dzialal
            if (i < P_COUNT) {
                RECT r; GetWindowRect(h, &r);
                place(i).x = r.left; place(i).y = r.top;
                saveSettings();
            }
            return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

LRESULT CALLBACK mainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == g_taskbarMsg && m) { trayIcon(true); return 0; }
    switch (m) {
        case WM_TIMER: tick(); return 0;
        case WM_MEASUREITEM: if (DarkMenu::now()) DarkMenu::now()->measure(*(MEASUREITEMSTRUCT*)l); return TRUE;
        case WM_DRAWITEM: if (DarkMenu::now()) DarkMenu::now()->draw(*(DRAWITEMSTRUCT*)l); return TRUE;
        case WM_HOTKEY: if (w != 2) setEdit(!g_edit);
            else { talkStart(false, true); if (g_talk != TALK_RECORD) talkKey(); }  // przytrzymanie = rozmowa, klikniecie = "co slychac?"
            return 0;
        case WM_INPUT:
            if (g_btn.input((HRAWINPUT)l)) {
                g_btn.listen(h); saveSettings();
                balloon(L"Przycisk rozmowy zapisany", L"Przytrzymaj go i mów. Puść, gdy skończysz.");
            } else if (g_btn.down() && g_talk == TALK_IDLE) talkStart(false, false);
            break;
        case WM_AI: onAi(w, (Speech*)l); return 0;
        case WM_UPDATE: onUpdate(w); return 0;
        case WM_COMMAND: command(LOWORD(w)); return 0;
        case WM_TRAY:
            if (l == WM_RBUTTONUP) { g_target = -1; showMenu(); }
            else if (l == WM_LBUTTONUP) g_launcher.open();
            return 0;
        case WM_VOICE:
            if (w == Voice::NO_POLISH_VOICE)
                balloon(L"Brak polskiego głosu", L"Ustawienia Windows > Czas i język > Mowa > Dodaj głosy > Polski. Potem uruchom overlay ponownie.");
            return 0;
        case WM_DESTROY: g_ai.shutdown(); saveSettings(); g_profiles.store(); trayIcon(false); PostQuitMessage(0); return 0;
        case WM_ENDSESSION: if (w) { saveSettings(); g_profiles.store(); } return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR args, int) {
    const bool tray = wcsstr(args, L"/tray") != nullptr;  // start z Windows: bez okna
    CreateMutexW(nullptr, FALSE, L"LMU_Overlay_Single");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {  // juz dziala: pokaz jego launcher
        const HWND w = FindWindowW(L"LMUOverlayMain", nullptr);
        DWORD pid = 0; GetWindowThreadProcessId(w, &pid);
        if (w && !tray) { AllowSetForegroundWindow(pid); PostMessageW(w, WM_COMMAND, ID_LAUNCHER, 0); }
        return 0;
    }

    // Ustepujemy pierwszenstwa grze i prosimy Windows o tryb oszczedny (EcoQoS).
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    struct { ULONG version, mask, state; } eco{1, 1, 1};
    SetProcessInformation(GetCurrentProcess(), (PROCESS_INFORMATION_CLASS)4 /*ProcessPowerThrottling*/, &eco, sizeof eco);

    for (int id : {10, 11, 12, 13, 14, 15, 16}) {  // czcionki sa w exe, nic sie nie instaluje w systemie
        const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
        DWORD n = 0;
        if (r) AddFontMemResourceEx(LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r), nullptr, &n);
    }
    g_marks = marksWork();

    GetModuleFileNameW(nullptr, g_ini, MAX_PATH - 4);
    wcscpy(g_dir, g_ini);
    if (wchar_t* s = wcsrchr(g_dir, L'\\')) s[1] = 0;
    if (wchar_t* dot = wcsrchr(g_ini, L'.')) wcscpy(dot, L".ini");

    WNDCLASSW wc{};
    wc.hInstance = inst; wc.hCursor = LoadCursorW(nullptr, IDC_SIZEALL);
    wc.lpfnWndProc = panelProc; wc.lpszClassName = L"LMUOverlayPanel";
    RegisterClassW(&wc);
    wc.lpfnWndProc = mainProc; wc.lpszClassName = L"LMUOverlayMain";
    RegisterClassW(&wc);

    g_taskbarMsg = RegisterWindowMessageW(L"TaskbarCreated");
    g_main = CreateWindowExW(WS_EX_TOOLWINDOW, L"LMUOverlayMain", L"LMU Overlay", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, inst, nullptr);
    const bool setup = loadSettings();
    g_profiles.load();
    for (int i = 0; i < P_COUNT; i++) {
        g_panel[i].hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                                          L"LMUOverlayPanel", DEFS[i].key, WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, inst, nullptr);
        applySize(i);
    }
    trayIcon(true);
    RegisterHotKey(g_main, 1, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_F9);
    g_update.notify = g_main; g_update.msg = WM_UPDATE; g_updateAt = GetTickCount64() + 4000;
    RegisterHotKey(g_main, 2, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_F10);
    wcscpy(g_ai.dir, g_dir);
    if (g_aiMode == AI_OFF && !g_ai.hasKey(MODELS[g_aiModel].who)) g_aiModel = FREE_MODEL;  // nic nie skonfigurowano: proponujemy darmowy
    g_ai.notify = g_main; g_ai.msg = WM_AI;
    if (g_btn.device) g_btn.listen(g_main);
    g_joker.seed((unsigned)GetTickCount64());
    (void)setup;
    tick();
    if (!tray) g_launcher.open(0);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
