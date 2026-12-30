// Inzynier wyscigowy: decyduje, CO i KIEDY powiedziec. Bez zaleznosci od Windows, wiec da sie to testowac.
#pragma once
#include "jokes.h"
#include "logic.h"
#include <cstdarg>
#include <cwchar>

// Dobiera zarty: ten sam nie wroci, dopoki nie skoncza sie pozostale z danej sytuacji.
class Joker {
public:
    int level = 2;  // 0 = powazny, 1 = czasem, 2 = komik
    const wchar_t* pick(JokeKind k, double now) {
        if (level <= 0 || now - last_ < (level == 1 ? 90 : 12)) return nullptr;
        if (level == 1 && next() % 3) return nullptr;
        return draw(k, now);
    }
    const wchar_t* draw(JokeKind k, double now) {  // bez pytania o poziom, np. na klawisz
        for (int round = 0; round < 2; round++) {
            int n = 0, left[JOKE_COUNT];
            for (int i = 0; i < JOKE_COUNT; i++) if (JOKES[i].kind == k && !used_[i]) left[n++] = i;
            if (n) { const int i = left[next() % n]; used_[i] = true; last_ = now; return JOKES[i].text; }
            for (int i = 0; i < JOKE_COUNT; i++) if (JOKES[i].kind == k) used_[i] = false;
        }
        return nullptr;
    }
    void seed(unsigned s) { rnd_ = s | 1; }
private:
    bool used_[JOKE_COUNT] = {};
    double last_ = -1e9;
    unsigned rnd_ = 2463534242u;
    unsigned next() { rnd_ ^= rnd_ << 13; rnd_ ^= rnd_ >> 17; rnd_ ^= rnd_ << 5; return rnd_ >> 3; }
};

struct EngineerIn {
    const View& v;
    const LMUVehicleTelemetry& t;
    double rain, aero;   // 0..1; aero < 0 = nieznane
    int session, beside; // beside: patrz besideOf()
    bool spotter, inPit, moving, green;
    Joker* joker = nullptr;   // nullptr = bez zartow
    bool busy = false;        // LIFT albo walka: teraz tylko konkrety
};

class Engineer {
public:
    // say(tekst, pilne): pilne przerywa reszte (auto przy boku).
    // Kazde zdanie musi byc na liscie w tools/make_voice.py - pilnuje tego test.
    template <class F> void update(double now, const EngineerIn& in, F say) {
        const View& v = in.v;
        const double pause = now - now_;
        now_ = now;
        if (!init_ || in.session != session_ || pause > 5) {  // nowa sesja lub dluga przerwa: zapamietaj stan, nic nie mow
            *this = Engineer();
            init_ = true; session_ = in.session; now_ = now;
            last_ = v; greenBefore_ = in.green; prevAero_ = in.aero; wet_ = in.rain > 0.03; lapSaid_ = v.histN ? v.hist[0].lap : 0;
            for (int i = 0; i < 4; i++) flat_[i] = in.t.mWheels[i].mFlat;
            return;
        }
        wchar_t b[160];
        const auto msg = [&](const wchar_t* fmt, ...) { va_list a; va_start(a, fmt); vswprintf(b, 160, fmt, a); va_end(a); say(b, false); };

        spotter(now, in, say);
        const bool calm = in.joker && !in.busy && !in.beside;  // nie zartujemy, gdy ktos jest przy boku
        const wchar_t* fun = nullptr;  // najwyzej jeden zart naraz i zawsze PO konkretach
        const auto joke = [&](JokeKind k) { if (calm && !fun) fun = in.joker->pick(k, now); };

        // --- flagi, kary, awarie ---
        if (v.fcy && !last_.fcy) { msg(L"Neutralizacja. Zwolnij."); joke(J_FCY); }
        if (!v.fcy && last_.fcy) { msg(L"Zielona flaga. Jedziemy."); joke(J_GREEN); }
        if (v.blue && !last_.blue && now - blueAt_ > 25) { blueAt_ = now; msg(L"Niebieska flaga."); joke(J_BLUE); }
        if (v.yellow && !last_.yellow && !v.fcy && now - yellowAt_ > 20) { yellowAt_ = now; msg(L"Żółta flaga."); joke(J_YELLOW); }
        if (v.penalties > last_.penalties) { msg(L"Masz karę do odbycia."); joke(J_PENALTY); }
        if (v.limits > last_.limits + 0.01 && now - limitsAt_ > 20) { limitsAt_ = now; msg(L"Limity toru."); joke(J_LIMITS); }
        if (in.green && !greenBefore_ && v.race && v.lap <= 1) joke(J_START);
        greenBefore_ = in.green;
        static const wchar_t* const WHEEL[] = {L"lewy przód", L"prawy przód", L"lewy tył", L"prawy tył"};
        for (int i = 0; i < 4; i++) {
            const bool f = in.t.mWheels[i].mFlat;
            if (f && !flat_[i]) { msg(L"Kapeć, %ls.", WHEEL[i]); joke(J_FLAT); }
            flat_[i] = f;
        }
        if (in.aero >= 0) {
            if (prevAero_ >= 0 && in.aero > prevAero_ + 0.04) { msg(L"Uszkodzona aerodynamika, %d procent.", (int)clampd(std::ceil(in.aero * 20 - 1e-6), 1, 20) * 5); joke(J_AERO); prevAero_ = in.aero; }
            if (prevAero_ < 0 || in.aero < prevAero_) prevAero_ = in.aero;  // po naprawie liczymy od nowa
        }
        if (!wet_ && in.rain > 0.03) { wet_ = true; msg(L"Zaczyna padać."); joke(J_RAIN); }
        if (wet_ && in.rain < 0.005) { wet_ = false; msg(L"Przestało padać."); joke(J_DRY); }

        if (v.finished && !last_.finished) { msg(L"Meta. Pozycja %d w klasie.", v.classPlace); 
            // Na mecie zart jest zawsze, nawet jesli przed chwila byl inny.
            const JokeKind k = v.classPlace == 1 ? J_WIN : v.classPlace <= 3 ? J_PODIUM : J_FINISH;
            if (in.joker && in.joker->level > 0) fun = in.joker->draw(k, now);
        }
        if (!v.finished) {
            lap(now, v, msg, joke);
            strategy(in, msg, joke);
            if (in.green) { time(v, msg, joke); position(now, in, joke); }
        }
        last_ = v;
        if (fun) say(fun, false);
    }

private:
    bool init_ = false, wet_ = false, flat_[4] = {}, lifting_ = false;
    int session_ = 0, lapSaid_ = 0, pitSaid_ = 99, liftM_ = 0, lowSaid_ = 9;
    double now_ = 0, prevAero_ = -1, blueAt_ = -99, yellowAt_ = -99, limitsAt_ = -99, placeAt_ = 0, movedAt_ = -99;
    bool greenBefore_ = true;
    int place_ = 0, placeCand_ = 0, idleLaps_ = 0;
    View last_{};
    int side_ = 0, cand_ = 0; double candAt_ = 0;

    template <class F> void spotter(double now, const EngineerIn& in, F& say) {
        if (!in.spotter || in.inPit || !in.moving || !in.green) { side_ = cand_ = 0; return; }
        if (in.beside != cand_) { cand_ = in.beside; candAt_ = now; }
        // Pojawienie sie auta mowimy od razu, "czysto" dopiero gdy naprawde odjechalo.
        const bool more = (cand_ & ~side_) != 0;
        if (cand_ == side_ || now - candAt_ < (more ? 0.08 : 0.7)) return;
        static const wchar_t* const S[] = {L"Czysto.", L"Auto po lewej.", L"Auto po prawej.", L"Auta po obu stronach."};
        static const wchar_t* const LEFT[] = {L"", L"Jeszcze po lewej.", L"Jeszcze po prawej."};
        say(!more && cand_ ? LEFT[cand_] : S[cand_], true);
        side_ = cand_;
    }

    static bool few(int n) { return n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14); }  // 2 litry, 5 litrow, 22 litry

    template <class M, class Jk> void lap(double, const View& v, M& msg, Jk& joke) {
        if (!v.histN || v.hist[0].lap == lapSaid_) return;
        lapSaid_ = v.hist[0].lap;
        const LapRec& h = v.hist[0];
        if (v.histN > 1 && h.ok && v.best > 0 && h.time <= v.best + 5e-4) {
            const int sec = (int)h.time, m = sec / 60, s = sec % 60;  // dziesiate sa na ekranie
            msg(L"Najlepsze okrążenie.");
            msg(L"%d,", m); msg(L"%02d", s);  // osobno: tyle nagran wystarczy na kazdy czas
            joke(J_BEST);
            idleLaps_ = 0;
        } else if (h.ok && v.best > 0 && h.time > v.best * 1.03 && !v.fcy && v.wet < 5 && v.histN > 2) {
            joke(J_SLOW);
            idleLaps_ = 0;
        } else if (++idleLaps_ >= 3) {
            joke(J_IDLE);
            idleLaps_ = 0;
        }
    }

    template <class M, class Jk> void strategy(const EngineerIn& in, M& msg, Jk& joke) {
        const View& v = in.v; const Strategy& st = v.st;
        if (in.inPit) { pitSaid_ = 99; lifting_ = false; lowSaid_ = 9; return; }
        if (st.ok) {
            if (!st.stops) pitSaid_ = 99;
            else if (st.pitIn <= 2 && st.pitIn < pitSaid_) {
                pitSaid_ = st.pitIn;
                if (st.pitIn == 2) msg(L"Boks za dwa okrążenia.");
                else if (st.pitIn == 1) msg(L"Boks za jedno okrążenie.");
                else msg(L"Boks na końcu tego okrążenia.");
                if (v.hasVe) msg(L"Ustaw energię na %d procent.", (int)(st.setVe + 0.5));
                else { const int l = (int)(st.setFuel + 0.5); msg(L"Ustaw paliwo na %d %ls.", l, l == 1 ? L"litr" : few(l) ? L"litry" : L"litrów"); }
                if (v.hasVe && st.ratioKnown && st.ratioNeed > st.ratio + 0.001) { const int q = (int)(st.ratioNeed * 100 + 0.5); msg(L"Zmień fuel ratio na %d,%02d.", q / 100, q % 100); }
                if (st.pitIn <= 1 && v.out.ok) msg(L"Po postoju pozycja %d w klasie.", v.out.classPlace);
                if (st.pitIn == 1) joke(J_PIT);
            }
            if (st.lift && !lifting_) {
                if (st.liftM > 0) msg(L"Trzeba oszczędzać. Puszczaj gaz %d metrów wcześniej.", st.liftM);
                else msg(L"Trzeba oszczędzać.");
                joke(J_LIFT);
                liftM_ = st.liftM;
            } else if (st.lift && std::abs(st.liftM - liftM_) >= 15) {
                msg(L"Teraz lift %d metrów wcześniej.", st.liftM);
                liftM_ = st.liftM;
            } else if (!st.lift && lifting_) { msg(L"Możesz jechać pełnym tempem."); joke(J_PUSH); }
            lifting_ = st.lift;
        }
        // Malo paliwa lub energii: raz przy dwoch okrazeniach i raz przy jednym, o ile nie starczy do mety.
        const bool byVe = v.hasVe && v.veLap > 0 && (v.fuelLap <= 0 || v.veLaps < v.fuelLaps);
        const double left = byVe ? v.veLaps : v.fuelLaps;
        if ((byVe ? v.veLap : v.fuelLap) <= 0) return;
        const int step = left < 1 ? 1 : left < 2 ? 2 : 9;
        if (step == 9) lowSaid_ = 9;
        else if (step < lowSaid_ && (!v.canFinishCalc || left < v.lapsToGo)) {
            lowSaid_ = step;
            msg(step == 1 ? L"%ls na mniej niż jedno okrążenie!" : L"%ls na mniej niż dwa okrążenia.", byVe ? L"Energii" : L"Paliwa");
            joke(J_LOW);
        }
    }

    // Zmiana miejsca w klasie liczy sie dopiero, gdy utrzyma sie 5 s - tabela lubi migac.
    template <class Jk> void position(double now, const EngineerIn& in, Jk& joke) {
        const int p = in.v.classPlace;
        if (!in.v.race || in.inPit || in.v.lap < 2 || !place_) { place_ = placeCand_ = p; placeAt_ = now; return; }
        if (p != placeCand_) { placeCand_ = p; placeAt_ = now; }
        if (p == place_ || now - placeAt_ < 5) return;
        if (now - movedAt_ > 40) { movedAt_ = now; joke(p < place_ ? J_GAIN : J_LOSE); }
        place_ = p;
    }

    template <class M, class Jk> void time(const View& v, M& msg, Jk& joke) {
        if (v.timeLeft >= 0 && last_.timeLeft >= 0)
            for (int m : {60, 30, 10, 5})
                if (last_.timeLeft > m * 60 && v.timeLeft <= m * 60) msg(m == 60 ? L"Została godzina." : L"Zostało %d minut.", m);
        if (v.race && v.lapsToGo > 0 && v.lapsToGo <= 1 && last_.lapsToGo > 1) { msg(L"Ostatnie okrążenie."); joke(J_LAST); }
        else if (v.race && v.maxLaps && std::ceil(v.lapsToGo) == 5 && std::ceil(last_.lapsToGo) == 6) msg(L"Zostało 5 okrążeń.");
    }
};
