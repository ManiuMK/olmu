// Aktualizacje: sprawdza najnowsze wydanie w GitHub, a po zgodzie pobiera instalator, sprawdza go i uruchamia.
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <shellapi.h>
#include <winhttp.h>
#include "release.h"
#include "version.h"

class Updater {
public:
    enum Event : WPARAM { NEWER = 1, CURRENT, FAILED, READY, BAD_FILE };
    HWND notify = nullptr; UINT msg = 0;
    int testPort = 0;                // tylko do testow: http://127.0.0.1:port
    Release found;                   // wazne po NEWER
    std::wstring file;               // wazne po READY
    enum Phase : LONG { IDLE, CHECKING, LOADING };
    volatile LONG phase = IDLE, percent = 0;   // do pokazania postepu
    bool asked = false;              // sprawdzenie na zyczenie: pokaz tez "masz najnowsza"

    bool check(bool byUser) { return start(false, byUser); }
    bool download() { return start(true, true); }

private:
    volatile LONG busy_ = 0; bool get_ = false;
    bool start(bool get, bool byUser) {
        if (InterlockedCompareExchange(&busy_, 1, 0)) return false;
        get_ = get; asked = byUser; percent = 0; phase = get ? LOADING : CHECKING;
        const HANDLE t = CreateThread(nullptr, 256 * 1024, run, this, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
        if (!t) { phase = IDLE; busy_ = 0; return false; }
        CloseHandle(t);
        return true;
    }
    static DWORD WINAPI run(void* self) {
        auto* u = (Updater*)self;
        const Event e = u->get_ ? u->fetch() : u->look();
        u->phase = IDLE;
        InterlockedExchange(&u->busy_, 0);
        PostMessageW(u->notify, u->msg, e, 0);
        return 0;
    }
    // Pobiera adres do pamieci albo do pliku; przekierowania obsluguje WinHTTP (tylko https -> https).
    bool http(const std::wstring& url, std::string* mem, HANDLE out, std::string* hash) {
        wchar_t host[256] = {}, path[2048] = {}; URL_COMPONENTS c{}; c.dwStructSize = sizeof c;
        c.lpszHostName = host; c.dwHostNameLength = 255; c.lpszUrlPath = path; c.dwUrlPathLength = 2047;
        if (!WinHttpCrackUrl(url.c_str(), 0, 0, &c)) return false;
        const bool https = c.nScheme == INTERNET_SCHEME_HTTPS;
        if (!https && !testPort) return false;
        HINTERNET ses = WinHttpOpen(L"LMU-Overlay/" LMU_VERSION, testPort ? WINHTTP_ACCESS_TYPE_NO_PROXY : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
        if (ses) WinHttpSetTimeouts(ses, 8000, 8000, 8000, 30000);
        HINTERNET con = ses ? WinHttpConnect(ses, host, c.nPort, 0) : nullptr;
        HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", path, nullptr, nullptr, nullptr, https ? WINHTTP_FLAG_SECURE : 0) : nullptr;
        BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE hs = nullptr;
        bool ok = false;
        if (req && WinHttpSendRequest(req, L"accept: application/octet-stream, application/vnd.github+json", (DWORD)-1, nullptr, 0, 0, 0) && WinHttpReceiveResponse(req, nullptr)) {
            DWORD status = 0, sz = sizeof status, got = 0, put = 0; char b[32768];
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &sz, nullptr);
            ok = status == 200;
            DWORD size = 0; sz = sizeof size;
            WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &size, &sz, nullptr);
            if (hash) { BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0); BCryptCreateHash(alg, &hs, nullptr, 0, nullptr, 0, 0); }
            for (size_t total = 0; ok && total < 400u * 1024 * 1024;) {
                if (!WinHttpReadData(req, b, sizeof b, &got)) { ok = false; break; }
                if (!got) break;
                total += got;
                if (size) percent = (LONG)(total * 100 / size);
                if (mem) { mem->append(b, got); ok = mem->size() < 4 * 1024 * 1024; }
                if (out) ok = WriteFile(out, b, got, &put, nullptr) && put == got;
                if (hs) BCryptHashData(hs, (PUCHAR)b, got, 0);
            }
            if (hs) {
                UCHAR d[32]; char hex[65];
                if (BCryptFinishHash(hs, d, 32, 0) == 0) { for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", d[i]); *hash = hex; }
            }
        }
        if (hs) BCryptDestroyHash(hs);
        if (alg) BCryptCloseAlgorithmProvider(alg, 0);
        for (HINTERNET h : {req, con, ses}) if (h) WinHttpCloseHandle(h);
        return ok;
    }
    static std::wstring wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }  // adresy sa w ASCII
    std::string base() const { return "http://127.0.0.1:" + std::to_string(testPort) + "/"; }
    Event look() {
        std::string j; Release r;
        if (!http(testPort ? wide(base() + "latest") : L"https://api.github.com/repos/ManiuMK/olmu/releases/latest", &j, nullptr, nullptr)) return FAILED;
        if (!release::parse(j.data(), j.size(), r, testPort ? base().c_str() : release::TRUSTED)) return FAILED;
        if (release::compare(r.version.c_str(), LMU_VERSION) <= 0) return CURRENT;
        found = r;
        return NEWER;
    }
    Event fetch() {
        wchar_t tmp[MAX_PATH]; const DWORD n = GetTempPathW(MAX_PATH, tmp);
        if (!n || n > MAX_PATH - 60) return FAILED;
        file = std::wstring(tmp) + L"LMU-Overlay-Setup-" + wide(found.version) + L".exe";
        const HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return FAILED;
        std::string sum;
        const bool ok = http(wide(found.url), nullptr, h, &sum);
        CloseHandle(h);
        if (ok && sum == found.sha256) return READY;
        DeleteFileW(file.c_str());
        return ok ? BAD_FILE : FAILED;
    }
};
