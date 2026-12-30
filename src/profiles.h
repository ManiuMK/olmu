// Profile: caly wyglad overlayow (co jest wlaczone, polozenia, rozmiary, szerokosci, kolory) pod wlasna nazwa.
// Kazdy to plik profile\<nazwa>.ini. Zmiany trafiaja do aktywnego profilu same: przy przelaczeniu i przy zamknieciu.
// Wlaczany w main.cpp: korzysta z saveLook() i loadLook().
#pragma once
#include <algorithm>

class Profiles {
public:
    static constexpr int MOST = 20, LEN = 28;  // tyle profili i tyle znakow nazwy
    std::wstring active = L"Domyślny";

    void load() {
        wchar_t n[LEN + 4] = {};
        if (GetPrivateProfileStructW(L"overlay", L"profile", n, sizeof n, g_ini)) { n[LEN] = 0; if (clean(n) == n) active = n; }
    }
    void remember() const {
        wchar_t n[LEN + 4] = {}; wcsncpy(n, active.c_str(), LEN);
        WritePrivateProfileStructW(L"overlay", L"profile", n, sizeof n, g_ini);  // binarnie: polskie litery przetrwaja kazde kodowanie pliku
    }
    std::vector<std::wstring> list() const {  // aktywny jest zawsze, nawet zanim powstanie jego plik
        std::vector<std::wstring> v{active};
        WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW((dir() + L"*.ini").c_str(), &f);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                std::wstring n = f.cFileName; n.resize(n.size() - 4);
                if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && clean(n) == n && !same(n, active)) v.push_back(n);
            } while (FindNextFileW(h, &f));
            FindClose(h);
        }
        std::sort(v.begin(), v.end(), [](const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN; });
        if ((int)v.size() > MOST) { v.resize(MOST); if (std::find(v.begin(), v.end(), active) == v.end()) v.back() = active; }
        return v;
    }
    // false = nie dalo sie zapisac; wtedy zostajemy przy tym profilu, zeby nic nie zginelo.
    bool store() const {
        CreateDirectoryW(dir().c_str(), nullptr);
        const At at(file(active));
        saveLook();
        WritePrivateProfileStringW(nullptr, nullptr, nullptr, at.file.c_str());  // zapisz na dysk od razu
        return iniGet(L"overlay", L"layout", 0) == LAYOUT;
    }
    bool use(const std::wstring& n) {
        if (same(n, active) || GetFileAttributesW(file(n).c_str()) == INVALID_FILE_ATTRIBUTES) return false;
        if (!store()) return false;
        active = n;
        { const At at(file(n)); loadLook(); }
        remember();
        return true;
    }
    // Nowy profil zaczyna jako kopia biezacego. Zwraca, co poszlo nie tak, albo nullptr.
    const wchar_t* create(const std::wstring& raw) {
        const std::wstring n = clean(raw);
        if (const wchar_t* e = wrong(n)) return e;
        if ((int)list().size() >= MOST) return L"Jest już 20 profili, usuń któryś.";
        if (!store()) return L"Nie da się zapisać obecnego profilu w folderze programu.";
        const std::wstring old = active; active = n;
        if (!store()) { active = old; return L"Nie da się zapisać profilu pod tą nazwą."; }
        remember();
        return nullptr;
    }
    const wchar_t* rename(const std::wstring& raw) {
        const std::wstring n = clean(raw);
        if (n == active) return nullptr;
        if (!same(n, active)) if (const wchar_t* e = wrong(n)) return e;
        if (!store()) return L"Nie da się zapisać profilu w folderze programu.";
        if (!MoveFileW(file(active).c_str(), file(n).c_str())) return L"Nie udało się zmienić nazwy pliku.";
        active = n; remember();
        return nullptr;
    }
    // Usuwa aktywny i przechodzi na pierwszy z pozostalych; ostatniego nie da sie usunac.
    bool remove() {
        const std::wstring old = active; const auto v = list();
        for (const auto& n : v) if (!same(n, old) && use(n)) { DeleteFileW(file(old).c_str()); return true; }
        return false;
    }

private:
    static std::wstring dir() { return std::wstring(g_dir) + L"profile\\"; }
    static std::wstring file(const std::wstring& n) { return dir() + n + L".ini"; }
    static bool same(const std::wstring& a, const std::wstring& b) { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL; }
    // Nazwa jest nazwa pliku: bez znakow, ktorych Windows nie przyjmie, i bez nazw urzadzen.
    static std::wstring clean(const std::wstring& raw) {
        std::wstring n;
        for (const wchar_t c : raw) if (c >= 32 && !wcschr(L"\\/:*?\"<>|", c)) n += c;
        while (!n.empty() && n.front() == L' ') n.erase(0, 1);
        if (n.size() > LEN) n.resize(LEN);
        while (!n.empty() && (n.back() == L' ' || n.back() == L'.')) n.pop_back();
        for (const wchar_t* d : {L"CON", L"PRN", L"AUX", L"NUL"}) if (same(n, d)) return n + L"_";
        if (n.size() == 4 && (same(n.substr(0, 3), L"COM") || same(n.substr(0, 3), L"LPT")) && n[3] >= L'0' && n[3] <= L'9') return n + L"_";
        return n;
    }
    const wchar_t* wrong(const std::wstring& n) const {
        if (n.empty()) return L"Wpisz nazwę profilu.";
        if (same(n, active) || GetFileAttributesW(file(n).c_str()) != INVALID_FILE_ATTRIBUTES) return L"Profil o tej nazwie już istnieje.";
        return nullptr;
    }
};
static Profiles g_profiles;
