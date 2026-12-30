// Przeglad wygladu: rysuje kazdy panel (dane zwykle i skrajne) oraz kazda strone launchera i zglasza napisy uciete,
// za szerokie albo nachodzace na inne. Uruchamiany w GitHub Actions na prawdziwym Windowsie: audyt.exe, kod 0 = czysto.
#define AUDYT
#define wWinMain niewazneMain
#include "../src/main.cpp"
#undef wWinMain
#include <set>

struct Lezy { std::wstring t; RECT r; };
static std::vector<Lezy> g_lezy; static std::string g_gdzie; static int g_bledy = 0, g_ile = 0; static std::set<std::string> g_byly;
static std::string u8(const std::wstring& w) { std::string s(w.size() * 4 + 1, 0); s.resize(WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], (int)s.size(), nullptr, nullptr)); return s; }
static void blad(const std::string& co) { if (g_byly.insert(g_gdzie + co).second) { g_bledy++; printf("%s: %s\n", g_gdzie.c_str(), co.c_str()); } }
void audytUciety(const wchar_t* t) { blad("uciety po 27 znakach [" + u8(t) + "]"); }
void audytNapis(const wchar_t* t, int l, int top, int r, int b, int over) {
    if (!*t) return;
    g_ile++;
    if (over > 1) blad("nie miesci sie o " + std::to_string(over) + " px [" + u8(t) + "]");
    g_lezy.push_back({t, {l, top, r, b}});
}
void audytOdNowa() { g_lezy.clear(); }
static void nachodza() {
    for (size_t i = 0; i < g_lezy.size(); i++) for (size_t j = i + 1; j < g_lezy.size(); j++) {
        RECT x; if (IntersectRect(&x, &g_lezy[i].r, &g_lezy[j].r) && x.right - x.left > 1 && x.bottom - x.top > 1) blad("[" + u8(g_lezy[i].t) + "] nachodzi na [" + u8(g_lezy[j].t) + "] o " + std::to_string(x.right - x.left) + " px");
    }
    g_lezy.clear();
}
// Z zmienna AUDYT_OBRAZY zapisuje tez obrazki do obejrzenia.
static void bmp(const std::string& name, const DWORD* p, int w, int h, bool flip) {
    static const wchar_t* dir = _wgetenv(L"AUDYT_OBRAZY"); if (!dir || !p) return;
    std::string f = name; for (char& c : f) if (c == ' ' || c == '/') c = '_';
    FILE* o = _wfopen((std::wstring(dir) + L"\\" + std::wstring(f.begin(), f.end()) + L".bmp").c_str(), L"wb"); if (!o) return;
    BITMAPFILEHEADER a{}; BITMAPINFOHEADER b{}; a.bfType = 0x4d42; a.bfOffBits = sizeof a + sizeof b; a.bfSize = a.bfOffBits + w * h * 4; b.biSize = sizeof b; b.biWidth = w; b.biHeight = flip ? -h : h; b.biPlanes = 1; b.biBitCount = 32;
    fwrite(&a, sizeof a, 1, o); fwrite(&b, sizeof b, 1, o); fwrite(p, 4, w * h, o); fclose(o);
}
static void zdjecieOkna(const std::string& name) {
    RECT r; GetClientRect(g_launcher.hwnd, &r); const HDC dc = GetDC(g_launcher.hwnd), m = CreateCompatibleDC(dc); BITMAPINFO bi{}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32}; void* px = nullptr;
    const HBITMAP b = CreateDIBSection(m, &bi, DIB_RGB_COLORS, &px, nullptr, 0); const HGDIOBJ old = SelectObject(m, b); BitBlt(m, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY); GdiFlush(); bmp(name, (DWORD*)px, r.right, r.bottom, true);
    SelectObject(m, old); DeleteObject(b); DeleteDC(m); ReleaseDC(g_launcher.hwnd, dc);
}
static void pompuj() { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m); }
static void skrajne(Data& d) {  // najszersze wartosci, jakie moga sie trafic
    View& v = d.v; auto* car = const_cast<LMUVehicleScoring*>(d.veh); auto* cx = const_cast<CarX*>(d.x);
    v.place = 58; v.cars = 60; v.classPlace = 24; v.classCars = 28; v.delta = -88.88; v.hasDelta = true; v.last = v.best = v.pred = v.ideal = 758.888; v.timeLeft = 86399; v.lap = 388; v.lapsToGo = 188.8; v.limits = 10; v.limitsMax = 12;
    v.fuel = 108.8; v.fuelLap = 12.88; v.fuelLaps = 88.8; v.fuelNeed = 888.8; v.ve = 100; v.veLap = 12.88; v.veLaps = 88.8; v.veNeed = 888.8; v.fcy = true; v.wet = 100;
    v.st = {true, 28, 28, 100, 108, 108, 1.28, 1.48, true, true, true, 12.88, 0.88, 288}; v.out.loss = 188; v.out.classPlace = 28; v.out.lost = 14; v.out.gapAhead = 88.8; v.out.gapBehind = 88.8;
    for (int i = 0; i < 24; i++) {
        strcpy(car[i].mDriverName, i & 1 ? "Maksymilian Wieniawski-Dlugoszow" : "Wolfgang Hohenzollern"); sprintf(car[i].mVehicleName, "Zespol #%d:WEC", 888 - i); car[i].mBestLapTime = 758.888; car[i].mLastLapTime = 758.888 + (i % 3 ? 0 : 1); car[i].mNumPenalties = 3; cx[i].ve = 1; car[i].mPlace = (uint8_t)(30 + i);
        if (i % 5 == 2) car[i].mFinishStatus = 2;
        static const char* const INNE[] = {"PEU", "LAM", "ALP", "SCG", "GEN", "ISO", "VAN", "LIG", "GIN", "DUQ", "ADE", "CAD"}; if (i % 2) strcpy(cx[i].brand, INNE[i / 2]);
    }
    for (int i = 0; i < v.standN; i++) { auto& r = v.stand[i]; if (r.header) { r.count = 28; r.gap = 758.888; } else { r.classPlace = 20 + i % 8; r.gap = i & 1 ? 88.8 : 288; r.lapsDown = i % 4 == 3 ? 28 : 0; r.interval = 88.8; r.gained = i & 1 ? 18 : -18; } }
    for (auto& r : v.rel) { r.classPlace = 28; if (!r.player) r.gap = r.gap < 0 ? -88.8 : 88.8; }
    for (int i = 0; i < HIST; i++) { v.hist[i].lap = 388 - i; v.hist[i].time = 758.888 + i * 60; v.hist[i].ve = 12.88; v.hist[i].fuel = 12.88; }
    for (double& s : v.sect) s = 288.888;
    auto& t = d.t; t.mLapInvalidated = true; t.mElapsedTime = 5000; t.mLapStartET = 1412; t.mEngineRPM = 18850; t.mEngineMaxRPM = 19000; t.mLocalVel.z = -100; t.mSpeedLimiterActive = true; t.mWiperState = 1; t.mABSActive = true; t.mBatteryChargeFraction = 1; t.mElectricBoostMotorState = 3; t.mUnfilteredThrottle = t.mUnfilteredBrake = t.mUnfilteredClutch = 1;
    t.mTC = t.mTCSlip = t.mTCCut = t.mABS = t.mMotorMap = t.mMigration = t.mFrontAntiSway = t.mRearAntiSway = 12; t.mMigrationMax = 12; t.mRearBrakeBias = 0.422;
    for (int i = 0; i < 4; i++) { auto& w = t.mWheels[i]; w.mTireCarcassTemperature = 401; for (int k = 0; k < 3; k++) w.mTemperature[k] = w.mTireInnerLayerTemperature[k] = 401; w.mWear = 1; w.mPressure = 288; w.mBrakeTemp = 1361; w.mCompoundType = 3; v.wearLap[i] = 12.88; }
    v.lapsToGo = 188.8; d.info.mTrackTemp = 58; d.info.mAmbientTemp = 48; d.info.mRaining = 1; d.info.mCloudCoverage = 3; d.info.mSession = 5; d.info.mTimeOfDay = 86399; d.info.mTrackGripLevel = 0;
    d.rest.pitTime = 188; d.rest.aero = d.rest.susp = 1; for (auto& f : d.rest.fc) f.rain = 100; d.engine = ENG_HOT; d.cue = {CUE_SOON, 888};
}
int wmain() {
    SetConsoleOutputCP(CP_UTF8);
    for (int id : {10, 11, 12, 13, 14, 15, 16}) { const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA); DWORD n = 0; if (r) AddFontMemResourceEx(LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r), nullptr, &n); else puts("brak czcionki"); }
    g_marks = marksWork(); g_gdzie = "czcionka"; if (!g_marks) blad("znaczki marek nie dzialaja (Marki.ttf)");
    GetTempPathW(MAX_PATH - 40, g_dir); wcscat(g_dir, L"lmu-audyt\\"); CreateDirectoryW(g_dir, nullptr); _snwprintf(g_ini, MAX_PATH, L"%lsaudyt.ini", g_dir); DeleteFileW(g_ini); wcscpy(g_ai.dir, g_dir);
    loadSettings(); g_scale = 100;
    static Data d; static Scene s; Canvas c;
    makeDemo(g_demo); g_demo.layoutName = L"KWALIFIKACJE";
    for (int tryb = 0; tryb < 8; tryb++) {
        makeDemo(d); d.layoutName = L"KWALIFIKACJE"; g_rawTyres = tryb == 4; const bool znaczki = g_marks; if (tryb == 7) g_marks = false;  // litery zapasowe tez musza sie miescic
        g_own = tryb == 1 ? OWN_MAX : tryb == 3 ? 3 : tryb == 4 ? 1 : 0; g_others = tryb == 3 ? 1 : tryb == 4 ? 0 : OTHERS_MAX; g_side = tryb == 3 ? 1 : tryb == 4 ? 2 : REL_SIDE;
        if (tryb & 1) skrajne(d);
        if (tryb == 2) { d.v.race = false; d.v.st.ok = false; d.v.out.ok = false; d.info.mSession = 5; d.v.canFinishCalc = false; d.v.hasVe = false; d.v.timeLeft = -1; d.v.maxLaps = 60; d.t.mElectricBoostMotorState = 0; d.engine = ENG_OFF; d.v.hasDelta = false; }
        if (tryb == 3) { d.v.fcy = false; d.v.penalties = 2; d.v.st.pitIn = 0; d.engine = ENG_DEAD; d.v.hasVe = false; d.t.mGear = -1; d.cue = {CUE_COAST, 0}; d.v.timeLeft = -1; d.v.maxLaps = 388; }
        if (tryb == 5) { d.v.fcy = false; d.v.blue = true; d.v.st.lift = false; d.v.st.stops = 0; for (auto& w : d.t.mWheels) w.mFlat = true; d.cue = {CUE_NONE, 0}; }
        if (tryb == 6) { d.v.st.ratioKnown = false; d.v.yellow = true; d.cue = {CUE_NONE, 0}; d.v.lap = 0; d.v.histN = 0; d.v.last = d.v.best = d.v.pred = d.v.ideal = 0; }
        if (tryb == 7) { d.v.fcy = d.v.blue = d.v.yellow = false; d.v.penalties = 0; d.cue = {CUE_NONE, 0}; d.v.timeLeft = 299; }
        for (int i = 0; i < P_COUNT; i++) for (double k : {0.75, 1.0, 1.5}) {
            if (tryb == 5 && i == P_HINT) continue;
            DEFS[i].build(s, d);
            char b[80]; sprintf(b, "%ls dane%d skala%.2f", DEFS[i].key, tryb, k); g_gdzie = b;
            if (s.h > DEFS[i].h + .5f) blad("tresc wyzsza niz okno: " + std::to_string((int)s.h));
            if (s.w > DEFS[i].w + .5f) blad("tresc szersza niz okno");
            if (s.n >= Scene::MAX) blad("za duzo elementow");
            c.resize(px(DEFS[i].w, k), px(DEFS[i].h, k), k); c.render(s, 200, false); if (k == 1.0) bmp(b, c.pixels(), c.width(), (int)s.h, true); nachodza();
        }
        g_marks = znaczki;
    }
    fflush(stdout); g_inLauncher = true;
    // Launcher: kazda strona, takze z profilem o najdluzszej nazwie i pytaniami.
    WNDCLASSW wc{}; wc.hInstance = GetModuleHandleW(nullptr); wc.lpfnWndProc = DefWindowProcW; wc.lpszClassName = L"AudytMain"; RegisterClassW(&wc);
    g_main = CreateWindowExW(0, L"AudytMain", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, nullptr);
    g_ai.notify = g_main;
    const auto strona = [&](const char* n) { g_gdzie = std::string("launcher ") + n; pompuj(); g_lezy.clear(); RedrawWindow(g_launcher.hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); zdjecieOkna(g_gdzie); if (g_lezy.size() < 8) blad("strona sie nie narysowala, napisow: " + std::to_string(g_lezy.size())); nachodza(); };
    static const char* const S[] = {"pulpit", "overlaye", "uklad", "rozmowa", "glos", "ai", "ustawienia"};
    for (int w = 0; w < 4; w++) {
        if (w == 1) { g_profiles.active = L"Wyscigi dlugodystansowe WWW"; g_updateFound = true; g_aiError = "You've hit your usage limit. Resets 5pm."; g_btn.device = 2; g_btn.button = 28; g_launcher.plan = 0; g_live = true; g_haveView = true; g_data = d; skrajne(d); g_data.v = d.v; for (int i = 0; i < 12; i++) g_laps.push_back({380 + i, 758.8 + i % 3, i != 4}); }
        if (w == 2) { g_aiModel = 2; g_live = false; g_rawTyres = true; place(P_INPUT).split = true; place(P_STAND).rows = 5; place(P_STAND).others = 0; place(P_REL).rows = 1; }
        if (w == 3) { g_aiModel = 0; g_aiOffByUser = true; g_aiMode = AI_OFF; g_joker.level = 0; }
        for (int p = 0; p < Launcher::PAGES; p++) { g_launcher.open(p); strona((std::string(S[p]) + " wariant" + std::to_string(w)).c_str()); }
        g_launcher.open(Launcher::OVER);
        for (int i = 0; i < P_MENU; i++) if (exists(i)) { SendMessageW(g_launcher.hwnd, WM_APP + 77, i, 0); strona((std::string("overlaye/") + u8(DEFS[i].key)).c_str()); }
    }
    g_update.found.version = "10.10.10";
    for (int a : {(int)ID_PNEW, (int)ID_PREN, (int)ID_PDEL, ID_UPDATE + 10}) { g_live = true; g_launcher.ask(a); g_lezy.clear(); g_gdzie = "pytanie " + std::to_string(a); pompuj(); g_onlyAsk = true; RedrawWindow(g_launcher.hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); g_onlyAsk = false; zdjecieOkna(g_gdzie); if (g_lezy.empty()) blad("pytanie sie nie narysowalo"); nachodza(); }
    printf("audyt: %d uwag, sprawdzono %d napisow\n", g_bledy, g_ile);
    return g_bledy ? 1 : 0;
}
