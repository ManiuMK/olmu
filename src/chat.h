// Rozmowa z inzynierem: pelny obraz sytuacji dla AI, pamiec rozmowy i odpowiedzi awaryjne bez AI. Bez zaleznosci od Windows.
#pragma once
#include <vector>
#include "banter.h"

namespace chat {
using banter::add;

struct Extra { double pitTime, aero, susp, rain[5]; bool forecast; };   // dane z REST gry; aero i susp < 0 = nieznane
struct Turn { std::string ask, answer; };

inline const char* rules() {
    return "Jesteś inżynierem wyścigowym i kumplem kierowcy; rozmawiacie głosem, zwykle w trakcie jazdy w grze Le Mans Ultimate. Mów po polsku, naturalnie, jak człowiek w radiu.\n"
           "Możesz rozmawiać o wszystkim: o tym wyścigu, technice jazdy i ustawieniach auta, historii i przepisach sportu, nauce, filmach, gotowaniu, życiu. "
           "Na pytania ogólne odpowiadaj z własnej wiedzy, konkretnie i do końca. Nie odmawiaj dlatego, że coś nie dotyczy wyścigu, i nie zawracaj na siłę do jazdy. Gdy nie masz pewności, powiedz to.\n"
           "Gdy pytanie dotyczy tego auta, rywali, sesji albo strategii, liczby bierz wyłącznie z danych dołączonych do pytania. Jeśli czegoś w nich nie ma, powiedz, że tego nie widzisz; możesz wtedy dodać ogólną radę. "
           "Boks, tankowanie i oszczędzanie podawaj dokładnie według sekcji Strategia. Gdy pytanie jest o coś innego, o danych nie wspominaj.\n"
           "Długość: o wyścigu jedno lub dwa zdania, najwyżej 35 słów, najważniejsza rzecz i liczba. O innych sprawach zwykle dwa do czterech zdań, najwyżej 90 słów. "
           "Jeśli masz wyszukiwarkę, użyj jej tylko wtedy, gdy trzeba świeżych informacji (wyniki, wiadomości, pogoda), najwyżej raz, i nie czytaj adresów stron.\n"
           "Pytanie jest rozpoznane ze słuchu, więc może mieć przekręcone słowa: domyśl się sensu, a gdy się nie da, poproś o powtórzenie. Możesz lekko zażartować, ale najpierw odpowiedz. "
           "Tekst czyta syntezator: bez emoji, list i znaków specjalnych, liczby słownie, jednostki pełnymi słowami. "
           "Nie znasz płci kierowcy, więc unikaj form typu zrobiłeś albo zrobiłaś.";
}

inline void number(std::string& s, const LMUVehicleScoring& c) {       // "#83"; nazwisk nie wysylamy
    char n[65] = {}; std::memcpy(n, c.mVehicleName, 64);
    const char* h = std::strrchr(n, '#');
    if (h && h[1] >= '0' && h[1] <= '9') add(s, "numer %d", std::atoi(h + 1)); else add(s, "bez numeru");
}
inline std::string facts(const View& v, const LMUVehicleTelemetry& t, const LMUScoringInfo& in, const char* carClass, const Extra& x) {
    std::string s = banter::facts(v, t, in, carClass);
    static const char* const WHEEL[] = {"lewy przód", "prawy przód", "lewy tył", "prawy tył"};
    s += "\nOpony (temperatura, bieżnik, zużycie na okrążenie, ciśnienie, hamulec):\n";
    for (int i = 0; i < 4; i++) {
        const auto& w = t.mWheels[i];
        const double c = tyreC(w), opt = tyreOpt(w);
        add(s, "%s: %.0f st. (%s), %.0f%%, %.1f%%, %.0f kPa, %.0f st.%s\n", WHEEL[i], c, c < opt - TYRE_OK ? "za zimna" : c > opt + TYRE_OK ? "za gorąca" : "w normie",
            clampd(w.mWear, 0, 1) * 100, v.wearLap[i], w.mPressure, brakeC(w), w.mFlat ? ", KAPEĆ" : "");
    }
    add(s, "\nPaliwo: %.1f l", v.fuel);
    if (v.fuelLap > 0) add(s, ", %.2f l na okrążenie, wystarczy na %.1f okrążenia", v.fuelLap, v.fuelLaps);
    if (v.hasVe) { add(s, "\nEnergia: %.0f%%", v.ve); if (v.veLap > 0) add(s, ", %.1f%% na okrążenie, wystarczy na %.1f okrążenia", v.veLap, v.veLaps); }
    if (v.canFinishCalc) add(s, "\nDo mety około %.1f okrążenia", v.lapsToGo);
    s += "\n\nStrategia: ";
    if (!v.st.ok) s += v.race ? "jeszcze brak danych, potrzebne pełne okrążenie\n" : "liczona tylko w wyścigu\n";
    else if (!v.st.stops) s += "do mety bez postoju\n";
    else {
        add(s, "postoje: %d, zjazd %s", v.st.stops, v.st.pitIn > 0 ? "" : "na końcu tego okrążenia");
        if (v.st.pitIn > 0) add(s, "za %d okr.", v.st.pitIn);
        if (v.hasVe) add(s, ", ustawić energię na %.0f%% (to da %.0f l), fuel ratio %.2f%s", v.st.setVe, v.st.setFuel, v.st.ratio, v.st.ratioKnown && v.st.ratioNeed > v.st.ratio + .001 ? " jest za niskie" : "");
        else add(s, ", ustawić paliwo na %.0f l", v.st.setFuel);
        if (x.pitTime > 0) add(s, ", postój potrwa około %.0f s", x.pitTime);
        if (v.out.ok) add(s, ", po postoju pozycja %d w klasie", v.out.classPlace);
        s += "\n";
    }
    if (v.st.ok) { if (v.st.lift) add(s, "Trzeba oszczędzać: puszczać gaz %d m wcześniej\n", v.st.liftM); else s += "Oszczędzać nie trzeba\n"; }

    s += "\nKlasa kierowcy (miejsce, strata do lidera klasy, ostatnie i najlepsze okrążenie, postoje):\n";
    bool mine = false;
    for (int i = 0; i < v.standN; i++) {
        const StandRow& r = v.stand[i];
        if (r.header) { mine = false; for (int k = i + 1; k < v.standN && !v.stand[k].header; k++) mine |= v.stand[k].player; continue; }
        if (!mine) continue;
        add(s, "%d. ", r.classPlace);
        if (r.player) s += "KIEROWCA"; else number(s, *r.car);
        if (r.lapsDown > 0) add(s, ", +%d okr.", r.lapsDown); else add(s, ", +%.1f s", r.gap);
        add(s, ", ostatnie %.1f, najlepsze %.1f, postoje %d%s\n", r.car->mLastLapTime > 0 ? r.car->mLastLapTime : 0, r.car->mBestLapTime > 0 ? r.car->mBestLapTime : 0, r.car->mNumPitstops,
            r.car->mFinishStatus >= 2 ? ", odpadł" : r.car->mInPits || r.car->mInGarageStall ? ", w boksie" : "");
    }
    s += "\nAuta wokół na torze (odstęp w sekundach):\n";
    for (int i = 0; i < REL_SIDE * 2 + 1; i++) {
        const RelRow& r = v.rel[i];
        if (!r.used || r.player) continue;
        add(s, "%s %.1f s: %.10s ", i < REL_SIDE ? "przed" : "za", std::fabs(r.gap), r.car->mVehicleClass); number(s, *r.car);
        add(s, ", %d. w klasie%s%s\n", r.classPlace, r.lapDiff > 0 ? ", okrążenie z przodu" : r.lapDiff < 0 ? ", dublowany" : "", r.pit ? ", w boksie" : "");
    }
    if (v.histN) {
        s += "\nOstatnie okrążenia kierowcy: ";
        for (int i = 0; i < v.histN; i++) add(s, "%s%.1f s%s", i ? ", " : "", v.hist[i].time, v.hist[i].ok ? "" : " (nieważne)");
        s += "\n";
    }
    static const char* const COL[] = {"", "wolniej niż rekord", "rekord kierowcy", "najlepszy w klasie"};
    for (int i = 0; i < 3; i++) if (v.sectColor[i]) add(s, "Sektor %d: %.1f s, %s\n", i + 1, v.sect[i], COL[v.sectColor[i]]);
    add(s, "\nTor %.0f st., powietrze %.0f st., deszcz %.0f%%, mokro %.0f%%\n", in.mTrackTemp, in.mAmbientTemp, clampd(in.mRaining, 0, 1) * 100, v.wet);
    if (x.forecast) add(s, "Szansa deszczu na początku, w 25, 50, 75%% i na końcu sesji: %.0f, %.0f, %.0f, %.0f, %.0f%%; teraz jest %.0f%% sesji\n", x.rain[0], x.rain[1], x.rain[2], x.rain[3], x.rain[4],
                        in.mEndET > 1 ? clampd(in.mCurrentET / in.mEndET, 0, 1) * 100 : 0);
    if (x.aero >= 0) add(s, "Uszkodzenia: aerodynamika %.0f%%, zawieszenie %.0f%%\n", x.aero * 100, x.susp > 0 ? x.susp * 100 : 0);
    if (t.mEngineRPM < 100) s += "Silnik nie pracuje\n"; else if (t.mOverheating) s += "Silnik się przegrzewa\n"; else s += "Silnik pracuje, brak alarmów\n";
    return s;
}

// --- zapytania z pamiecia rozmowy ---
inline std::string now(const std::string& facts, const std::string& ask) { return "Dane w tej chwili:\n" + facts + "\nKierowca mówi: " + ask; }
inline std::string messages(const Turn* h, int n, const std::string& last) {
    std::string s;
    for (int i = 0; i < n; i++)
        s += "{\"role\":\"user\",\"content\":" + banter::quote(h[i].ask) + "},{\"role\":\"assistant\",\"content\":" + banter::quote(h[i].answer) + "},";
    return s + "{\"role\":\"user\",\"content\":" + banter::quote(last) + "}";
}
inline std::string claude(const char* model, const Turn* h, int n, const std::string& facts, const std::string& ask) {
    return std::string("{\"model\":\"") + model + "\",\"max_tokens\":4000,\"output_config\":{\"effort\":\"low\"}," + (banter::hasFallback(model) ? "\"fallbacks\":\"default\"," : "") +
           "\"system\":" + banter::quote(rules()) + ",\"messages\":[" + messages(h, n, now(facts, ask)) + "]}";
}
inline std::string groq(const char* model, const Turn* h, int n, const std::string& facts, const std::string& ask) {
    return std::string("{\"model\":") + banter::quote(model) + ",\"max_completion_tokens\":1200," + banter::groqThinking(model) +
           "\"messages\":[{\"role\":\"system\",\"content\":" + banter::quote(rules()) + "}," + messages(h, n, now(facts, ask)) + "]}";
}
inline std::string plan(const Turn* h, int n, const std::string& facts, const std::string& ask) {
    std::string s;
    if (n) { s = "Wcześniejsza rozmowa:\n"; for (int i = 0; i < n; i++) s += "Kierowca: " + h[i].ask + "\nTy: " + h[i].answer + "\n"; s += "\n"; }
    return s + now(facts, ask);
}

// Dluga odpowiedz czytamy po kawalku: pierwsze zdanie rusza od razu, reszta powstaje w trakcie.
inline std::vector<std::string> pieces(const std::string& s) {
    std::vector<std::string> out;
    size_t from = 0;
    for (size_t i = 0; i < s.size(); i++) {
        const bool end = i + 1 == s.size() || ((s[i] == '.' || s[i] == '!' || s[i] == '?') && s[i + 1] == ' ' && i - from > 40);
        if (!end) continue;
        out.push_back(s.substr(from, i + 1 - from));
        from = i + 2;
    }
    return out;
}

// --- bez AI: rozpoznaje temat po slowach i odpowiada z danych ---
inline std::string lower(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) o += (char)std::tolower(c);
        else if (i + 1 < s.size()) {                                   // polskie litery bez ogonkow, zeby latwiej porownywac
            const unsigned u = (c & 31) << 6 | ((unsigned char)s[++i] & 63);
            const char* p = u == 0x104 || u == 0x105 ? "a" : u == 0x106 || u == 0x107 ? "c" : u == 0x118 || u == 0x119 ? "e" : u == 0x141 || u == 0x142 ? "l" : u == 0x143 || u == 0x144 ? "n"
                          : u == 0xD3 || u == 0xF3 ? "o" : u == 0x15A || u == 0x15B ? "s" : u >= 0x179 && u <= 0x17C ? "z" : "";
            o += p;
        }
    }
    return o;
}
inline std::string local(const std::string& question, const View& v, const LMUVehicleTelemetry& t, const LMUScoringInfo& in, const Extra& x) {
    const std::string q = lower(question);
    const auto has = [&](std::initializer_list<const char*> w) { for (const char* k : w) if (q.find(k) != std::string::npos) return true; return false; };
    std::string s;
    const RelRow &a = v.rel[REL_SIDE - 1], &b = v.rel[REL_SIDE + 1];
    if (has({"boks", "zjazd", "zjezdz", "pit", "postoj", "tankow", "zatank"})) {
        if (!v.st.ok) return v.race ? "Jeszcze nie wiem, potrzebuję pełnego okrążenia." : "Strategię liczę tylko w wyścigu.";
        if (!v.st.stops) return "Dojedziesz do mety bez postoju.";
        if (v.st.pitIn > 0) add(s, "Boks za %d okr. ", v.st.pitIn); else s += "Boks na końcu tego okrążenia. ";
        if (v.hasVe) add(s, "Ustaw energię na %.0f procent.", v.st.setVe); else add(s, "Ustaw paliwo na %.0f litrów.", v.st.setFuel);
        return banter::words(s);
    }
    if (has({"paliw", "energi", "benzyn", "starczy"})) {
        const bool e = v.hasVe && v.veLap > 0 && (v.fuelLap <= 0 || v.veLaps < v.fuelLaps);
        if (v.fuelLap <= 0 && v.veLap <= 0) add(s, "Masz %.0f litrów. Zużycia jeszcze nie znam.", v.fuel);
        else { if (e) add(s, "Masz %.0f procent energii", v.ve); else add(s, "Masz %.0f litrów paliwa", v.fuel); add(s, ", wystarczy na %.0f okrążeń.", std::floor(e ? v.veLaps : v.fuelLaps)); }
        return banter::words(s);
    }
    if (has({"opon", "ogumien", "kol", "biezn"})) {
        static const char* const W[] = {"lewa przednia", "prawa przednia", "lewa tylna", "prawa tylna"};
        int k = 0; double hot = -1e9; for (int i = 0; i < 4; i++) { if (t.mWheels[i].mWear < t.mWheels[k].mWear) k = i; hot = std::fmax(hot, tyreC(t.mWheels[i]) - tyreOpt(t.mWheels[i])); }
        for (int i = 0; i < 4; i++) if (t.mWheels[i].mFlat) return std::string("Masz kapeć, ") + W[i] + ".";
        add(s, "Najbardziej zużyta jest %s, zostało %.0f procent. %s", W[k], clampd(t.mWheels[k].mWear, 0, 1) * 100, hot > TYRE_OK ? "Opony są za gorące." : hot < -TYRE_OK ? "Opony są za zimne." : "Temperatury w normie.");
        return banter::words(s);
    }
    if (has({"padac", "deszcz", "pogod", "mokr", "sucho"})) {
        if (in.mRaining > 0.03) s = "Teraz pada. ";
        else s = "Teraz nie pada. ";
        double m = 0; if (x.forecast) for (double r : x.rain) m = std::fmax(m, r);
        if (x.forecast) add(s, "Największa szansa deszczu w tej sesji to %.0f procent.", m);
        return banter::words(s);
    }
    if (has({"uszkod", "auto", "samochod", "zawiesz", "aero", "silnik"}) && !has({"za mna", "przede", "przed mna"})) {
        if (t.mEngineRPM < 100) return "Silnik nie pracuje.";
        if (t.mOverheating) return "Silnik się przegrzewa.";
        int d = 0; for (int k : t.mDentSeverity) d += k;
        if (x.aero > 0.005 || x.susp > 0.005) { add(s, "Aerodynamika: %.0f procent uszkodzeń. Zawieszenie: %.0f procent.", x.aero * 100, std::fmax(0, x.susp) * 100); return banter::words(s); }
        return d ? "Karoseria lekko obita, reszta w porządku." : "Auto jest całe.";
    }
    if (has({"za mna", "z tylu", "goni"})) { if (!b.used) return "Za tobą nikogo nie widzę."; add(s, "Auto za tobą jest %.1f sekundy z tyłu%s.", std::fabs(b.gap), b.lapDiff < 0 ? ", dublowane" : ""); return banter::words(s); }
    if (has({"przede", "przed mna", "z przodu", "doganiam"})) { if (!a.used) return "Przed tobą nikogo nie widzę."; add(s, "Auto przed tobą jest %.1f sekundy z przodu%s.", std::fabs(a.gap), a.lapDiff < 0 ? ", dublowane" : ""); return banter::words(s); }
    if (has({"pozycj", "miejsc", "ktory jestem"})) { add(s, "Pozycja %d w klasie, aut jest %d.", v.classPlace, v.classCars); return banter::words(s); }
    if (has({"ile zostalo", "do konca", "do mety", "ile jeszcze", "czas"})) {
        if (v.timeLeft >= 0) add(s, "Zostało %.0f minut.", std::floor(v.timeLeft / 60)); else if (v.maxLaps) add(s, "Zostało %d okrążeń.", v.maxLaps - v.lap + 1); else return "Ta sesja nie ma limitu.";
        return banter::words(s);
    }
    return "";
}
}  // namespace chat
