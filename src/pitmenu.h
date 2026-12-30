// Odczyt odpowiedzi JSON, ktore LMU udostepnia lokalnie (menu pitstopu, uszkodzenia, pogoda). Bez zaleznosci od Windows.
#pragma once
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace pitmenu {
inline const char* skipString(const char* p, const char* e) {  // p wskazuje na otwierajacy cudzyslow
    for (p++; p < e && *p != '"'; p++) if (*p == '\\') p++;
    return p < e ? p + 1 : e;
}
// Wartosc pola `key` na pierwszym poziomie obiektu [p, e) lub nullptr.
inline const char* field(const char* p, const char* e, const char* key) {
    const size_t n = strlen(key);
    int depth = 0;
    while (p < e) {
        if (*p == '"') {
            const char* q = skipString(p, e);
            const char* c = q;
            while (c < e && (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t')) c++;
            if (depth == 1 && c < e && *c == ':' && (size_t)(q - p) == n + 2 && !memcmp(p + 1, key, n)) {
                for (c++; c < e && (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t'); c++) {}
                return c < e ? c : nullptr;
            }
            p = q;
            continue;
        }
        if (*p == '{' || *p == '[') depth++;
        if (*p == '}' || *p == ']') depth--;
        p++;
    }
    return nullptr;
}
// Kolejny obiekt {...} od p; ustawia koniec. nullptr = nie ma wiecej w tej tablicy.
inline const char* nextObject(const char* p, const char* e, const char** end) {
    while (p < e && *p != '{') { if (*p == ']') return nullptr; p++; }
    if (p >= e) return nullptr;
    int depth = 0;
    for (const char* q = p; q < e;) {
        if (*q == '"') { q = skipString(q, e); continue; }
        if (*q == '{') depth++;
        if (*q == '}' && !--depth) { *end = q + 1; return p; }
        q++;
    }
    return nullptr;
}
// Zwraca ratio (np. 0.83) albo 0, gdy auto go nie ma lub odpowiedz jest nieczytelna. Bufor musi konczyc sie zerem.
inline double fuelRatio(const char* json, size_t len) {
    const char *e = json + len, *end = nullptr;
    const char* p = json;
    while (p < e && *p != '[') p++;
    if (p < e) p++;
    while ((p = nextObject(p, e, &end))) {
        const char* name = field(p, end, "name");
        if (name && *name == '"') {
            const char* ne = skipString(name, end);
            bool hit = false;
            for (const char* c = name; c + 5 <= ne; c++) if (!memcmp(c, "RATIO", 5)) hit = true;
            const char *cur = field(p, end, "currentSetting"), *set = field(p, end, "settings");
            if (hit && cur && set && *set == '[') {
                int idx = atoi(cur);
                const char *o = set + 1, *oe = nullptr;
                while (idx >= 0 && (o = nextObject(o, end, &oe))) {
                    if (idx-- == 0) {
                        const char* t = field(o, oe, "text");
                        if (!t || *t != '"') return 0;
                        char num[8] = {};
                        for (int i = 0; i < 7 && t[1 + i] != '"'; i++) num[i] = t[1 + i] == ',' ? '.' : t[1 + i];
                        const double r = atof(num);
                        return r > 0.01 && r < 3 ? r : 0;
                    }
                    o = oe;
                }
                return 0;
            }
        }
        p = end;
    }
    return 0;
}
// Koniec wartosci (obiektu, tablicy, napisu lub liczby) zaczynajacej sie w p.
inline const char* valueEnd(const char* p, const char* e) {
    int depth = 0;
    while (p < e) {
        if (*p == '"') { p = skipString(p, e); if (!depth) return p; continue; }
        if (*p == '{' || *p == '[') depth++;
        else if (*p == '}' || *p == ']') { if (--depth <= 0) return depth < 0 ? p : p + 1; }
        else if (*p == ',' && !depth) return p;
        p++;
    }
    return e;
}
// Schodzi po kolejnych kluczach obiektow. nullptr = nie ma.
template <class... K>
const char* path(const char* p, const char* e, const char** end, K... keys) {
    for (const char* k : {(const char*)keys...}) {
        if (!p || p >= e || *p != '{') return nullptr;
        p = field(p, e, k);
        if (p) e = valueEnd(p, e);
    }
    *end = e;
    return p;
}
template <class... K>
double number(const char* json, size_t len, double def, K... keys) {
    const char* end = nullptr;
    const char* p = path(json, json + len, &end, keys...);
    if (!p) return def;
    if (*p == '"') p++;
    return (*p >= '0' && *p <= '9') || *p == '-' ? atof(p) : def;
}
// Najwieksza liczba z tablicy [a, b, ...].
template <class... K>
double maxOf(const char* json, size_t len, double def, K... keys) {
    const char* end = nullptr;
    const char* p = path(json, json + len, &end, keys...);
    if (!p || *p != '[') return def;
    double m = def;
    for (p++; p < end && *p != ']'; p++) if ((*p >= '0' && *p <= '9') || *p == '-') {
        const double x = strtod(p, const_cast<char**>(&p));
        if (x > m) m = x;
        if (p < end && *p == ']') break;
    }
    return m;
}
// Kolejne liczby z tablicy [a, b, ...]; zwraca, ile ich bylo (najwyzej `most`).
template <class... K>
int listOf(const char* json, size_t len, double* out, int most, K... keys) {
    const char* end = nullptr;
    const char* p = path(json, json + len, &end, keys...);
    if (!p || *p != '[') return 0;
    int n = 0;
    for (p++; p < end && *p != ']' && n < most;) {
        if ((*p >= '0' && *p <= '9') || *p == '-') { char* e; out[n++] = strtod(p, &e); p = e > p ? e : p + 1; }
        else p++;
    }
    return n;
}
}  // namespace pitmenu
