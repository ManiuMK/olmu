// Obliczenia overlayu - bez zaleznosci od Windows, dzieki czemu da sie je testowac osobno.
#pragma once
#include "lmu_data.h"
#include <cmath>
#include <cstring>
#include <initializer_list>

struct CarX { uint8_t comp; float ve; char brand[4]; };  // z telemetrii auta: mieszanka (0-3), energia 0..1 (<=0 = brak), skrot marki
struct Snapshot {  // spojna kopia tylko tych danych, ktorych potrzebujemy
    LMUScoringInfo info;
    LMUVehicleScoring veh[LMU_MAX_VEHICLES];
    CarX x[LMU_MAX_VEHICLES];
    int count;
    LMUVehicleTelemetry tele;  // tylko auto gracza
};

// Skrot marki z nazwy modelu albo zespolu; znaczek dobiera do niego brandMark() w panels.h.
inline void brandOf(const char* model, const char* team, char (&out)[4]) {
    static const struct { const char *key, *code; } B[] = {{"ferrari", "FER"}, {"499p", "FER"}, {"296", "FER"}, {"488", "FER"}, {"porsche", "POR"}, {"963", "POR"}, {"911", "POR"}, {"toyota", "TOY"}, {"gr010", "TOY"},
        {"bmw", "BMW"}, {"m hybrid", "BMW"}, {"m4", "BMW"}, {"cadillac", "CAD"}, {"v-series", "CAD"}, {"aston", "AMR"}, {"valkyrie", "AMR"}, {"vantage", "AMR"}, {"peugeot", "PEU"}, {"9x8", "PEU"}, {"alpine", "ALP"}, {"a424", "ALP"},
        {"lamborghini", "LAM"}, {"sc63", "LAM"}, {"huracan", "LAM"}, {"isotta", "ISO"}, {"tipo6", "ISO"}, {"glickenhaus", "SCG"}, {"scg", "SCG"}, {"vanwall", "VAN"}, {"vandervell", "VAN"}, {"genesis", "GEN"}, {"gmr", "GEN"},
        {"corvette", "COR"}, {"c8", "COR"}, {"z06", "COR"}, {"mclaren", "MCL"}, {"720s", "MCL"}, {"ford", "FOR"}, {"mustang", "FOR"}, {"lexus", "LEX"}, {"rc f", "LEX"}, {"mercedes", "MER"}, {"amg", "MER"},
        {"oreca", "ORE"}, {"ligier", "LIG"}, {"ginetta", "GIN"}, {"duqueine", "DUQ"}, {"adess", "ADE"}};
    out[0] = 0;
    for (const char* src : {model, team}) {
        char s[65] = {};
        for (int i = 0; i < 64 && src[i]; i++) s[i] = src[i] >= 'A' && src[i] <= 'Z' ? (char)(src[i] + 32) : src[i];
        for (const auto& b : B) if (std::strstr(s, b.key)) { std::memcpy(out, b.code, 4); return; }
    }
}

// Hamulce sa w kelwinach, choc opis danych gry mowi o stopniach Celsjusza (sprawdzone z HUD-em gry).
inline double brakeC(const LMUWheel& w) { return w.mBrakeTemp - 273.15; }
// Temperatury opony w stopniach: powierzchnia, warstwa pod nia i karkas.
inline double surfaceC(const LMUWheel& w) { return (w.mTemperature[0] + w.mTemperature[1] + w.mTemperature[2]) / 3 - 273.15; }
inline double innerC(const LMUWheel& w) { return (w.mTireInnerLayerTemperature[0] + w.mTireInnerLayerTemperature[1] + w.mTireInnerLayerTemperature[2]) / 3 - 273.15; }
inline double carcassC(const LMUWheel& w) { return w.mTireCarcassTemperature - 273.15; }
// Liczba, ktora pokazujemy. Ekran LMU od wersji 1.0 nie pokazuje zadnej z tych warstw wprost, tylko wartosc miedzy powierzchnia
// a warstwa wewnetrzna; dokladny wzor nie jest znany, wiec bierzemy srodek. Karkas byl o 2-3 stopnie za cieply.
inline double tyreC(const LMUWheel& w) { return w.mTemperature[1] > 200 && w.mTireInnerLayerTemperature[1] > 200 ? (surfaceC(w) + innerC(w)) / 2 : carcassC(w); }
// Temperatura, w ktorej opona trzyma najlepiej. Gra podaje ja raz w kelwinach, raz w stopniach; bez niej bierzemy typowa dla mieszanki.
inline double tyreOpt(const LMUWheel& w) {
    const double t = w.mOptimalTemp > 200 ? w.mOptimalTemp - 273.15 : w.mOptimalTemp;
    if (t >= 40 && t <= 140) return t;
    static const double TYPICAL[] = {80, 90, 100, 50};  // miekka, srednia, twarda, deszczowa
    return w.mCompoundType < 4 ? TYPICAL[w.mCompoundType] : 85;
}
// Stan silnika. Gra nie podaje jego uszkodzenia wprost: zostaja obroty, kontrolka przegrzania i brak momentu mimo gazu.
enum EngineState { ENG_OK, ENG_OFF, ENG_HOT, ENG_DEAD };
class EngineWatch {
    double without_ = 0, last_ = -1; bool dead_ = false;  // without_: ile sekund razem na gazie bez momentu
public:
    EngineState update(const LMUVehicleTelemetry& t) {
        const double dt = last_ >= 0 && t.mElapsedTime > last_ ? std::fmin(t.mElapsedTime - last_, 0.2) : 0; last_ = t.mElapsedTime;
        if (t.mEngineRPM < 100) { without_ = 0; dead_ = false; return ENG_OFF; }  // wylaczony albo zgasl
        // Popsuty silnik kreca jeszcze kola, wiec obroty sa, ale na pelnym gazie nie ma momentu. Limiter, TC, sprzeglo i zmiana biegu to nie awaria.
        const bool asks = t.mUnfilteredThrottle > 0.9 && t.mFilteredThrottle > 0.9 && t.mUnfilteredClutch < 0.1 && t.mGear > 0 && !t.mTCActive && !t.mSpeedLimiterActive && !t.mSpeedLimiter
                       && t.mEngineRPM < t.mEngineMaxRPM * 0.97;
        if (asks && t.mEngineTorque >= 5) { without_ = 0; dead_ = false; }  // ciagnie
        else if (asks && (without_ += dt) > 1.5) dead_ = true;
        return dead_ ? ENG_DEAD : t.mOverheating ? ENG_HOT : ENG_OK;
    }
};
constexpr double TYRE_OK = 15;  // tyle stopni od optymalnej to jeszcze norma: na zielono i "w normie" dla AI

inline bool okNum(double v) { return std::isfinite(v); }
inline double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

struct Average5 {
    double v[5]; int n = 0, pos = 0;
    void add(double x) { v[pos] = x; pos = (pos + 1) % 5; if (n < 5) n++; }
    double get() const { double s = 0; for (int i = 0; i < n; i++) s += v[i]; return n ? s / n : 0; }
};

struct RelRow {
    bool used, player, pit;
    int place, classPlace, lapDiff;  // lapDiff: +1 = rywal okrazenie przed nami, -1 = dublowany
    double gap;          // sekundy: >0 przed nami, <0 za nami
    const LMUVehicleScoring* car;
};

constexpr int REL_SIDE = 3;

struct LapRec { int lap; double time, fuel, ve; bool ok; };  // ok = okrazenie uznane przez gre
constexpr int HIST = 5;
enum SectorColor { SEC_NONE, SEC_SLOW, SEC_BEST, SEC_CLASS };  // brak / wolniej / rekord wlasny / najlepszy w klasie

struct StandRow {
    const LMUVehicleScoring* car;  // przy naglowku: dowolne auto tej klasy
    bool header, player, classBest;
    int classPlace, count, lapsDown;   // count: ile aut w klasie (naglowek)
    double gap;                        // do lidera klasy; w treningu roznica najlepszych okrazen
    double interval;                   // do auta przed w klasie
    int gained;                        // zysk (+) lub strata (-) miejsc w klasie od startu
};
constexpr int STAND_MAX = 32, OWN_MAX = 14, OTHERS_MAX = 3;  // najwiecej wierszy: nasza klasa, kazda inna

struct Strategy {
    bool ok;                 // sa dane o zuzyciu i wiadomo, ile zostalo do mety
    int stops, pitIn;        // ile postojow; za ile okrazen zjechac (0 = na koncu tego okrazenia)
    double setVe, setFuel, addFuel;  // co ustawic w boksie: energia [%], z tego wyjdzie paliwo [L], z czego dolane
    double ratio, ratioNeed; // uzyte fuel ratio i najmniejsze, przy ktorym paliwa nie zabraknie przed energia
    bool ratioKnown;         // false = nie znamy ustawienia gracza, uzyte wyliczone
    bool lift, liftVe;       // czy trzeba oszczedzac; cel w % energii czy w litrach
    double target, saving;   // cel zuzycia na okrazenie i ile to mniej niz normalnie
    int liftM;               // o ile metrow wczesniej puscic gaz (0 = jeszcze nie znamy hamowan)
};
enum CueState { CUE_NONE, CUE_SOON, CUE_LIFT, CUE_COAST };
struct Cue { CueState state; int meters; };

struct PitOut {  // co by bylo, gdyby zjechac teraz (rywale jada dalej)
    bool ok, measured;        // measured = strata w alei zmierzona, nie zalozona
    int classPlace, lost;     // pozycja w klasie po postoju i ile to miejsc w dol
    double loss;              // calkowita strata [s]
    const LMUVehicleScoring *ahead, *behind;  // miedzy kim wyjedziesz na tor
    int aheadPlace, behindPlace; double gapAhead, gapBehind;
};

struct View {
    PitOut out;
    bool finished;
    LapRec hist[HIST]; int histN;              // od najnowszego
    double sect[3]; int sectColor[3];
    double ideal, pred;                        // suma najlepszych sektorow; przewidywany czas okrazenia
    double wearLap[4];                         // zuzycie opony na okrazenie [%]
    StandRow stand[STAND_MAX]; int standN;
    Strategy st;
    int place, cars, classPlace, classCars;
    bool race, hasDelta;
    double delta, last, best;
    double timeLeft;             // <0 = brak limitu czasu
    int lap, maxLaps;            // maxLaps 0 = brak limitu okrazen
    double fuel, fuelLap, fuelLaps, fuelNeed;  // Need: ile brakuje do mety (<0 = zapas)
    double ve, veLap, veLaps, veNeed;          // w procentach
    bool hasVe, canFinishCalc;
    double lapsToGo;
    RelRow rel[REL_SIDE * 2 + 1];
    bool blue, yellow, fcy; int penalties;
    double trackTemp, wet; double limits, limitsMax;
};

// Ktore wiersze klasyfikacji pokazac. own: ile osob z klasy gracza (0 = samo dobierz), others: ile z kazdej innej (0 = bez innych klas).
// Gracz jest zawsze; przy 6 i wiecej zostaje czolowa trojka, przy 4-5 sam lider, a przy mniejszej liczbie tylko najblizsi sasiedzi.
inline int standPick(const View& v, int own, int others, int (&out)[STAND_MAX]) {
    int classes = 0, n = 0; bool any = false;
    for (int i = 0; i < v.standN; i++) { classes += v.stand[i].header; any |= v.stand[i].player; }
    if (own <= 0) own = classes > 1 ? 9 : OWN_MAX;
    if (!any && others < 1) others = 1;  // gdy nikogo nie prowadzimy, tabela nie moze byc pusta
    for (int h = 0; h < v.standN;) {
        int end = h + 1, me = -1;
        for (; end < v.standN && !v.stand[end].header; end++) if (v.stand[end].player) me = end - h - 1;
        const int have = end - h - 1, room = std::min(have, me >= 0 ? own : others);
        const int top = me < 0 ? room : room >= 6 ? 3 : room >= 4 ? 1 : 0, win = room - top;
        const int from = me < 0 ? have : std::max(top, std::min(me - win / 2, have - win));
        if (room > 0) out[n++] = h;
        for (int i = 0; room > 0 && i < have; i++) if (i < top || (i >= from && i < from + win)) out[n++] = h + 1 + i;
        h = end;
    }
    return n;
}

class Logic {
public:
    // Zwraca false, gdy w danych nie ma auta gracza.
    bool update(const Snapshot& s, View& v) {
        const LMUVehicleScoring* p = nullptr;
        for (int i = 0; i < s.count; i++) if (s.veh[i].mIsPlayer) { p = &s.veh[i]; break; }
        if (!p) return false;
        track(s, *p);

        std::memset(&v, 0, sizeof v);
        const auto& in = s.info;
        const auto& t = s.tele;
        v.race = in.mSession >= 10;
        v.place = p->mPlace;
        v.cars = s.count;
        for (int i = 0; i < s.count; i++)
            if (!std::strncmp(s.veh[i].mVehicleClass, p->mVehicleClass, 32)) {
                v.classCars++;
                if (s.veh[i].mPlace < p->mPlace) v.classPlace++;
            }
        v.classPlace++;
        v.last = p->mLastLapTime;
        v.best = p->mBestLapTime;
        v.hasDelta = hasDelta_;
        v.delta = delta_;
        v.timeLeft = in.mEndET > 1 ? std::fmax(0, in.mEndET - in.mCurrentET) : -1;
        v.maxLaps = in.mMaxLaps > 0 && in.mMaxLaps < 10000 ? in.mMaxLaps : 0;
        v.lap = p->mTotalLaps + 1;

        v.lapsToGo = v.race ? lapsToGo(s, *p, v) : 0;
        v.canFinishCalc = v.race && (v.timeLeft >= 0 || v.maxLaps);
        v.fuel = okNum(t.mFuel) ? t.mFuel : 0;
        v.fuelLap = fuelAvg_.get();
        v.fuelLaps = v.fuelLap > 0 ? v.fuel / v.fuelLap : 0;
        v.fuelNeed = v.lapsToGo * v.fuelLap - v.fuel;
        v.hasVe = t.mVirtualEnergy > 0 || veAvg_.n;
        v.ve = okNum(t.mVirtualEnergy) ? t.mVirtualEnergy * 100 : 0;
        v.veLap = veAvg_.get();
        v.veLaps = v.veLap > 0 ? v.ve / v.veLap : 0;
        v.veNeed = v.lapsToGo * v.veLap - v.ve;

        relative(s, *p, v);
        standings(s, *p, v);
        sectors(s, *p, v);
        std::memcpy(v.hist, hist_, sizeof hist_);
        v.histN = histN_;
        v.pred = hasDelta_ ? buf_[!cur_].time + delta_ : 0;
        for (int i = 0; i < 4; i++) v.wearLap[i] = wear_[i].get();
        strategy(s, *p, v);
        watchPits(s);
        if (v.race && s.info.mGamePhase >= 5 && !p->mFinishStatus && !p->mInPits && !p->mInGarageStall) pitOut(s, *p, v);
        v.finished = p->mFinishStatus == 1;

        v.blue = p->mFlag == 6;
        for (int i = 0; i < 3; i++) if (in.mSectorFlag[i] == 1) v.yellow = true;
        v.fcy = in.mGamePhase == 6;
        v.penalties = p->mNumPenalties;
        v.trackTemp = in.mTrackTemp;
        v.wet = clampd(in.mAvgPathWetness, 0, 1) * 100;
        if (in.mTrackLimitsStepsPerPoint) {
            v.limits = (double)t.mTrackLimitsSteps / in.mTrackLimitsStepsPerPoint;
            v.limitsMax = (double)in.mTrackLimitsStepsPerPenalty / in.mTrackLimitsStepsPerPoint;
        }
        return true;
    }

    void setRatio(double r) { ratioSet_ = r; }        // 0 = nieznane
    void setPitTime(double t) { pitTime_ = t; }       // postoj na stanowisku wedlug gry [s], 0 = nieznany
    void setMaxSaving(double f) { maxSave_ = f; }     // np. 0.08 = najwyzej 8%

    // Szybka probka telemetrii (ok. 20x/s): uczy sie punktow hamowania i mowi, kiedy puscic gaz.
    // `dist` to pozycja na okrazeniu, `et` czas gry, fuel w litrach, ve w procentach.
    Cue sample(double et, double dist, double len, double speed, double thr, double brk, double fuel, double ve, bool quiet) {
        const double dt = et - sampleEt_;
        sampleEt_ = et;
        if (!(dt > 0) || dt > 0.5 || !(len > 0) || quiet) { if (quiet || dt > 0.5 || dt < 0) flat_ = 0; return dt == 0 ? cue_ : cue_ = Cue{}; }
        if (thr > 0.9) {
            if (coast_ > 0.5) flat_ = 0;  // po odpuszczeniu wrocil na gaz: to nie bylo dohamowanie
            if (flat_ <= 0) { segFuel_ = fuel; segVe_ = ve; }
            flat_ += speed * dt;
            coast_ = 0; segOpen_ = true;
        } else {
            if (segOpen_ && flat_ >= MIN_FLAT) {  // koniec jazdy z pelnym gazem: zuzycie na metr
                ema(rateF_, (segFuel_ - fuel) / flat_);
                ema(rateV_, (segVe_ - ve) / flat_);
            }
            segOpen_ = false;
            coast_ += dt;
        }
        const bool braking = brk > 0.1;
        if (braking && !braking_ && flat_ >= MIN_FLAT && speed > 30) addZone(dist, flat_, len);
        if (braking) flat_ = 0;
        braking_ = braking;

        cue_ = Cue{};
        if (liftM_ <= 0 || braking) return cue_;
        for (int i = 0; i < zones_; i++) {
            double gap = zone_[i].d - dist;
            if (gap < -len / 2) gap += len;
            const double lift = liftFor(zone_[i]);
            if (gap <= 0 || gap > lift + std::fmax(100, speed * 2.5)) continue;
            if (gap <= lift) cue_ = {thr < 0.15 ? CUE_COAST : CUE_LIFT, 0};
            else if (cue_.state == CUE_NONE) cue_ = {CUE_SOON, (int)((gap - lift + 9) / 10) * 10};
            if (gap <= lift) break;
        }
        return cue_;
    }

private:
    // --- lift & coast ---
    static constexpr double MIN_FLAT = 250;  // hamowania po krotszej prostej pomijamy
    static constexpr double RESERVE = 0.2;   // zapas w okrazeniach
    static constexpr int MAX_ZONES = 24;
    struct Zone { double d, flat; int missed; };
    Zone zone_[MAX_ZONES];
    int zones_ = 0;
    double sampleEt_ = 0, flat_ = 0, coast_ = 0, segFuel_ = 0, segVe_ = 0, rateF_ = 0, rateV_ = 0;
    bool segOpen_ = false, braking_ = false;
    Cue cue_{};
    double ratioSet_ = 0, maxSave_ = 0.08, liftM_ = 0, save_ = 0;
    double lastF_ = 0, lastV_ = 0;            // zuzycie na ostatnim pelnym okrazeniu (0 = okrazenie niepelne)
    bool replan_ = true, wasPit_ = false;
    Average5 natF_, natV_;                    // zuzycie na okrazeniach BEZ zalecanego liftowania

    static void ema(double& a, double x) { if (x > 0) a = a > 0 ? a * 0.8 + x * 0.2 : x; }
    double liftFor(const Zone& z) const { return std::fmin(liftM_, z.flat * 0.4); }
    void addZone(double d, double flat, double len) {
        for (int i = 0; i < zones_; i++) {
            double diff = d - zone_[i].d;
            diff -= len * std::floor(diff / len + 0.5);
            if (std::fabs(diff) > 120) continue;
            zone_[i].d += diff * 0.3;
            zone_[i].flat = zone_[i].flat * 0.7 + flat * 0.3;
            zone_[i].missed = 0;
            return;
        }
        if (zones_ < MAX_ZONES) zone_[zones_++] = {d, flat, 0};
    }
    void lapZones() {  // hamowania, ktorych nie bylo od 3 okrazen, znikaja (np. jednorazowe zdarzenie)
        int n = 0;
        for (int i = 0; i < zones_; i++) if (zone_[i].missed++ < 3) zone_[n++] = zone_[i];
        zones_ = n;
    }
    void resetLift() { liftM_ = save_ = 0; replan_ = true; }

    // --- strategia ---
    struct Load { double fuel, ve, f, e, fullFuel; };  // stan, zuzycie na okrazenie, pelny bak po postoju
    struct Plan { int stops, pitIn; double after; };
    static Plan simulate(const Load& l, double laps, double toLine, bool pitNow) {
        const double range = std::fmin(l.f > 0 ? l.fuel / l.f : 1e9, l.e > 0 ? l.ve / l.e : 1e9) - RESERVE;
        const double full = std::fmin(l.f > 0 ? l.fullFuel / l.f : 1e9, l.e > 0 ? 100 / l.e : 1e9) - RESERVE;
        if (!pitNow && range >= laps - 1e-6) return {0, 0, 0};
        const double wait = pitNow ? 0 : std::fmax(0, std::floor(range - toLine + 1e-6));
        const double after = std::fmax(0, laps - toLine - wait), stint = std::fmax(1, std::floor(full + 1e-6));
        return {(int)std::ceil(after / stint - 1e-6), (int)wait, std::fmin(after, stint)};
    }

    void strategy(const Snapshot& s, const LMUVehicleScoring& p, View& v) {
        Strategy& st = v.st;
        const double f = natF_.get(), e = v.hasVe ? natV_.get() : 0;
        const bool inPit = p.mInPits || p.mInGarageStall;
        if (wasPit_ != inPit) resetLift();
        wasPit_ = inPit;
        if (!v.canFinishCalc || !(f > 0) || (v.hasVe && !(e > 0)) || v.lapsToGo <= 0) { liftM_ = save_ = 0; return; }
        st.ok = true;
        const double tank = s.tele.mFuelCapacity > 1 ? s.tele.mFuelCapacity : std::fmax(v.fuel, 100);
        st.ratioKnown = e > 0 && ratioSet_ > 0;
        // Bez ustawienia gracza: tyle, zeby paliwo i energia skonczyly sie razem.
        st.ratio = e > 0 ? (st.ratioKnown ? ratioSet_ : std::ceil(f / e * 100 - 1e-6) / 100) : 0;
        const double fullFuel = e > 0 ? std::fmin(tank, 100 * st.ratio) : tank;
        const bool pitNow = inPit || (p.mPitState >= 1 && p.mPitState <= 3);
        const double fp = frac(s, p), toLine = inPit && fp < 0.5 ? 0 : 1 - fp;
        // Zuzycie w obrebie okrazenia jest nierowne, wiec plan opieramy na stanie z linii mety
        // i sredniej - inaczej liczba postojow migalaby na kazdej dlugiej prostej.
        const double fuelNow = lapOk_ ? fuel0_ - f * (1 - save_) * fp : v.fuel;
        const double veNow = lapOk_ ? ve0_ - e * (1 - save_) * fp : v.ve;
        const auto run = [&](double save) {
            return simulate({fuelNow, veNow, f * (1 - save), e * (1 - save), fullFuel}, v.lapsToGo, toLine, pitNow);
        };

        // Plan oszczedzania zmieniamy tylko na linii mety i po boksie, zeby cel nie skakal w trakcie okrazenia.
        if (replan_ && !inPit) {
            replan_ = false;
            const int base = run(0).stops;
            double lo = 0, hi = maxSave_;
            // Oplaca sie tylko, gdy oszczedzanie skresla caly postoj, a do mety nie jest bardzo daleko.
            if (base >= 1 && base <= 3 && !pitNow && run(hi).stops < base) {
                for (int i = 0; i < 20; i++) { const double m = (lo + hi) / 2; (run(m).stops < base ? hi : lo) = m; }
                save_ = hi;
                const bool byVe = e > 0 && veNow / e <= fuelNow / f;
                const double use = byVe ? e : f, last = byVe ? lastV_ : lastF_, rate = byVe ? rateV_ : rateF_;
                if (rate > 0 && zones_) {
                    // Pierwszy raz: z rachunku. Potem korekta wedlug tego, co wyszlo na ostatnim okrazeniu.
                    if (liftM_ <= 0) liftM_ = use * save_ / (rate * zones_);
                    else if (last > 0) liftM_ += 0.7 * (last - use * (1 - save_)) / (rate * zones_);
                    liftM_ = clampd(liftM_, 10, 250);
                }
            } else {
                liftM_ = save_ = 0;
            }
        }
        const Plan pl = run(save_);
        st.stops = pl.stops;
        st.pitIn = pl.pitIn;
        st.lift = save_ > 0;
        st.liftVe = e > 0 && veNow / e <= fuelNow / f;
        st.target = (st.liftVe ? e : f) * (1 - save_);
        st.saving = (st.liftVe ? e : f) * save_;
        st.liftM = (int)((liftM_ + 4) / 5) * 5;

        if (pl.stops < 1) return;
        const double needFuel = std::fmin(tank, (pl.after + RESERVE) * f);
        const double left = std::fmax(0, fuelNow - (toLine + pl.pitIn) * f * (1 - save_));
        if (e > 0) {
            const double needVe = std::fmin(100, (pl.after + RESERVE) * e);
            st.ratioNeed = std::ceil(needFuel / needVe * 100 - 1e-6) / 100;
            // Za niskie ratio nadrabiamy wieksza energia, o ile jest z czego.
            st.setVe = std::fmin(100, std::ceil(std::fmax(needVe, needFuel / st.ratio) - 1e-6));
            st.setFuel = std::fmin(tank, st.setVe * st.ratio);
        } else {
            st.setFuel = std::ceil(needFuel - 1e-6);
        }
        st.addFuel = std::fmax(0, st.setFuel - (inPit ? v.fuel : left));
    }

    // --- wyjazd z boksu ---
    struct PitWatch { int id; bool in, valid; double t0, prog0, stopped; };
    PitWatch watch_[LMU_MAX_VEHICLES] = {};
    double watchEt_ = 0, lane_ = 0, stand_ = 0, pitTime_ = 0;  // srednia strata w alei i czas stania
    static double progress(const Snapshot& s, const LMUVehicleScoring& c) { return c.mTotalLaps + frac(s, c); }

    // Strata w alei = czas od wjazdu do wyjazdu, minus stanie, minus to, ile ten odcinek trwalby w tempie wyscigowym.
    void watchPits(const Snapshot& s) {
        const double et = s.info.mCurrentET, dt = et - watchEt_;
        watchEt_ = et;
        const bool cont = dt > 0 && dt < 2;
        for (int i = 0; i < s.count; i++) {
            const auto& c = s.veh[i]; PitWatch& w = watch_[i];
            const bool in = c.mInPits;
            if (w.id != c.mID || !cont || c.mInGarageStall || s.info.mSession < 10 || s.info.mGamePhase != 5) { w = {c.mID, in, false, 0, 0, 0}; continue; }
            if (in && !w.in) w = {c.mID, true, true, et, progress(s, c), 0};
            else if (in && w.valid) {
                const auto& u = c.mLocalVel;
                if (u.x * u.x + u.y * u.y + u.z * u.z < 0.25) w.stopped += dt;
            } else if (!in && w.in) {
                const double lane = et - w.t0 - w.stopped - (progress(s, c) - w.prog0) * c.mEstimatedLapTime;
                if (w.valid && w.stopped > 2 && c.mEstimatedLapTime > 0 && lane > 3 && lane < 90) {
                    lane_ = lane_ > 0 ? lane_ * 0.7 + lane * 0.3 : lane;
                    stand_ = stand_ > 0 ? stand_ * 0.7 + w.stopped * 0.3 : w.stopped;
                }
                w.in = w.valid = false;
            }
        }
    }
    void pitOut(const Snapshot& s, const LMUVehicleScoring& p, View& v) const {
        PitOut& o = v.out;
        const double est = lapAvg_.n ? lapAvg_.get() : p.mEstimatedLapTime;
        if (!(est > 0)) return;
        o.ok = true;
        o.measured = lane_ > 0;
        o.loss = (lane_ > 0 ? lane_ : 25) + (pitTime_ > 0 ? pitTime_ : stand_ > 0 ? stand_ : 35);
        const double mine = progress(s, p), after = mine - o.loss / est, fp = frac(s, p);
        const int now = v.classPlace;
        o.classPlace = now;
        o.gapAhead = o.gapBehind = 1e9;
        for (int i = 0; i < s.count; i++) {
            const auto& c = s.veh[i];
            if (&c == &p || c.mInGarageStall || c.mFinishStatus >= 2) continue;
            if (sameClass(c, p) && c.mPlace > p.mPlace && progress(s, c) > after) o.classPlace++;
            if (c.mInPits) continue;
            // W czasie postoju rywal przejedzie loss / (jego okrazenie) wiecej niz my.
            const double d = wrap(frac(s, c) - fp + o.loss / (c.mEstimatedLapTime > 0 ? c.mEstimatedLapTime : est)), g = std::fabs(d) * est;
            if (d >= 0 && g < o.gapAhead) { o.gapAhead = g; o.ahead = &c; }
            if (d < 0 && g < o.gapBehind) { o.gapBehind = g; o.behind = &c; }
        }
        o.lost = o.classPlace - now;
        if (o.ahead) o.aheadPlace = classPlace(s, *o.ahead);
        if (o.behind) o.behindPlace = classPlace(s, *o.behind);
    }

    // --- klasyfikacja ---
    static bool sameClass(const LMUVehicleScoring& a, const LMUVehicleScoring& b) { return !std::strncmp(a.mVehicleClass, b.mVehicleClass, 32); }
    static int classPlace(const Snapshot& s, const LMUVehicleScoring& c) {
        int n = 1;
        for (int i = 0; i < s.count; i++) if (sameClass(s.veh[i], c) && s.veh[i].mPlace < c.mPlace) n++;
        return n;
    }
    static void standings(const Snapshot& s, const LMUVehicleScoring& p, View& v) {
        const LMUVehicleScoring* o[LMU_MAX_VEHICLES];  // wedlug miejsca
        for (int i = 0; i < s.count; i++) {
            int k = i;
            for (; k > 0 && o[k - 1]->mPlace > s.veh[i].mPlace; k--) o[k] = o[k - 1];
            o[k] = &s.veh[i];
        }
        const LMUVehicleScoring* lead[8]; int classes = 0;
        for (int i = 0; i < s.count && classes < 8; i++) {
            bool seen = false;
            for (int k = 0; k < classes; k++) seen |= sameClass(*lead[k], *o[i]);
            if (!seen) lead[classes++] = o[i];
        }
        for (int k = 0; k < classes; k++) {
            const LMUVehicleScoring* c[LMU_MAX_VEHICLES]; int n = 0, me = -1;
            double best = 0;
            for (int i = 0; i < s.count; i++) if (sameClass(*o[i], *lead[k])) {
                if (o[i] == &p) me = n;
                if (o[i]->mBestLapTime > 0 && (best <= 0 || o[i]->mBestLapTime < best)) best = o[i]->mBestLapTime;
                c[n++] = o[i];
            }
            const int room = me >= 0 ? OWN_MAX : OTHERS_MAX;  // nasza klasa szerzej, w pozostalych czolowka; panel moze pokazac mniej
            if (v.standN + 2 > STAND_MAX) return;
            v.stand[v.standN++] = {lead[k], true, false, false, 0, n, 0, best, 0, 0};
            // Czolowa trojka zawsze, reszta to okno wokol gracza.
            const int win = room - 3;
            int from = me >= 0 && n > room ? (int)clampd(me - win / 2, 3, n - win) : 3;
            for (int i = 0; i < n && v.standN < STAND_MAX; i++) {
                if (i >= 3 && (i < from || i >= from + win)) continue;
                StandRow r{c[i], false, c[i] == &p, best > 0 && c[i]->mBestLapTime == best, i + 1, 0, 0, 0, 0, 0};
                if (v.race && c[i]->mQualification > 0) {  // miejsce startowe w klasie
                    int from = 1; bool all = true;
                    for (int j = 0; j < n; j++) { from += c[j]->mQualification < c[i]->mQualification; all &= c[j]->mQualification > 0; }
                    if (all) r.gained = from - (i + 1);
                }
                if (v.race) {
                    r.lapsDown = c[i]->mLapsBehindLeader - c[0]->mLapsBehindLeader;
                    r.gap = c[i]->mTimeBehindLeader - c[0]->mTimeBehindLeader;
                    if (i && c[i]->mLapsBehindLeader == c[i - 1]->mLapsBehindLeader) r.interval = c[i]->mTimeBehindLeader - c[i - 1]->mTimeBehindLeader;
                } else if (c[i]->mBestLapTime > 0 && c[0]->mBestLapTime > 0) {
                    r.gap = c[i]->mBestLapTime - c[0]->mBestLapTime;
                    if (i && c[i - 1]->mBestLapTime > 0) r.interval = c[i]->mBestLapTime - c[i - 1]->mBestLapTime;
                }
                v.stand[v.standN++] = r;
            }
        }
    }

    // --- sektory --- (mSector: 1 = pierwszy, 2 = drugi, 0 = trzeci; czasy S2 w grze zawieraja S1)
    double pb_[3] = {}, cb_[3] = {};
    static void lastSectors(const LMUVehicleScoring& c, double (&t)[3]) {
        t[0] = c.mLastSector1;
        t[1] = c.mLastSector1 > 0 && c.mLastSector2 > c.mLastSector1 ? c.mLastSector2 - c.mLastSector1 : 0;
        t[2] = c.mLastSector2 > 0 && c.mLastLapTime > c.mLastSector2 ? c.mLastLapTime - c.mLastSector2 : 0;
    }
    static void keepMin(double& a, double x) { if (x > 0 && (a <= 0 || x < a)) a = x; }
    void sectors(const Snapshot& s, const LMUVehicleScoring& p, View& v) {
        double t[3];
        for (int i = 0; i < s.count; i++) if (sameClass(s.veh[i], p)) {
            lastSectors(s.veh[i], t);
            for (int k = 0; k < 3; k++) keepMin(cb_[k], t[k]);
        }
        lastSectors(p, t);
        for (int k = 0; k < 3; k++) keepMin(pb_[k], t[k]);
        if (p.mSector != 1) {  // w pierwszym sektorze pokazujemy jeszcze poprzednie okrazenie
            t[0] = p.mCurSector1;
            t[1] = p.mSector == 0 && p.mCurSector2 > p.mCurSector1 && p.mCurSector1 > 0 ? p.mCurSector2 - p.mCurSector1 : 0;
            t[2] = 0;
        }
        for (int k = 0; k < 3; k++) {
            const double x = t[k] > 0 ? t[k] : 0;
            v.sect[k] = x;
            v.sectColor[k] = x <= 0 ? SEC_NONE : cb_[k] <= 0 || x <= cb_[k] + 5e-4 ? SEC_CLASS : pb_[k] <= 0 || x <= pb_[k] + 5e-4 ? SEC_BEST : SEC_SLOW;
        }
        v.ideal = pb_[0] > 0 && pb_[1] > 0 && pb_[2] > 0 ? pb_[0] + pb_[1] + pb_[2] : 0;
    }

    // --- historia okrazen i opony ---
    LapRec hist_[HIST] = {}; int histN_ = 0;
    Average5 wear_[4]; double wear0_[4] = {}; 

    // --- pomiar okrazen: zuzycie i delta ---
    struct Ref { int n = 0; double time = 0; float d[4096], t[4096]; };
    Ref buf_[2];
    int cur_ = 0;  // buf_[cur_] = biezace okrazenie, buf_[!cur_] = najlepsze
    bool init_ = false, lapOk_ = false, hasDelta_ = false;
    int laps_ = 0, id_ = 0, session_ = 0, phase_ = 0;
    double et_ = 0, lapStart_ = 0, fuel0_ = 0, ve0_ = 0, fuelPrev_ = 0, vePrev_ = 0, delta_ = 0;
    char car_[64] = {}, trk_[64] = {};
    Average5 fuelAvg_, veAvg_, lapAvg_;

    void startLap(const Snapshot& s, const LMUVehicleScoring& p, double fuel, double ve, bool ok) {
        for (int i = 0; i < 4; i++) wear0_[i] = s.tele.mWheels[i].mWear;
        lapStart_ = p.mLapStartET; fuel0_ = fuel; ve0_ = ve; lapOk_ = ok;
        buf_[cur_].n = 0;
    }

    void track(const Snapshot& s, const LMUVehicleScoring& p) {
        const auto& in = s.info;
        const double fuel = s.tele.mFuel, ve = s.tele.mVirtualEnergy * 100, et = in.mCurrentET;

        // Inne auto lub tor: wszystko od zera. Nowa sesja: srednie i najlepsze okrazenie zostaja.
        if (std::strncmp(car_, s.tele.mVehicleName, 64) || std::strncmp(trk_, in.mTrackName, 64)) {
            std::memcpy(car_, s.tele.mVehicleName, 64);
            std::memcpy(trk_, in.mTrackName, 64);
            fuelAvg_ = veAvg_ = lapAvg_ = natF_ = natV_ = Average5();
            for (auto& w : wear_) w = Average5();
            for (int k = 0; k < 3; k++) pb_[k] = cb_[k] = 0;
            zones_ = 0; rateF_ = rateV_ = 0;
            buf_[0].n = buf_[1].n = 0;
            init_ = false;
        }
        const bool fresh = !init_ || et < et_ || in.mSession != session_ || p.mID != id_ || p.mTotalLaps < laps_;
        if (fresh) {
            startLap(s, p, fuel, ve, false);
            init_ = true;
            histN_ = 0;
            resetLift();
        } else if (p.mTotalLaps > laps_) {
            const double dur = p.mLapStartET - lapStart_;
            const bool full = lapOk_ && p.mTotalLaps == laps_ + 1 && dur > 20;
            lastF_ = lastV_ = 0;
            if (dur > 20 && p.mTotalLaps == laps_ + 1) {
                for (int i = HIST - 1; i > 0; i--) hist_[i] = hist_[i - 1];
                hist_[0] = {p.mTotalLaps, dur, std::fmax(0, fuel0_ - fuel), std::fmax(0, ve0_ - ve), std::fabs(p.mLastLapTime - dur) < 1};
                if (hist_[0].ok) hist_[0].time = p.mLastLapTime;
                if (histN_ < HIST) histN_++;
            }
            replan_ = true;
            if (full) {
                lastF_ = fuel0_ - fuel; lastV_ = ve0_ - ve;
                if (liftM_ <= 0) {
                    if (lastF_ > 0.01) natF_.add(lastF_);
                    if (lastV_ > 0.01) natV_.add(lastV_);
                }
                lapZones();
                for (int i = 0; i < 4; i++) {
                    const double used = (wear0_[i] - s.tele.mWheels[i].mWear) * 100;
                    if (used < -1) wear_[i] = Average5();  // nowa opona
                    else if (used > 0) wear_[i].add(used);
                }
                if (fuel0_ - fuel > 0.01) fuelAvg_.add(fuel0_ - fuel);
                if (ve0_ - ve > 0.01) veAvg_.add(ve0_ - ve);
                lapAvg_.add(dur);
                Ref& c = buf_[cur_]; Ref& best = buf_[!cur_];
                // Tylko okrazenie uznane przez gre (czas oficjalny zgadza sie ze zmierzonym).
                if (c.n > 20 && c.d[0] < in.mLapDist * 0.05 && std::fabs(p.mLastLapTime - dur) < 1 &&
                    (!best.n || p.mLastLapTime < best.time) && c.n < 4096) {
                    c.d[c.n] = (float)in.mLapDist; c.t[c.n] = (float)p.mLastLapTime; c.n++;
                    c.time = p.mLastLapTime;
                    cur_ = !cur_;
                }
            }
            startLap(s, p, fuel, ve, true);
        } else if (phase_ < 5 && in.mGamePhase == 5) {
            startLap(s, p, fuel, ve, true);  // zielone swiatlo: pierwsze okrazenie tez liczymy
        }
        // Boksy, tankowanie i neutralizacja zafalszowalyby srednie.
        if (p.mInPits || p.mInGarageStall || in.mGamePhase == 6 || fuel > fuelPrev_ + 0.05 || ve > vePrev_ + 0.5) {
            if (!fresh) lapOk_ = false;
        }
        laps_ = p.mTotalLaps; id_ = p.mID; session_ = in.mSession; phase_ = in.mGamePhase;
        et_ = et; fuelPrev_ = fuel; vePrev_ = ve;

        // Delta: ten sam punkt toru na najlepszym okrazeniu, interpolacja liniowa.
        const double t = et - p.mLapStartET, d = p.mLapDist;
        hasDelta_ = false;
        if (t < 0 || d < 0 || (t < 5 && d > in.mLapDist * 0.5)) return;
        Ref& c = buf_[cur_];
        if (c.n < 4095 && (!c.n || d > c.d[c.n - 1])) { c.d[c.n] = (float)d; c.t[c.n] = (float)t; c.n++; }
        const Ref& r = buf_[!cur_];
        if (r.n < 2 || p.mInPits) return;
        int lo = 0, hi = r.n - 1;
        while (hi - lo > 1) { int m = (lo + hi) / 2; (r.d[m] <= d ? lo : hi) = m; }
        const double span = r.d[hi] - r.d[lo];
        delta_ = t - (r.t[lo] + (span > 0 ? (d - r.d[lo]) / span : 0) * (r.t[hi] - r.t[lo]));
        hasDelta_ = true;
    }

    static double frac(const Snapshot& s, const LMUVehicleScoring& c) {
        return s.info.mLapDist > 0 ? clampd(c.mLapDist / s.info.mLapDist, 0, 1) : 0;
    }

    // Ile okrazen (z ulamkiem) gracz ma jeszcze do przejechania w wyscigu.
    double lapsToGo(const Snapshot& s, const LMUVehicleScoring& p, const View& v) const {
        if (p.mFinishStatus) return 0;
        const double fp = frac(s, p);
        double laps = 1e9;
        if (v.maxLaps) {
            const bool preStart = s.info.mGamePhase < 5;
            laps = std::fmax(0, v.maxLaps - p.mTotalLaps - (preStart ? 0 : fp) - p.mLapsBehindLeader);
        }
        if (v.timeLeft >= 0) {
            // Wyscig konczy sie, gdy LIDER minie linie po uplywie czasu, a gracz konczy swoje okrazenie.
            const double lp = lapAvg_.n ? lapAvg_.get() : p.mEstimatedLapTime > 0 ? p.mEstimatedLapTime : 120;
            double ll = lp, fl = fp;
            for (int i = 0; i < s.count; i++) {
                const auto& c = s.veh[i];
                if (c.mPlace != 1 || &c == &p) continue;
                fl = frac(s, c);
                if (c.mFinishStatus == 1) return std::fmin(laps, 1 - fp);
                ll = c.mLastLapTime > 0 ? c.mLastLapTime : c.mEstimatedLapTime > 0 ? c.mEstimatedLapTime : lp;
            }
            const double toLine = (1 - fl) * ll;
            const double finish = toLine + std::fmax(0, std::ceil((v.timeLeft - toLine) / ll - 1e-6)) * ll;
            const double n = std::fmax(0, std::ceil((finish - (1 - fp) * lp) / lp - 1e-6));
            laps = std::fmin(laps, 1 - fp + n);
        }
        return laps < 1e8 ? laps : 0;
    }

    // Auta najblizsze NA TORZE (nie w klasyfikacji).
    static void relative(const Snapshot& s, const LMUVehicleScoring& p, View& v) {
        const double fp = frac(s, p);
        const double est = p.mEstimatedLapTime > 0 ? p.mEstimatedLapTime : 120;
        const double tp = p.mTimeIntoLap / est;
        RelRow* me = &v.rel[REL_SIDE];
        double da[REL_SIDE], db[REL_SIDE];
        for (int i = 0; i < REL_SIDE; i++) da[i] = db[i] = 2;

        for (int i = 0; i < s.count; i++) {
            const auto& c = s.veh[i];
            if (&c == &p) { *me = {true, true, c.mInPits, c.mPlace, classPlace(s, c), 0, 0, &c}; continue; }
            if (c.mInGarageStall || c.mFinishStatus >= 2) continue;
            const double fc = frac(s, c);
            const double d = wrap(fc - fp);
            // Czas liczony na podstawie tempa danego auta, przeskalowany na tempo gracza,
            // dzieki temu odstepy miedzy klasami tez maja sens. Awaryjnie: sam dystans.
            double g = d;
            if (c.mEstimatedLapTime > 0 && p.mEstimatedLapTime > 0) {
                const double gt = wrap(c.mTimeIntoLap / c.mEstimatedLapTime - tp);
                if (std::fabs(gt - d) < 0.08) g = d >= 0 ? std::fmax(gt, 0) : std::fmin(gt, 0);
            }
            RelRow row{true, false, c.mInPits, c.mPlace, classPlace(s, c), 0, g * est, &c};
            // Na pierwszym okrazeniu linia startu miesza w dystansie, a dublowania i tak nie ma.
            if (v.race && (c.mTotalLaps || p.mTotalLaps)) row.lapDiff = (int)std::floor((c.mTotalLaps + fc) - (p.mTotalLaps + fp) - d + 0.5);

            const double ad = std::fabs(d);
            double* dist = d >= 0 ? da : db;
            for (int k = 0; k < REL_SIDE; k++) {
                if (ad >= dist[k]) continue;
                for (int m = REL_SIDE - 1; m > k; m--) { dist[m] = dist[m - 1]; *slot(me, d >= 0, m) = *slot(me, d >= 0, m - 1); }
                dist[k] = ad;
                *slot(me, d >= 0, k) = row;
                break;
            }
        }
    }
    static RelRow* slot(RelRow* me, bool ahead, int k) { return ahead ? me - 1 - k : me + 1 + k; }
    static double wrap(double x) { return x - std::floor(x + 0.5); }  // do [-0.5, 0.5)
};

// Ksztalt toru zbierany z jazdy gracza: 400 punktow rozlozonych rowno po dlugosci okrazenia.
struct TrackMap {
    static constexpr int N = 400;
    char name[64] = {};
    float x[N], z[N];
    bool has[N] = {};
    int filled = 0, version = 0;
    double minX = 0, maxX = 0, minZ = 0, maxZ = 0;
    void reset(const char* track) {
        std::strncpy(name, track, 63); name[63] = 0;
        std::memset(has, 0, sizeof has);
        filled = 0; version++;
    }
    bool ready() const { return filled >= N * 97 / 100; }
    void add(double frac, double px, double pz) {
        if (!(frac >= 0 && frac < 1) || !okNum(px) || !okNum(pz)) return;
        const int i = (int)(frac * N);
        if (has[i]) return;
        has[i] = true; x[i] = (float)px; z[i] = (float)pz;
        if (!filled++) { minX = maxX = px; minZ = maxZ = pz; }
        minX = std::fmin(minX, px); maxX = std::fmax(maxX, px);
        minZ = std::fmin(minZ, pz); maxZ = std::fmax(maxZ, pz);
        version++;
    }
};

// Polozenie rywala wzgledem gracza w metrach: right > 0 = z prawej, ahead > 0 = z przodu.
// Uklad gry: os x auta wskazuje w lewo, z do tylu; wiersze mOri przeliczaja auto -> swiat.
struct RadarCar { float right, ahead; };
inline RadarCar toLocal(const LMUVect3& me, const LMUVect3 (&ori)[3], const LMUVect3& other) {
    const double dx = other.x - me.x, dy = other.y - me.y, dz = other.z - me.z;
    return {(float)-(ori[0].x * dx + ori[1].x * dy + ori[2].x * dz), (float)-(ori[0].z * dx + ori[1].z * dy + ori[2].z * dz)};
}

// 1 = auto przy lewym boku, 2 = przy prawym (bity mozna laczyc)
inline int besideOf(const RadarCar& c) {
    return std::fabs(c.ahead) < 4.8f && std::fabs(c.right) < 5.5f ? (c.right < 0 ? 1 : 2) : 0;
}
