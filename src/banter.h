// Zywe AI: sklada zapytanie do Claude albo Groq z danych wyscigu i czyta odpowiedz. Bez zaleznosci od Windows, wiec da sie testowac.
#pragma once
#include "logic.h"
#include "pitmenu.h"
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <string>

namespace banter {

// Zasady dla AI. Konkretow (boks, LIFT, flagi) pilnuje inzynier z nagran - AI ma tylko bawic.
inline const char* rules() {
    return "Jesteś inżynierem wyścigowym w radiu zespołu, w grze Le Mans Ultimate. Masz suche, inteligentne poczucie humoru: "
           "lekko dogryzasz kierowcy, ale mu kibicujesz. Po polsku, jedno lub dwa krótkie zdania, razem najwyżej 25 słów. "
           "Tekst przeczyta syntezator mowy w trakcie jazdy, więc pisz tylko słowa do wypowiedzenia: bez emoji, cudzysłowów, gwiazdek i nagłówków, a liczby zapisuj słownie.\n"
           "Żart ma wynikać z podanych danych; wybierz jedną najciekawszą rzecz i nie wyliczaj reszty. Nie wymyślaj zdarzeń, których nie ma w danych.\n"
           "Poleceń (kiedy zjechać do boksu, ile zatankować, kiedy puścić gaz) nie wydawaj, robi to inny system. "
           "Nie znasz płci kierowcy, więc unikaj form typu zrobiłeś albo zrobiłaś. Nie powtarzaj pomysłów z wcześniejszych wypowiedzi.";
}

inline void add(std::string& s, const char* fmt, ...) {
    char b[256]; va_list a; va_start(a, fmt); const int n = vsnprintf(b, sizeof b, fmt, a); va_end(a);
    if (n > 0) s.append(b, n < (int)sizeof b ? n : (int)sizeof b - 1);
}
inline void lapTime(std::string& s, const char* label, double t) {
    if (t > 0 && t < 5999) add(s, "%s: %d:%04.1f\n", label, (int)t / 60, std::fmod(t, 60));
}

// Nazwisk rywali celowo tu nie ma: na zewnatrz ida tylko liczby.
inline std::string facts(const View& v, const LMUVehicleTelemetry& t, const LMUScoringInfo& in, const char* carClass) {
    std::string s;
    char track[65] = {}; std::memcpy(track, in.mTrackName, 64);
    for (char* c = track; *c; c++) if ((unsigned char)*c < 32) *c = ' ';
    add(s, "Tor: %s\nSesja: %s\nKlasa: %.16s\n", track, v.race ? "wyścig" : in.mSession >= 5 && in.mSession <= 8 ? "kwalifikacje" : "trening", carClass);
    add(s, "Pozycja w klasie: %d z %d\nOkrążenie: %d\n", v.classPlace, v.classCars, v.lap);
    if (v.finished) add(s, "Kierowca właśnie minął metę\n");
    else if (v.timeLeft >= 0) add(s, "Do końca: %d min\n", (int)(v.timeLeft / 60));
    lapTime(s, "Ostatnie okrążenie", v.last);
    lapTime(s, "Najlepsze okrążenie", v.best);
    if (v.last > 0 && v.best > 0) add(s, "Strata ostatniego do najlepszego: %.1f s\n", v.last - v.best);
    const RelRow &a = v.rel[REL_SIDE - 1], &b = v.rel[REL_SIDE + 1];
    if (a.used) add(s, "Auto przed nim na torze: %.1f s%s\n", std::fabs(a.gap), a.lapDiff < 0 ? " (dublowane)" : a.lapDiff > 0 ? " (okrążenie z przodu)" : "");
    if (b.used) add(s, "Auto za nim na torze: %.1f s%s\n", std::fabs(b.gap), b.lapDiff < 0 ? " (dublowane)" : b.lapDiff > 0 ? " (okrążenie z przodu)" : "");
    double wear = 1; bool flat = false;
    for (const auto& w : t.mWheels) { wear = std::fmin(wear, w.mWear); flat |= w.mFlat; }
    if (wear > 0) add(s, "Najgorsza opona: zostało %.0f%%\n", wear * 100);
    if (flat) add(s, "Jest kapeć\n");
    int dents = 0; for (int d : t.mDentSeverity) dents += d;
    if (dents) add(s, "Karoseria: %s\n", dents > 5 ? "mocno pogięta" : "lekko obita");
    if (v.fuelLaps > 0) add(s, "Paliwa na %.1f okrążenia\n", v.fuelLaps);
    if (v.limitsMax > 0 && v.limits > 0) add(s, "Punkty za limity toru: %.4g z %.4g\n", v.limits, v.limitsMax);
    if (v.penalties > 0) add(s, "Kary do odbycia: %d\n", v.penalties);
    if (in.mRaining > 0.03) add(s, "Pada, nasilenie %.0f%%\n", in.mRaining * 100);
    else if (v.wet > 5) add(s, "Tor mokry w %.0f%%\n", v.wet);
    if (v.fcy) add(s, "Neutralizacja (FCY)\n");
    return s;
}

inline std::string quote(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c == '\n') o += "\\n";
        else if (c < 32) o += ' ';
        else o += (char)c;
    }
    return o + "\"";
}

inline bool hasFallback(const char* model) { return std::strncmp(model, "claude-haiku", 12) != 0; }  // Haiku nie obsluguje zapasowego modelu

inline std::string userText(const char* event, const std::string& facts, const std::string* recent, int n) {
    std::string u = std::string("Sytuacja: ") + event + "\n\n" + facts;
    if (n) { u += "\nTwoje wcześniejsze wypowiedzi:\n"; for (int i = 0; i < n; i++) u += "- " + recent[i] + "\n"; }
    return u;
}

inline const char* groqThinking(const char* model) {
    return std::strstr(model, "gpt-oss") ? "\"reasoning_effort\":\"low\",\"include_reasoning\":false," : std::strstr(model, "qwen") ? "\"reasoning_effort\":\"none\",\"reasoning_format\":\"hidden\"," : "";
}

// Groq: format czatu zgodny z OpenAI. Rozumowanie na minimum, bo liczy sie do darmowego limitu.
inline std::string groqRequest(const char* model, const char* event, const std::string& facts, const std::string* recent, int n) {
    return std::string("{\"model\":") + quote(model) + ",\"max_completion_tokens\":1200," +
           groqThinking(model) +
           "\"messages\":[{\"role\":\"system\",\"content\":" + quote(rules()) + "},{\"role\":\"user\",\"content\":" + quote(userText(event, facts, recent, n)) + "}]}";
}

inline std::string request(const char* model, const char* event, const std::string& facts, const std::string* recent, int n) {
    const std::string u = userText(event, facts, recent, n);
    return std::string("{\"model\":\"") + model + "\",\"max_tokens\":4000,\"output_config\":{\"effort\":\"low\"}," +
           (hasFallback(model) ? "\"fallbacks\":\"default\"," : "") +
           "\"system\":" + quote(rules()) + ",\"messages\":[{\"role\":\"user\",\"content\":" + quote(u) + "}]}";
}

inline void utf8(std::string& o, unsigned c) {
    if (c < 0x80) o += (char)c;
    else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
    else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
}
inline std::string unquote(const char* p, const char* e) {  // p wskazuje na cudzyslow
    std::string o;
    const auto hex = [&](const char* q) { unsigned v = 0; for (int i = 0; i < 4 && q + i < e; i++) { const char c = q[i]; v = v * 16 + (c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } return v; };
    for (p++; p < e && *p != '"'; p++) {
        if (*p != '\\') { o += *p; continue; }
        if (++p >= e) break;
        if (*p == 'n' || *p == 'r' || *p == 't') o += ' ';
        else if (*p == 'u' && p + 4 < e) {
            unsigned c = hex(p + 1); p += 4;
            if (c >= 0xD800 && c < 0xDC00 && p + 6 < e && p[1] == '\\' && p[2] == 'u') { c = 0x10000 + ((c - 0xD800) << 10) + ((hex(p + 3) - 0xDC00) & 0x3FF); p += 6; }
            utf8(o, c);
        } else if (*p != 'b' && *p != 'f') o += *p;
    }
    return o;
}

// Liczby slownie: cyfry glos potrafi przeczytac po angielsku.
inline std::string numberWords(unsigned n) {
    static const char* const ONES[] = {"zero", "jeden", "dwa", "trzy", "cztery", "pięć", "sześć", "siedem", "osiem", "dziewięć", "dziesięć", "jedenaście", "dwanaście", "trzynaście",
                                       "czternaście", "piętnaście", "szesnaście", "siedemnaście", "osiemnaście", "dziewiętnaście"};
    static const char* const TENS[] = {"", "", "dwadzieścia", "trzydzieści", "czterdzieści", "pięćdziesiąt", "sześćdziesiąt", "siedemdziesiąt", "osiemdziesiąt", "dziewięćdziesiąt"};
    static const char* const HUNDREDS[] = {"", "sto", "dwieście", "trzysta", "czterysta", "pięćset", "sześćset", "siedemset", "osiemset", "dziewięćset"};
    const auto rest = [&](std::string a, unsigned r) { return r ? a + " " + numberWords(r) : a; };
    if (n < 20) return ONES[n];
    if (n < 100) return rest(TENS[n / 10], n % 10);
    if (n < 1000) return rest(HUNDREDS[n / 100], n % 100);
    const unsigned k = n / 1000;
    const bool few = k % 10 >= 2 && k % 10 <= 4 && (k % 100 < 12 || k % 100 > 14);
    return rest(k == 1 ? "tysiąc" : numberWords(k) + (few ? " tysiące" : " tysięcy"), n % 1000);
}
inline std::string spellNumbers(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        if (s[i] < '0' || s[i] > '9') {
            if (s[i] == '%') o += " procent"; else o += s[i];
            i++; continue;
        }
        size_t j = i; unsigned n = 0;
        while (j < s.size() && s[j] >= '0' && s[j] <= '9' && j - i < 6) n = n * 10 + (s[j++] - '0');
        if (!o.empty() && (std::isalpha((unsigned char)o.back()) || (unsigned char)o.back() >= 0x80)) o += ' ';
        for (size_t z = i; z + 1 < j && s[z] == '0'; z++) o += "zero ";                 // 3,07 -> trzy przecinek zero siedem
        o += numberWords(n);
        const bool num2 = j + 1 < s.size() && s[j + 1] >= '0' && s[j + 1] <= '9';
        if (num2 && (s[j] == ',' || s[j] == '.')) { o += " przecinek "; j++; }
        else if (num2 && s[j] == ':') { o += " "; j++; }                                  // 3:57 -> trzy piecdziesiat siedem
        else if (j < s.size() && (std::isalpha((unsigned char)s[j]) || (unsigned char)s[j] >= 0x80)) o += ' ';
        i = j;
    }
    return o;
}

inline std::string words(const std::string& s) { return spellNumbers(s); }

// Zostawia tylko to, co da sie przeczytac na glos, i pilnuje dlugosci.
constexpr size_t SHORT = 320, LONG = 900;  // najdluzszy komentarz i najdluzsza odpowiedz w rozmowie, w bajtach
inline std::string speakable(const std::string& s, size_t most = SHORT) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = (unsigned char)s[i];
        const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (i + n > s.size()) break;
        if (n == 1) { if (c < 32) o += ' '; else if (!std::strchr("*_#`\"<>[]{}|\\~", c)) o += (char)c; }
        else if (n == 2) o.append(s, i, 2);                        // polskie litery
        else if (n == 3 && c == 0xE2 && (unsigned char)s[i + 1] == 0x80) {  // myslniki, wielokropek; cudzyslowy znikaja
            const unsigned char d = (unsigned char)s[i + 2];
            if (d == 0x93 || d == 0x94) o += '-'; else if (d == 0xA6) o += "..."; else if (d == 0x99) o += '\'';
        }
        i += n;
    }
    std::string t;
    for (char c : o) if (c != ' ' || (!t.empty() && t.back() != ' ')) t += c;
    while (!t.empty() && t.back() == ' ') t.pop_back();
    t = spellNumbers(t);
    if (t.size() > most) {  // za dlugie: do ostatniego pelnego zdania
        t.resize(most);
        const size_t k = t.find_last_of(".!?");
        if (k == std::string::npos || k < 20) return "";
        t.resize(k + 1);
    }
    return t;
}

// Tekst odpowiedzi; pusty, gdy model odmowil albo odpowiedz jest nieczytelna.
inline std::string reply(const char* json, size_t len, size_t most = SHORT) {
    const char *e = json + len, *end = nullptr, *p = json;
    while (p < e && *p != '{') p++;
    const char* stop = pitmenu::path(p, e, &end, "stop_reason");
    if (!stop || *stop != '"' || unquote(stop, end) != "end_turn") return "";
    const char* c = pitmenu::path(p, e, &end, "content");
    if (!c || *c != '[') return "";
    std::string out; const char *q = c + 1, *qe = nullptr, *ce = end;
    while ((q = pitmenu::nextObject(q, ce, &qe))) {
        const char *ty = pitmenu::field(q, qe, "type"), *tx = pitmenu::field(q, qe, "text");
        if (ty && *ty == '"' && tx && *tx == '"' && unquote(ty, qe) == "text") out += unquote(tx, qe) + " ";
        q = qe;
    }
    return speakable(out, most);
}
inline std::string groqReply(const char* json, size_t len, size_t most = SHORT) {
    const char *e = json + len, *end = nullptr, *p = json;
    while (p < e && *p != '{') p++;
    const char* c = pitmenu::path(p, e, &end, "choices");
    if (!c || *c != '[') return "";
    const char *oe = nullptr, *o = pitmenu::nextObject(c + 1, end, &oe), *ve = nullptr;
    if (!o) return "";
    const char* why = pitmenu::path(o, oe, &ve, "finish_reason");
    if (!why || *why != '"' || unquote(why, ve) != "stop") return "";
    const char* t = pitmenu::path(o, oe, &ve, "message", "content");
    if (!t || *t != '"') return "";
    std::string text = unquote(t, ve);
    const size_t think = text.find("</think>");  // gdyby model jednak wypisal rozumowanie
    if (think != std::string::npos) text.erase(0, think + 8);
    return speakable(text, most);
}
// Dlaczego Claude Code nie odpowiedzial: jego wlasny komunikat (np. o logowaniu lub limicie), skrocony.
inline std::string planError(const char* json, size_t len) {
    const char *e = json + len, *end = nullptr, *p = json;
    while (p < e && *p != '{') p++;
    const char* t = pitmenu::path(p, e, &end, "result");
    std::string s = t && *t == '"' ? unquote(t, end) : std::string(json, len);
    for (char& c : s) if ((unsigned char)c < 32) c = ' ';
    if (s.size() > 300) { s.resize(300); while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back(); if (!s.empty() && (unsigned char)s.back() >= 0xC0) s.pop_back(); }
    return s;
}

// Odpowiedz programu Claude Code (claude -p --output-format json).
inline std::string planReply(const char* json, size_t len, size_t most = SHORT) {
    const char *e = json + len, *end = nullptr, *p = json;
    while (p < e && *p != '{') p++;
    const char* bad = pitmenu::path(p, e, &end, "is_error");
    if (!bad || *bad != 'f') return "";
    const char* t = pitmenu::path(p, e, &end, "result");
    return t && *t == '"' ? speakable(unquote(t, end), most) : "";
}
}  // namespace banter
