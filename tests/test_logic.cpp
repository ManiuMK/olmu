// Test obliczen: symulacja wyscigu ze znanym zuzyciem i tempem.
#include "../src/logic.h"
#include "../src/pitmenu.h"
#include "../src/engineer.h"
#include "../src/mixer.h"
#include "../src/chat.h"
#include "../src/release.h"
#include <random>
#include <set>
#include <string>
#include <vector>
#include <cstdio>
#include <memory>
static int fails = 0;
#define NEAR(a, b, eps) do { double A = (a), B = (b); if (!(std::fabs(A - B) <= (eps))) { fails++; printf("BLAD linia %d: %s = %g, oczekiwano %g\n", __LINE__, #a, A, B); } } while (0)

constexpr double L = 5000;
struct Sim {
    std::unique_ptr<Snapshot> s{new Snapshot()};
    std::unique_ptr<Logic> lg{new Logic()};
    View v;
    int n; double lapT[4], off[4]; double fuelLap = 3, veLap = 5, fuel = 60, ve = 1.0;
    Sim(int cars) : n(cars) {
        std::memset(s.get(), 0, sizeof *s);
        s->count = cars; s->info.mLapDist = L; s->info.mSession = 10; s->info.mGamePhase = 5;
        s->info.mMaxLaps = 2147483647; s->info.mEndET = 1200;
        strcpy(s->info.mTrackName, "T"); strcpy(s->tele.mVehicleName, "C");
        for (int i = 0; i < cars; i++) { lapT[i] = 100; off[i] = 0; s->veh[i].mID = i; s->veh[i].mPlace = i + 1; strcpy(s->veh[i].mVehicleClass, "GT3"); }
        s->veh[0].mIsPlayer = true;
    }
    // stan w chwili et; auto i startuje off[i] okrazen przed graczem
    void at(double et) {
        s->info.mCurrentET = et;
        for (int i = 0; i < n; i++) {
            auto& c = s->veh[i];
            double pr = et / lapT[i] + off[i]; int laps = (int)std::floor(pr + 1e-9);
            if (laps > c.mTotalLaps) c.mLastLapTime = lapT[i];
            c.mTotalLaps = laps; c.mLapDist = std::fmax(0, pr - laps) * L; c.mEstimatedLapTime = lapT[i];
            c.mTimeIntoLap = (pr - laps) * lapT[i]; c.mLapStartET = (laps - off[i]) * lapT[i];
        }
        double pr = et / lapT[0];
        s->tele.mFuel = fuel - pr * fuelLap; s->tele.mVirtualEnergy = (float)(ve - pr * veLap / 100);
        lg->update(*s, v);
    }
};

#include <clocale>
int main() {
    setlocale(LC_ALL, "C.UTF-8");
    {   // zuzycie, zasieg i dolewka; gracz jest liderem: 1200 s / 100 s = 12 okrazen
        Sim a(1);
        for (double t = 0; t <= 350; t += 0.2) a.at(t);
        NEAR(a.v.fuelLap, 3, 0.02); NEAR(a.v.veLap, 5, 0.03);
        NEAR(a.v.lapsToGo, 8.5, 0.01);
        NEAR(a.v.fuelNeed, 8.5 * 3 - (60 - 3.5 * 3), 0.2);
        NEAR(a.v.veNeed, 8.5 * 5 - (100 - 3.5 * 5), 0.4);
        NEAR(a.v.hasDelta, 1, 0); NEAR(a.v.delta, 0, 0.01);
    }
    {   // delta: drugie okrazenie wolniejsze
        Sim a(1);
        for (double t = 0; t <= 200; t += 0.2) a.at(t);
        auto& p = a.s->veh[0];
        double start = p.mLapStartET; int laps = p.mTotalLaps;
        for (double t = 0.2; t <= 55; t += 0.2) {
            a.s->info.mCurrentET = start + t; p.mLapDist = t / 110 * L; p.mTotalLaps = laps; a.lg->update(*a.s, a.v);
        }
        NEAR(a.v.delta, 5, 0.05);  // polowa okrazenia o 10 s wolniejszego
    }
    {   // tankowanie i boksy nie psuja sredniej
        Sim a(1);
        for (double t = 0; t <= 250; t += 0.2) a.at(t);
        a.fuel += 30; a.s->veh[0].mInPits = true;
        for (double t = 250.2; t <= 270; t += 0.2) a.at(t);
        a.s->veh[0].mInPits = false;
        for (double t = 270.2; t <= 420; t += 0.2) a.at(t);
        NEAR(a.v.fuelLap, 3, 0.02);
        // nowa sesja z tym samym autem zachowuje srednia
        a.s->info.mSession = 11; a.at(1);
        NEAR(a.v.fuelLap, 3, 0.02);
        strcpy(a.s->tele.mVehicleName, "INNE"); a.at(1.2);
        NEAR(a.v.fuelLap, 0, 0);
    }
    {   // lider szybszy: 1200 s, lider 90 s -> konczy w 1260 s; gracz po 100 s mija linie w 1300 s
        Sim a(2); a.lapT[1] = 90; a.s->veh[0].mPlace = 2; a.s->veh[1].mPlace = 1;
        for (double t = 0; t <= 450; t += 0.2) a.at(t);
        NEAR(a.v.lapsToGo, 13 - 4.5, 0.01);
        NEAR(a.v.place, 2, 0); NEAR(a.v.classPlace, 2, 0);
    }
    {   // wyscig na okrazenia
        Sim a(1); a.s->info.mEndET = -1; a.s->info.mMaxLaps = 20;
        for (double t = 0; t <= 250; t += 0.2) a.at(t);
        NEAR(a.v.lapsToGo, 17.5, 0.01); NEAR(a.v.timeLeft, -1, 0);
    }
    {   // odstepy takze przez linie mety, dublowanie
        Sim a(4); a.off[1] = 0.02; a.off[2] = -0.03; a.off[3] = 1.05;
        for (double t = 0; t <= 299; t += 0.2) a.at(t);  // gracz tuz przed linia, rywal 1 juz za nia
        a.at(299);
        const RelRow* m = &a.v.rel[REL_SIDE];
        NEAR(m->player, 1, 0);
        NEAR(m[-1].place, 2, 0); NEAR(m[-1].gap, 2, 0.01); NEAR(m[-1].lapDiff, 0, 0);
        NEAR(m[-2].place, 4, 0); NEAR(m[-2].gap, 5, 0.01); NEAR(m[-2].lapDiff, 1, 0);
        NEAR(m[1].place, 3, 0); NEAR(m[1].gap, -3, 0.01); NEAR(m[1].lapDiff, 0, 0);
        NEAR(m[-3].used, 0, 0); NEAR(m[2].used, 0, 0);
    }
    {   // strategia z ratio: 20 okrazen, energia 5%/okr., paliwo 3 L/okr., start 50% / 60 L
        Sim a(1); a.ve = 0.5; a.s->info.mEndET = 1950; a.s->tele.mFuelCapacity = 90; a.lg->setRatio(0.65);
        for (double t = 0; t <= 250; t += 0.2) a.at(t);
        // po 2.5 okr.: energia 37.5% = 7.5 okr. - 0.2 zapasu -> 6 pelnych + reszta tego; zostaje 20-9=11
        const Strategy& q = a.v.st;
        NEAR(a.v.lapsToGo, 17.5, 0.01); NEAR(q.ok, 1, 0); NEAR(q.stops, 1, 0); NEAR(q.pitIn, 6, 0);
        NEAR(q.setVe, 56, 0.01); NEAR(q.setFuel, 56 * 0.65, 0.01);  // 11.2 okr. * 5%
        NEAR(q.ratioNeed, 0.6, 0.011); NEAR(q.addFuel, 56 * 0.65 - (60 - 9 * 3), 0.2); NEAR(q.lift, 0, 0);
        // za niskie ratio: wiecej energii, zeby starczylo paliwa (11.2 * 3 / 0.5 = 67.2 -> 68)
        a.lg->setRatio(0.5); a.at(250.2); NEAR(a.v.st.setVe, 68, 0.01);
        // zgloszony zjazd: liczymy postoj na koncu tego okrazenia (17 okr. po nim, limit 100%)
        a.lg->setRatio(0.65); a.s->veh[0].mPitState = 1; a.at(250.4);
        NEAR(a.v.st.pitIn, 0, 0); NEAR(a.v.st.setVe, 87, 1);
        // bez energii wirtualnej: same litry
        Sim b(1); b.ve = 0; b.veLap = 0; b.fuel = 30; b.s->info.mEndET = 1950; b.s->tele.mFuelCapacity = 75;
        for (double t = 0; t <= 250; t += 0.2) b.at(t);
        NEAR(b.v.st.stops, 1, 0); NEAR(b.v.st.pitIn, 6, 0); NEAR(b.v.st.setFuel, 34, 0.01); NEAR(b.v.st.setVe, 0, 0);
    }
    {   // lift & coast w petli: kierowca slucha paska, paliwo ma starczyc do mety bez postoju
        Sim a(1); a.veLap = 0; a.ve = 0; a.s->tele.mFuelCapacity = 90;
        auto& p = a.s->veh[0]; auto& in = a.s->info; in.mEndET = 1950;  // 20 okrazen
        // 4 proste po 1250 m, hamowanie na ostatnich 150 m; pelny gaz: 3 L na 4400 m
        const double use = 3.0 / 4400; double fuel = 58.6, pos = 0, et = 0, lapStart = 0; int laps = 0; bool sawCue = false;
        Cue cue{}; int maxStops = 0; bool lifted = false;
        for (int k = 0; laps < 20; k++) {
            const double x = std::fmod(pos, 1250), sp = 50;
            const bool brk = x >= 1100;
            const bool coast = cue.state == CUE_LIFT || cue.state == CUE_COAST;
            const double thr = brk || coast ? 0 : 1;
            sawCue |= coast;
            et += 0.05; pos += sp * 0.05;
            if (thr > 0) fuel -= use * sp * 0.05;
            if (pos >= L) { pos -= L; laps++; p.mLastLapTime = et - lapStart; lapStart = et; }
            if (k % 4 == 0) {
                in.mCurrentET = et; p.mTotalLaps = laps; p.mLapDist = pos; p.mLapStartET = lapStart; p.mEstimatedLapTime = 100; a.s->tele.mFuel = fuel;
                a.lg->update(*a.s, a.v);
                if (laps > 3) { maxStops = a.v.st.stops > maxStops ? a.v.st.stops : maxStops; lifted |= a.v.st.lift; }
            }
            cue = a.lg->sample(et, pos, L, sp, thr, brk ? 1 : 0, fuel, 0, false);
        }
        NEAR(lifted, 1, 0); NEAR(sawCue, 1, 0); NEAR(maxStops, 0, 0);
        if (!(fuel > 0 && fuel < 2.5)) { fails++; printf("BLAD: na mecie %.2f L\n", fuel); }
        else printf("lift: bez oszczedzania zabrakloby %.2f L, na mecie zostalo %.2f L\n", 60 - 58.6, fuel);
    }
    {   // paliwa jest dosc: zadnego liftowania
        Sim a(1); a.fuel = 90; a.ve = 1.0; a.veLap = 4; a.s->tele.mFuelCapacity = 90;
        for (double t = 0; t <= 450; t += 0.2) a.at(t);
        NEAR(a.v.st.lift, 0, 0); NEAR(a.v.st.stops, 0, 0);
    }
    {   // menu pitstopu z gry
        const char* j = R"([{"PMC Value":6,"currentSetting":2,"default":0,"name":"VIRTUAL ENERGY:","settings":[{"text":"0%"},{"text":"1%"},{"text":"2%"}]},
            {"PMC Value": 7, "settings": [{"text":"0.82"},{"text":"0.83"},{"text":"0,84"}], "name": "FUEL RATIO:", "currentSetting": 1}])";
        NEAR(pitmenu::fuelRatio(j, strlen(j)), 0.83, 1e-9);
        for (size_t n = 0; n < strlen(j); n++) { char* c = strndup(j, n); pitmenu::fuelRatio(c, n); free(c); }  // urwane odpowiedzi
        const char* k = R"([{"name":"FUEL:","currentSetting":0,"settings":[{"text":"30L/9 laps"}]}])";
        NEAR(pitmenu::fuelRatio(k, strlen(k)), 0, 0); NEAR(pitmenu::fuelRatio("", 0), 0, 0);
    }
    {   // klasyfikacja: 2 klasy, gracz 12. z 15 w GT3
        std::unique_ptr<Snapshot> s(new Snapshot()); std::unique_ptr<Logic> lg(new Logic()); View v;
        s->count = 20; s->info.mLapDist = L; s->info.mSession = 10;
        for (int i = 0; i < 20; i++) { auto& c = s->veh[i]; c.mID = i; c.mPlace = 20 - i; strcpy(c.mVehicleClass, c.mPlace <= 5 ? "Hyper" : "GT3"); c.mTimeBehindLeader = c.mPlace * 2; c.mIsPlayer = c.mPlace == 17; }
        lg->update(*s, v);
        NEAR(v.standN, 1 + 3 + 1 + 14, 0); NEAR(v.stand[0].header, 1, 0); NEAR(v.stand[0].count, 5, 0); NEAR(v.stand[4].count, 15, 0);
        int me = -1; for (int i = 0; i < v.standN; i++) if (v.stand[i].player) me = i;
        NEAR(v.stand[me].classPlace, 12, 0); NEAR(v.stand[me].gap, 22, 1e-9); NEAR(v.stand[me - 1].classPlace, 11, 0);
        NEAR(v.stand[5].classPlace, 1, 0); NEAR(v.stand[7].classPlace, 3, 0); NEAR(v.rel[REL_SIDE].classPlace, 12, 0);
        // Mniej kierowcow: ktore miejsca zostaja w naszej klasie (minus = inna klasa).
        const auto shown = [&](int own, int others) { int p[STAND_MAX]; const int n = standPick(v, own, others, p); std::string r; int k = 0; for (int i = 0; i < n; i++) { const StandRow& q = v.stand[p[i]]; if (q.header) { k++; r += "|"; } else r += std::to_string(q.classPlace) + (q.player ? "* " : " "); } return r; };
        const auto same = [&](const std::string& a, const char* b) { if (a != b) printf("tabela: [%s], mialo byc [%s]\n", a.c_str(), b); NEAR(a == b, 1, 0); };
        same(shown(0, 3), "|1 2 3 |1 2 3 9 10 11 12* 13 14 "); same(shown(5, 1), "|1 |1 10 11 12* 13 "); same(shown(3, 0), "|11 12* 13 "); same(shown(1, 0), "|12* ");
        same(shown(4, 2), "|1 2 |1 11 12* 13 "); same(shown(14, 0), "|1 2 3 5 6 7 8 9 10 11 12* 13 14 15 ");
        for (int i = 0; i < v.standN; i++) v.stand[i].player = false;
        same(shown(3, 0).substr(0, 3), "|1 ");  // nikogo nie prowadzimy: tabela nie jest pusta
    }
    {   // sektory
        Sim a(1); auto& p = a.s->veh[0];
        p.mLastSector1 = 30; p.mLastSector2 = 65; p.mLastLapTime = 100; p.mSector = 1; a.lg->update(*a.s, a.v);
        NEAR(a.v.sect[1], 35, 1e-9); NEAR(a.v.sect[2], 35, 1e-9); NEAR(a.v.ideal, 100, 1e-9);
        p.mSector = 0; p.mCurSector1 = 29; p.mCurSector2 = 66; a.lg->update(*a.s, a.v);
        NEAR(a.v.sect[0], 29, 1e-9); NEAR(a.v.sect[1], 37, 1e-9); NEAR(a.v.sectColor[1], SEC_SLOW, 0); NEAR(a.v.sectColor[0], SEC_CLASS, 0); NEAR(a.v.sectColor[2], SEC_NONE, 0);
    }
    {   // historia i zuzycie opon
        Sim a(1);
        for (double t = 0; t <= 350; t += 0.2) { for (auto& w : a.s->tele.mWheels) w.mWear = 1 - t / 100 * 0.02; a.at(t); }
        NEAR(a.v.histN, 3, 0); NEAR(a.v.hist[0].lap, 3, 0); NEAR(a.v.hist[0].time, 100, 0.3); NEAR(a.v.wearLap[2], 2, 0.05);
    }
    {   // mapa i radar: auto jedzie w strone +x swiata (os z auta = -x), rywal 5 m z przodu i 2 m z prawej
        TrackMap m; m.reset("T");
        for (int i = 0; i < 2000; i++) { double f = i / 2000.0; m.add(f, 100 * std::cos(f * 6.283), 50 * std::sin(f * 6.283)); }
        NEAR(m.ready(), 1, 0); NEAR(m.maxX, 100, 0.1); NEAR(m.minZ, -50, 0.1);
        // z swiata "w prawo patrzac wzdluz +x" (uklad lewoskretny, y w gore) to -z
        const LMUVect3 ori[3] = {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}};
        const RadarCar r = toLocal({10, 0, 10}, ori, {15, 0, 8});
        NEAR(r.ahead, 5, 1e-6); NEAR(r.right, 2, 1e-6);
    }
    {   // odpowiedzi REST
        const char* j = R"({"fuelInfo":{"x":[1,{"aero":9}]},"wearables":{"body":{"aero":0.125},"brakes":[0.03],"suspension":[0.0, 0.25,0.1,0]},"total": 61.5})";
        const size_t n = strlen(j);
        NEAR(pitmenu::number(j, n, -1, "wearables", "body", "aero"), 0.125, 1e-9); NEAR(pitmenu::number(j, n, -1, "total"), 61.5, 1e-9);
        NEAR(pitmenu::maxOf(j, n, -1, "wearables", "suspension"), 0.25, 1e-9); NEAR(pitmenu::number(j, n, -1, "aero"), -1, 0);
        double w[4] = {-1, -1, -1, -1}; NEAR(pitmenu::listOf(j, n, w, 4, "wearables", "suspension"), 4, 0); NEAR(w[0], 0, 0); NEAR(w[1], 0.25, 1e-9); NEAR(w[2], 0.1, 1e-9); NEAR(w[3], 0, 0); NEAR(pitmenu::listOf(j, n, w, 1, "wearables", "brakes"), 1, 0); NEAR(pitmenu::listOf(j, n, w, 4, "brak"), 0, 0);
        for (size_t k = 0; k < n; k++) { char* c = strndup(j, k); pitmenu::number(c, k, -1, "wearables", "body", "aero"); pitmenu::maxOf(c, k, -1, "wearables", "suspension"); pitmenu::listOf(c, k, w, 4, "wearables", "suspension"); free(c); }
    }
    {   // wyjazd z boksu: gracz 3. z 5 co 20 s; rywal 1 zjezdza (aleja 20 s straty + 10 s stania)
        std::unique_ptr<Snapshot> s(new Snapshot()); std::unique_ptr<Logic> lg(new Logic()); View v;
        s->count = 5; s->info.mLapDist = L; s->info.mSession = 10; s->info.mGamePhase = 5; s->info.mEndET = 5000; strcpy(s->info.mTrackName, "T");
        double pr[5]; for (int i = 0; i < 5; i++) { pr[i] = 3.5 - 0.2 * i; auto& c = s->veh[i]; c.mID = i; c.mPlace = i + 1; c.mEstimatedLapTime = 100; strcpy(c.mVehicleClass, "GT3"); c.mIsPlayer = i == 2; }
        const auto step = [&](double et) { s->info.mCurrentET = et; for (int i = 0; i < 5; i++) { auto& c = s->veh[i]; c.mTotalLaps = (int)pr[i]; c.mLapDist = (pr[i] - (int)pr[i]) * L; c.mTimeIntoLap = c.mLapDist / 50; } lg->update(*s, v); };
        double et = 100; auto& r = s->veh[0]; r.mLocalVel.z = -50;
        for (int k = 0; k < 10; k++) { et += 0.2; for (double& x : pr) x += 0.002; step(et); }
        NEAR(v.out.ok, 1, 0); NEAR(v.out.measured, 0, 0); NEAR(v.out.loss, 60, 1e-9); NEAR(v.out.classPlace, 5, 0);
        for (int k = 0; k < 250; k++) {  // 50 s w boksie, w tym 10 s stania; w tym czasie przejezdza 0.2 okrazenia
            et += 0.2; r.mInPits = true; const bool stop = k >= 100 && k < 150; r.mLocalVel.z = stop ? 0 : -16;
            for (int i = 1; i < 5; i++) pr[i] += 0.002;
            if (!stop) pr[0] += 0.001;
            step(et);
        }
        r.mInPits = false; et += 0.2; step(et);
        NEAR(v.out.measured, 1, 0); NEAR(v.out.loss, 20 + 10, 0.7);
        lg->setPitTime(5); et += 0.2; step(et);
        NEAR(v.out.loss, 25, 0.7); NEAR(v.out.classPlace - v.classPlace, 1, 0); NEAR(v.out.lost, 1, 0);  // tylko auto 20 s za nami nas minie
    }
    {   // inzynier
        View v{}; LMUVehicleTelemetry t{}; std::vector<std::wstring> said; std::vector<bool> pri; Engineer e; double now = 0;
        int beside = 0; double rain = 0; bool pit = false;
        const auto go = [&](double dt) { now += dt; EngineerIn in{v, t, rain, -1, 10, beside, true, pit, true, true}; said.clear(); pri.clear(); e.update(now, in, [&](const wchar_t* x, bool p) { said.push_back(x); pri.push_back(p); }); };
        const auto is = [&](size_t n, const wchar_t* x, int line) { if (said.size() != n || (n && said[0] != x)) { fails++; printf("BLAD linia %d: %zu komunikatow, pierwszy: %ls\n", line, said.size(), said.empty() ? L"-" : said[0].c_str()); } };
#define SAID(n, x) is(n, x, __LINE__)
        v.race = v.canFinishCalc = true; v.timeLeft = 700; v.lapsToGo = 9; v.hasVe = true; v.veLap = 5; v.fuelLap = 3; v.fuelLaps = 9; v.veLaps = 6;
        v.st.ok = true; v.st.stops = 1; v.st.pitIn = 5; v.st.setVe = 64; v.st.ratio = 0.8; v.st.ratioNeed = 0.86; v.st.ratioKnown = true; v.out.ok = true; v.out.classPlace = 8;
        go(0); SAID(0, L""); go(1); SAID(0, L"");
        beside = 1; go(0.03); SAID(0, L""); go(0.1); SAID(1, L"Auto po lewej."); NEAR(pri[0], 1, 0); go(1); SAID(0, L"");
        beside = 3; go(0.03); go(0.1); SAID(1, L"Auta po obu stronach.");
        beside = 0; go(0.03); go(0.3); SAID(0, L""); beside = 3; go(0.1); go(0.1); SAID(0, L"");  // mignelo: cisza
        beside = 2; go(0.03); go(0.8); SAID(1, L"Jeszcze po prawej."); beside = 0; go(0.03); go(0.8); SAID(1, L"Czysto.");
        v.st.pitIn = 2; go(1); SAID(3, L"Boks za dwa okrążenia."); v.st.pitIn = 3; go(1); v.st.pitIn = 2; go(1); SAID(0, L"");
        v.st.pitIn = 0; go(1); SAID(4, L"Boks na końcu tego okrążenia."); if (said.size() == 4 && said[3] != L"Po postoju pozycja 8 w klasie.") { fails++; puts("BLAD: pozycja"); }
        v.timeLeft = 599; go(1); SAID(1, L"Zostało 10 minut.");
        v.st.stops = 0; v.st.lift = true; v.st.liftM = 35; go(1); SAID(1, L"Trzeba oszczędzać. Puszczaj gaz 35 metrów wcześniej."); v.st.liftM = 40; go(1); SAID(0, L"");
        v.st.lift = false; go(1); SAID(1, L"Możesz jechać pełnym tempem.");
        v.veLaps = 1.9; go(1); SAID(1, L"Energii na mniej niż dwa okrążenia."); go(1); SAID(0, L"");
        v.blue = true; go(1); SAID(1, L"Niebieska flaga."); v.blue = false; go(1); v.blue = true; go(1); SAID(0, L"");
        rain = 0.2; go(1); SAID(1, L"Zaczyna padać."); t.mWheels[2].mFlat = true; go(1); SAID(1, L"Kapeć, lewy tył.");
        v.histN = 2; v.hist[0] = {7, 237.94, 0, 0, true}; v.best = 237.94; go(1); SAID(3, L"Najlepsze okrążenie."); if (said.size() == 3 && said[1] + said[2] != L"3,57") { fails++; puts("BLAD: czas"); }
        v.lapsToGo = 0.99; go(1); SAID(1, L"Ostatnie okrążenie."); v.finished = true; v.classPlace = 4; go(1); SAID(1, L"Meta. Pozycja 4 w klasie.");
    }
    {   // kazde zdanie, ktore inzynier moze powiedziec, ma nagranie
        FILE* f = fopen("src/voice.pak", "rb"); std::vector<char> data;
        if (f) { fseek(f, 0, SEEK_END); data.resize(ftell(f)); rewind(f); if (fread(data.data(), 1, data.size(), f) != data.size()) data.clear(); fclose(f); }
        ClipPack pack; pack.open(data.data(), data.size());
        if (!pack.count()) { fails++; puts("BLAD: brak src/voice.pak (uruchamiaj test z glownego folderu)"); }
        std::mt19937 g(7); const auto R = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(g); };
        std::set<std::wstring> said, missing; double now = 0, tail = -1; Joker joker;
        for (int run = 0; run < 400; run++) {
            joker.level = run % 4 ? 2 : 1; now += 100; Engineer e; View v{}; LMUVehicleTelemetry t{}; double rain = 0, aero = 0; v.timeLeft = 4000; v.maxLaps = run % 2 ? 40 : 0;
            for (int k = 0; k < 300; k++) {
                now += R(0.05, 4.5);
                v.fcy = R(0, 1) < .1; v.blue = R(0, 1) < .3; v.yellow = R(0, 1) < .3; v.penalties = R(0, 1) < .1; v.finished = k > 290;
                if (R(0, 1) < .3) t.mWheels[(int)R(0, 4)].mFlat = R(0, 1) < .5;
                rain = R(0, 1) < .5 ? R(0, .1) : 0; aero = R(0, 1) < .7 ? std::fmin(1, aero + R(0, .2)) : 0;
                v.race = v.canFinishCalc = true; v.hasVe = run % 3; v.veLap = v.hasVe ? 5 : 0; v.fuelLap = 3; v.veLaps = R(0, 6); v.fuelLaps = R(0, 6);
                v.lapsToGo = R(0, 9); v.timeLeft -= R(0, 30); if (R(0, 1) < .12 || !v.classPlace) v.classPlace = (int)R(1, 63); if (v.finished) v.classPlace = run % 8 + 1; v.out.ok = true; v.out.classPlace = (int)R(1, 63);
                Strategy& s = v.st; s.ok = true; s.stops = (int)R(0, 3); s.pitIn = (int)R(0, 5); s.setVe = std::ceil(R(1, 100)); s.setFuel = std::ceil(R(1, 130));
                s.ratioKnown = true; s.ratio = .4; s.ratioNeed = std::ceil(R(40, 130)) / 100; s.lift = R(0, 1) < .6; s.liftVe = v.hasVe; s.liftM = (int)R(2, 51) * 5;
                v.histN = 3; v.hist[0] = {k / 3, R(30, 600), 0, 0, true}; v.best = v.hist[0].time;
                v.limits = R(0, 1) < .2 ? v.limits + .25 : v.limits; v.lap = k / 3 + 1; if (k % 9 == 0) v.best = 60; if (run % 5 == 0) { v.hist[0].time = 100; v.best = 99; }
                EngineerIn in{v, t, rain, aero, 10, R(0, 1) < .1 ? (int)R(0, 4) : 0, true, R(0, 1) < .1, true, k > 1, &joker, R(0, 1) < .1};
                e.update(now, in, [&](const wchar_t* x, bool) { said.insert(x); if (!pack.find(x).data) missing.insert(x);
                    bool jk = false; for (const Joke& j : JOKES) jk |= !wcscmp(j.text, x);
                    if (tail == now) { fails++; puts("BLAD: cos padlo po zarcie"); } if (jk) tail = now; });
            }
        }
        if (!missing.empty()) { fails++; printf("BLAD: %zu zdan bez nagrania, np. %ls\n", missing.size(), missing.begin()->c_str()); }
        printf("glos: %u nagran, sprawdzono %zu roznych zdan\n", pack.count(), said.size());
        int jokes = 0; for (const Joke& j : JOKES) { jokes += said.count(j.text); if (!pack.find(j.text).data) { fails++; printf("BLAD: zart bez nagrania: %ls\n", j.text); } }
        for (int kd = 0; kd < J_KINDS; kd++) { int n = 0; for (const Joke& j : JOKES) n += j.kind == kd && said.count(j.text); if (!n) { fails++; printf("BLAD: sytuacja %d nigdy nie wywolala zartu\n", kd); } }
        printf("zarty: padlo %d z %d\n", jokes, JOKE_COUNT); if (jokes < JOKE_COUNT * 9 / 10) { fails++; puts("BLAD: za malo zartow"); }
        {   // bez powtorek, zaden zart przy rywalu ani przy LIFT, poziom 0 = cisza
            Joker q; std::set<std::wstring> seen; int n = 0; for (const Joke& j : JOKES) n += j.kind == J_LIMITS;
            for (int i = 0; i < n; i++) seen.insert(q.pick(J_LIMITS, i * 20));
            NEAR((int)seen.size(), n, 0); NEAR(q.pick(J_LIMITS, n * 20 - 15) == nullptr, 1, 0);
            q.level = 0; NEAR(q.pick(J_IDLE, 1e6) == nullptr, 1, 0); q.level = 2;
            for (int k = 0; k < 3; k++) {
                Engineer e; View v{}; LMUVehicleTelemetry t{}; int got = 0; double at = 2e6 + k * 1000;
                for (int i = 0; i < 3; i++) { v.blue = i == 2; EngineerIn in{v, t, 0, -1, 10, k == 1 ? 1 : 0, false, false, true, true, &q, k == 2}; e.update(at + i, in, [&](const wchar_t*, bool) { got++; }); }
                NEAR(got, k ? 1 : 2, 0);
            }
        }
        for (const wchar_t* x : {L"Nie słyszę cię, powtórz.", L"Chwila, sprawdzam.", L"Tego nie wiem.", L"Sztuczna inteligencja nie odpowiada. Mówię prosto z danych.", L"Radio działa. Słyszę cię dobrze."}) NEAR(pack.find(x).data != nullptr, 1, 0);
        // uszkodzona paczka nie moze wywrocic programu
        ClipPack bad; bad.open(data.data(), 40); bad.find(L"Czysto."); bad.open("LMU", 3); NEAR(bad.count(), 0, 0);

        // odtwarzanie: pilne wchodzi w slowo, potem wraca poprzednie; wszystko konczy sie cisza
        const auto play = [&](Mixer& m, const char* file, int alertAt) {
            std::vector<int16_t> out; int16_t b[441]; int n = 0;
            while (m.active() && n < 3000) { if (n++ == alertAt) m.play(pack.find(L"Auto po lewej."), true); m.render(b, 441); out.insert(out.end(), b, b + 441); }
            if (FILE* w = file ? fopen(file, "wb") : nullptr) {
                uint32_t h[11] = {0x46464952, (uint32_t)out.size() * 2 + 36, 0x45564157, 0x20746d66, 16, 0x10001, 22050, 44100, 0x100002, 0x61746164, (uint32_t)out.size() * 2};
                fwrite(h, 4, 11, w); fwrite(out.data(), 2, out.size(), w); fclose(w);
            }
            return out;
        };
        const char* dir = getenv("VOICE_OUT"); char path[512];
        for (int k = 0; k < 5; k++) {
            Mixer m; m.radio = k != 1; m.tone = k == 2 ? -2 : k == 3 ? 3 : 1;
            for (const wchar_t* x : {L"Boks za jedno okrążenie.", L"Ustaw energię na 64 procent.", L"Zmień fuel ratio na 0,86.", L"Po postoju pozycja 8 w klasie.", L"Najlepsze okrążenie.", L"3,", L"57", L"Trzeba oszczędzać. Puszczaj gaz 35 metrów wcześniej."}) NEAR(m.play(pack.find(x), false), 1, 0);
            snprintf(path, sizeof path, "%s/mix%d.wav", dir ? dir : "", k);
            const auto o = play(m, dir ? path : nullptr, k == 4 ? 100 : -1);
            double e = 0; int top = 0; for (int16_t x : o) { e += (double)x * x; top = std::abs(x) > top ? std::abs(x) : top; }
            const double rms = std::sqrt(e / o.size()) / 32768, secs = o.size() / 22050.0;
            if (!(secs > 12 && secs < 30 && rms > 0.03 && top < 32767)) { fails++; printf("BLAD: mix %d: %.1f s, rms %.3f, szczyt %d\n", k, secs, rms, top); }
        }
        Mixer full; Clip c = pack.find(L"Czysto."); int ok = 0; for (int i = 0; i < 40; i++) ok += full.play(c, false); NEAR(ok, 24, 0); NEAR(full.play(Clip{}, true), 0, 0);
    }
    {   // zywe AI: odpowiedz, zapytanie
        const std::string j = R"({"model":"claude-opus-5-6","id":"msg_1","type":"message","content":[{"type":"thinking","thinking":"","signature":"a\"b"},{"type":"text","text":"Tor to **ta szara cz\u0119\u015b\u0107**.\nPami\u0119taj \ud83d\ude00 \u201eproszę\u201d…"}],"stop_reason":"end_turn","usage":{"output_tokens":5}})";
        const std::string t = banter::reply(j.data(), j.size());
        if (t != "Tor to ta szara część. Pamiętaj proszę...") { fails++; printf("BLAD: AI: [%s]\n", t.c_str()); }
        for (size_t n = 0; n < j.size(); n++) { const std::string c = j.substr(0, n); banter::reply(c.c_str(), c.size()); }
        const std::string no = R"({"content":[],"stop_reason":"refusal"})"; NEAR(banter::reply(no.data(), no.size()).empty(), 1, 0);
        std::string longText; for (int i = 0; i < 40; i++) longText += "To jest zdanie. "; NEAR(banter::speakable(longText).size() <= 320, 1, 0);
        Sim a(2); for (double x = 0; x <= 250; x += 0.2) a.at(x);
        strcpy(a.s->veh[1].mDriverName, "Tajny Rywal"); strcpy(a.s->info.mTrackName, "Spa \"x\"\\"); a.s->tele.mDentSeverity[1] = 2;
        const std::string recent[] = {"Pierwszy żart."};
        const std::string b = banter::request("claude-opus-5-6", "koniec okrążenia", banter::facts(a.v, a.s->tele, a.s->info, "GT3"), recent, 1);
        const std::string h = banter::request("claude-haiku-5-5", "x", "", nullptr, 0);
        NEAR(b.find("Tajny") == std::string::npos, 1, 0); NEAR(b.find("fallbacks") != std::string::npos, 1, 0); NEAR(h.find("fallbacks") == std::string::npos, 1, 0);
        const std::string g = R"({"id":"c","choices":[{"index":0,"message":{"role":"assistant","content":"<think>hm</think>\nOpony \u017cyj\u0105, ty te\u017c."},"finish_reason":"stop"}],"usage":{"total_tokens":9}})";
        if (banter::groqReply(g.data(), g.size()) != "Opony żyją, ty też.") { fails++; printf("BLAD: Groq: [%s]\n", banter::groqReply(g.data(), g.size()).c_str()); }
        for (size_t n = 0; n < g.size(); n++) { const std::string c = g.substr(0, n); banter::groqReply(c.c_str(), c.size()); }
        const std::string cc = R"({"type":"result","subtype":"success","is_error":false,"result":"No ładnie. **Kawa** stygnie.","session_id":"x"})", ce = R"({"type":"result","is_error":true,"result":"Not logged in"})";
        if (banter::planReply(cc.data(), cc.size()) != "No ładnie. Kawa stygnie.") { fails++; printf("BLAD: plan: [%s]\n", banter::planReply(cc.data(), cc.size()).c_str()); }
        const auto sp = [&](const char* a, const char* b) { if (banter::speakable(a) != b) { fails++; printf("BLAD: liczby: %s\n", banter::speakable(a).c_str()); } };
        sp("Masz 64% i 3,07 s, P8.", "Masz sześćdziesiąt cztery procent i trzy przecinek zero siedem s, P osiem."); sp("Czas 3:57, 24h, 2026 i 0.", "Czas trzy pięćdziesiąt siedem, dwadzieścia cztery h, dwa tysiące dwadzieścia sześć i zero.");
        NEAR(banter::planReply(ce.data(), ce.size()).empty(), 1, 0); NEAR(banter::planReply("", 0).empty(), 1, 0);
        const std::string er = "error: unknown option\n"; NEAR(banter::planError(ce.data(), ce.size()) == "Not logged in", 1, 0); NEAR(banter::planError(er.data(), er.size()) == "error: unknown option ", 1, 0); NEAR(banter::planError("", 0).empty(), 1, 0);
        const std::string cut = R"({"choices":[{"message":{"content":"urwane"},"finish_reason":"length"}]})"; NEAR(banter::groqReply(cut.data(), cut.size()).empty(), 1, 0);
        if (const char* d = getenv("VOICE_OUT")) {
            char q[512]; snprintf(q, sizeof q, "%s/groq.json", d);
            if (FILE* f = fopen(q, "wb")) { const std::string x = banter::groqRequest("openai/gpt-oss-120b", "test", banter::facts(a.v, a.s->tele, a.s->info, "GT3"), recent, 1); fwrite(x.data(), 1, x.size(), f); fclose(f); }
            char p[512]; snprintf(p, sizeof p, "%s/req.json", d); if (FILE* f = fopen(p, "wb")) { fwrite(b.data(), 1, b.size(), f); fclose(f); } }
    }
    {   // rozmowa: dane dla AI, pamiec i odpowiedzi bez AI
        Sim a(4); a.off[1] = 0.02; a.off[2] = -0.03; a.off[3] = 0.4; for (double t = 0; t <= 250; t += 0.2) { for (auto& w : a.s->tele.mWheels) { w.mWear = 0.8; w.mTireCarcassTemperature = 358; w.mPressure = 180; } a.s->tele.mWheels[2].mWear = 0.61; a.at(t); }
        strcpy(a.s->veh[1].mVehicleName, "Zespol 2026 #83:WEC"); strcpy(a.s->veh[1].mDriverName, "Tajny Rywal"); a.s->tele.mEngineRPM = 6000; a.lg->update(*a.s, a.v);
        const chat::Extra x{47, 0.07, 0, {0, 10, 30, 80, 20}, true};
        const std::string f = chat::facts(a.v, a.s->tele, a.s->info, "GT3", x);
        NEAR(f.find("Tajny") == std::string::npos, 1, 0); NEAR(f.find("numer 83") != std::string::npos, 1, 0); NEAR(f.find("lewy tył: 85 st. (w normie), 61%") != std::string::npos, 1, 0);
        if (getenv("SHOW")) puts(f.c_str());
        const chat::Turn h[] = {{"Jak opony?", "Dobrze."}};
        const std::string g = chat::groq("openai/gpt-oss-120b", h, 1, f, "A \"paliwo\"?"), c = chat::claude("claude-opus-5-6", h, 1, f, "A paliwo?");
        if (const char* d = getenv("VOICE_OUT")) for (int k = 0; k < 2; k++) { char p[512]; snprintf(p, sizeof p, "%s/chat%d.json", d, k); if (FILE* o = fopen(p, "wb")) { fwrite((k ? c : g).data(), 1, (k ? c : g).size(), o); fclose(o); } }
        const auto say = [&](const char* q, const char* want) { const std::string r = chat::local(q, a.v, a.s->tele, a.s->info, x); if (r.find(want) == std::string::npos) { fails++; printf("BLAD: [%s] -> [%s], oczekiwano [%s]\n", q, r.c_str(), want); } };
        say("Jak wyglądają opony?", "lewa tylna, zostało sześćdziesiąt jeden procent"); say("Ile mam paliwa i na ile okrążeń starczy?", "wystarczy na"); say("Kto jest za mną i jaką mam przewagę?", "trzy przecinek zero sekundy z tyłu");
        say("A kto przede mną?", "dwa przecinek zero sekundy z przodu"); say("Kiedy zjeżdżamy do boksu.", "bez postoju"); say("Czy będzie padać?", "osiemdziesiąt procent"); say("Jaką mam pozycję w klasie?", "Pozycja jeden w klasie, aut jest cztery");
        say("Mam uszkodzony samochód czy wszystko w porządku.", "siedem procent uszkodzeń"); say("Ile zostało do końca?", "Zostało piętnaście minut"); NEAR(chat::local("Opowiedz dowcip", a.v, a.s->tele, a.s->info, x).empty(), 1, 0);
    }
    {   // hamulce: gra podaje kelwiny, pokazujemy i wysylamy do AI stopnie Celsjusza
        static LMUVehicleTelemetry t{}; static LMUScoringInfo in{}; static View v{};
        for (auto& w : t.mWheels) { w.mBrakeTemp = 800; w.mTireCarcassTemperature = 360; w.mWear = 1; }
        NEAR(brakeC(t.mWheels[0]), 526.85, 1e-9);
        const std::string f = chat::facts(v, t, in, "Hyper", {}); NEAR(f.find("527 st.") != std::string::npos, 1, 0); NEAR(f.find("800 st.") == std::string::npos, 1, 0);
    }
    {   // opony: optimum w kelwinach albo stopniach, a bez niego typowe dla mieszanki
        LMUWheel w{}; w.mOptimalTemp = 363.15f; NEAR(tyreOpt(w), 90, 1e-3); w.mOptimalTemp = 95; NEAR(tyreOpt(w), 95, 1e-9);
        const double typ[] = {80, 90, 100, 50, 85}; w.mOptimalTemp = 0; for (int i = 0; i < 5; i++) { w.mCompoundType = (uint8_t)i; NEAR(tyreOpt(w), typ[i], 0); }
        static LMUVehicleTelemetry t{}; static LMUScoringInfo in{}; static View v{};
        for (auto& q : t.mWheels) { q.mTireCarcassTemperature = 80 + 273.15; q.mOptimalTemp = 363.15f; q.mWear = 1; q.mBrakeTemp = 700; for (double& x : q.mTemperature) x = 60 + 273.15; }
        NEAR(tyreC(t.mWheels[0]), 80, 1e-9);  // bez warstwy wewnetrznej zostaje karkas
        w.mTireCarcassTemperature = 76 + 273.15; for (int i = 0; i < 3; i++) { w.mTemperature[i] = 70 + i + 273.15; w.mTireInnerLayerTemperature[i] = 75 + 273.15; }
        NEAR(surfaceC(w), 71, 1e-9); NEAR(innerC(w), 75, 1e-9); NEAR(tyreC(w), 73, 1e-9);
        const std::string f = chat::facts(v, t, in, "Hyper", {}); NEAR(f.find("80 st. (w normie)") != std::string::npos, 1, 0); NEAR(f.find("za zimna") == std::string::npos, 1, 0);
        NEAR(chat::local("jakie mam opony", v, t, in, {}).find("w normie") != std::string::npos, 1, 0);
    }
    {   // stan silnika
        LMUVehicleTelemetry t{}; EngineWatch e; t.mEngineMaxRPM = 8000; t.mGear = 4;
        double et = 0; const auto run = [&](double secs) { int r = 0; for (const double end = et + secs; et < end; et += 0.05) { t.mElapsedTime = et; r = e.update(t); } return r; };
        NEAR(run(1), ENG_OFF, 0);
        t.mEngineRPM = 6000; t.mUnfilteredThrottle = t.mFilteredThrottle = 1; t.mEngineTorque = 400; NEAR(run(1), ENG_OK, 0);
        t.mOverheating = true; NEAR(run(1), ENG_HOT, 0); t.mOverheating = false;
        t.mEngineTorque = 0; NEAR(run(1), ENG_OK, 0); t.mEngineRPM = 7900; NEAR(run(0.3), ENG_OK, 0); t.mEngineRPM = 6000; NEAR(run(1), ENG_DEAD, 0);  // 1,5 s razem, limiter nie zeruje
        t.mUnfilteredThrottle = 0; NEAR(run(1), ENG_DEAD, 0);                                                    // puszczenie gazu niczego nie naprawia
        t.mUnfilteredThrottle = 1; t.mEngineTorque = 300; NEAR(run(0.2), ENG_OK, 0);
        for (int i = 0; i < 40; i++) { t.mEngineTorque = 0; NEAR(run(0.1), ENG_OK, 0); t.mEngineTorque = 300; NEAR(run(0.5), ENG_OK, 0); }  // zmiany biegow
        t.mEngineTorque = 0; t.mSpeedLimiterActive = true; NEAR(run(4), ENG_OK, 0); t.mSpeedLimiterActive = false;  // limiter w boksie
        t.mTCActive = true; NEAR(run(4), ENG_OK, 0); t.mTCActive = false; t.mUnfilteredClutch = 1; NEAR(run(4), ENG_OK, 0);
        t.mEngineRPM = 0; NEAR(run(0.2), ENG_OFF, 0);
    }
    {   // dluga odpowiedz w kawalkach: nic nie ginie, pierwszy kawalek to cale zdanie
        const std::string t = "Tak. W deszczu hamuj wcześniej i skręcaj łagodniej niż zwykle. Szukaj szorstkiego asfaltu poza suchą linią! A tarki omijaj";
        const auto p = chat::pieces(t); std::string all;
        for (const auto& x : p) all += (all.empty() ? "" : " ") + x;
        NEAR(p.size(), 3, 0); NEAR(all == t, 1, 0); NEAR(p[0].back() == '.', 1, 0); NEAR(chat::pieces("").size(), 0, 0); NEAR(chat::pieces("Krótko.").size(), 1, 0);
        const std::string j = R"({"is_error":false,"result":")" + std::string(500, 'a') + ". b\"}"; NEAR(banter::planReply(j.data(), j.size(), banter::LONG).size() > 480, 1, 0);
    }
    {   // aktualizacje
        NEAR(release::compare("1.10.0", "1.9.2"), 1, 0); NEAR(release::compare("v1.0.0", "1.0"), 0, 0); NEAR(release::compare("1.0.0", "1.0.1"), -1, 0);
        const std::string sum(64, 'a'), ok = R"({"tag_name":"v1.2.0","body":"opis {}[]","assets":[{"name":"inny.zip","browser_download_url":"https://github.com/ManiuMK/olmu/releases/download/v1.2.0/inny.zip"},{"name":"LMU-Overlay-Setup.exe","digest":"sha256:)" + sum + R"(","uploader":{"login":"x"},"browser_download_url":"https://github.com/ManiuMK/olmu/releases/download/v1.2.0/LMU-Overlay-Setup.exe"}]})";
        Release r; NEAR(release::parse(ok.data(), ok.size(), r), 1, 0); NEAR(r.version == "1.2.0" && r.sha256 == sum, 1, 0);
        std::string bad = ok; bad.replace(bad.find("https://github.com/ManiuMK/olmu/releases/download/v1.2.0/LMU"), 25, "https://github.com/Obcy12"); NEAR(release::parse(bad.data(), bad.size(), r), 0, 0);
        std::string nosum = ok; nosum.replace(nosum.find("sha256:"), 7, "md5:abc"); NEAR(release::parse(nosum.data(), nosum.size(), r), 0, 0);
        for (size_t n = 0; n < ok.size(); n++) { const std::string c = ok.substr(0, n); release::parse(c.c_str(), c.size(), r); }
    }
    puts(fails ? "TESTY: BLEDY" : "TESTY: OK");
    return fails != 0;
}
