// Opis najnowszego wydania z GitHuba: numer wersji, adres instalatora i jego suma SHA-256. Bez zaleznosci od Windows.
#pragma once
#include <cstdlib>
#include <string>
#include "banter.h"

struct Release { std::string version, url, sha256; };

namespace release {
constexpr const char* ASSET = "LMU-Overlay-Setup.exe";
// Pobieramy wylacznie z tego repozytorium.
constexpr const char* TRUSTED = "https://github.com/ManiuMK/olmu/releases/download/";

inline int compare(const char* a, const char* b) {  // "1.10.0" > "1.9.2"
    for (int i = 0; i < 4; i++) {
        char *ea, *eb;
        if (*a == 'v') a++;
        if (*b == 'v') b++;
        const long x = std::strtol(a, &ea, 10), y = std::strtol(b, &eb, 10);
        if (x != y) return x < y ? -1 : 1;
        a = *ea == '.' ? ea + 1 : ea; b = *eb == '.' ? eb + 1 : eb;
    }
    return 0;
}
inline std::string text(const char* p, const char* e, const char* key) {
    const char *end = nullptr, *v = pitmenu::path(p, e, &end, key);
    return v && *v == '"' ? banter::unquote(v, end) : "";
}
inline bool parse(const char* json, size_t len, Release& r, const char* trusted = TRUSTED) {
    const char *e = json + len, *p = json, *end = nullptr;
    while (p < e && *p != '{') p++;
    r.version = text(p, e, "tag_name");
    if (r.version.size() > 1 && r.version[0] == 'v') r.version.erase(0, 1);
    const char* a = pitmenu::path(p, e, &end, "assets");
    if (r.version.empty() || r.version[0] < '0' || r.version[0] > '9' || !a || *a != '[') return false;
    const char *o = a + 1, *oe = nullptr;
    while ((o = pitmenu::nextObject(o, end, &oe))) {
        if (text(o, oe, "name") == ASSET) {
            r.url = text(o, oe, "browser_download_url");
            const std::string d = text(o, oe, "digest");
            r.sha256 = d.rfind("sha256:", 0) == 0 && d.size() == 71 ? d.substr(7) : "";
            return r.url.rfind(trusted, 0) == 0 && !r.sha256.empty();  // bez sumy kontrolnej nie instalujemy
        }
        o = oe;
    }
    return false;
}
}  // namespace release
