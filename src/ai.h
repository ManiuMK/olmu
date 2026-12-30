// Zywe AI po stronie Windows: klucze, zapytanie HTTPS do Claude (api.anthropic.com) lub Groq (api.groq.com) i lokalna synteza mowy (ai\glos.exe).
// Wszystko w osobnym watku; silnik mowy startuje dopiero przy pierwszym zapytaniu i gasnie po 5 minutach ciszy.
#pragma once
#include <windows.h>
#include <wincrypt.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include "chat.h"

struct Speech { std::string text; int16_t* pcm = nullptr; int samples = 0; bool heard = false, check = false, part = false; int serial = 0; };  // part: dalszy ciag czytanej odpowiedzi

enum Provider { CLAUDE, GROQ, CLAUDE_PLAN, PROVIDERS };  // CLAUDE_PLAN: abonament, przez program Claude Code zalogowany przez uzytkownika
constexpr struct { const wchar_t *host, *path, *keyFile; const char* env; } SERVICE[PROVIDERS] = {
    {L"api.anthropic.com", L"/v1/messages", L"ai.key", "ANTHROPIC_API_KEY"},
    {L"api.groq.com", L"/openai/v1/chat/completions", L"groq.key", "GROQ_API_KEY"},
    {L"", L"", L"", ""}};
// `alt` to zapytanie do drugiego modelu, gdy pierwszy wyczerpal limit albo zostal wycofany; puste = brak.
struct AiJob { Provider provider = CLAUDE; std::string body, alt; bool fallbackHeader = false; bool wholeSystem = false, check = false; int serial = 0; const char *model = "opus", *model2 = "sonnet";  // check: tylko sprawdz Claude Code
               std::vector<int16_t> mic;   // zamiast pytania do AI: rozpoznaj mowe
               std::string say; };         // albo tylko przeczytaj ten tekst

class LiveAi {
public:
    enum Result : WPARAM { OK, NO_KEY, BAD_KEY, NO_CREDIT, OFFLINE, SILENT, NO_VOICE, LIMIT, GONE, NO_PLAN, HEARD, NO_EARS };
    wchar_t dir[MAX_PATH] = {};      // folder overlayu, z ukosnikiem
    bool testPlan = false;           // tylko do testow: nie czysc kluczy ze srodowiska
    int testPort = 0;                // tylko do testow: http://127.0.0.1:port zamiast prawdziwego API
    HWND notify = nullptr; UINT msg = 0;

    const char* volatile planUsed = nullptr;  // ktory model z abonamentu odpowiedzial ostatnio
    volatile LONG planMs = 0;                 // i ile to trwalo
    std::string lastError;           // ostatni powod niepowodzenia, do pokazania w menu; pisze watek AI przed wyslaniem wyniku

    void hush() { hush_ = true; }  // przestan przygotowywac dalszy ciag odpowiedzi
    void retryAll() { planMissing_ = nullptr; planUsed = nullptr; }  // po recznym wyborze modelu probujemy od nowa
    bool busy() const { return InterlockedCompareExchange(&busy_, 0, 0) != 0; }
    bool voiceInstalled() const { return GetFileAttributesW(path(L"ai\\glos.exe").c_str()) != INVALID_FILE_ATTRIBUTES && GetFileAttributesW(path(L"ai\\glos\\voice.bin").c_str()) != INVALID_FILE_ATTRIBUTES; }

    bool earsInstalled() const { return GetFileAttributesW(path(L"ai\\sluch\\tokens.txt").c_str()) != INVALID_FILE_ATTRIBUTES; }
    // Silnik sluchu laduje sie ok. sekundy: robimy to juz w chwili nacisniecia przycisku.
    void warmUp() { if (!busy() && ears_.proc == nullptr) { AiJob j; j.mic.assign(1600, 0); warm_ = true; ask(j); } }
    bool wasWarmUp() { const bool w = warm_; warm_ = false; return w; }

    // Klucz lezy w pliku zaszyfrowany przez Windows: odczyta go tylko to konto na tym komputerze.
    bool saveKey(Provider who, const wchar_t* text) {
        char k[256]; int n = 0;
        for (; *text && n < 255; text++) if (*text > 32 && *text < 127) k[n++] = (char)*text;
        k[n] = 0;
        DATA_BLOB in{(DWORD)n, (BYTE*)k}, out{};
        bool ok = false;
        if (n > 10 && CryptProtectData(&in, L"LMU Overlay", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
            const HANDLE h = CreateFileW(path(SERVICE[who].keyFile).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            DWORD put = 0;
            if (h != INVALID_HANDLE_VALUE) { ok = WriteFile(h, out.pbData, out.cbData, &put, nullptr) && put == out.cbData; CloseHandle(h); }
            LocalFree(out.pbData);
        }
        SecureZeroMemory(k, sizeof k);
        return ok;
    }
    void forgetKey(Provider who) { DeleteFileW(path(SERVICE[who].keyFile).c_str()); }
    bool hasKey(Provider who) const {
        if (who == CLAUDE_PLAN) return !claudeExe().empty();
        std::string k = key(who); const bool ok = !k.empty(); wipe(k); return ok; }

    void shutdown() { if (voice_.proc) TerminateProcess(voice_.proc, 0); if (ears_.proc) TerminateProcess(ears_.proc, 0); }  // przy zamykaniu overlaya

    // false = poprzednie zapytanie jeszcze trwa
    bool ask(const AiJob& job) {
        if (InterlockedCompareExchange(&busy_, 1, 0)) return false;
        job_ai_ = job;
        if (!thread_) {
            wake_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            thread_ = CreateThread(nullptr, 256 * 1024, run, this, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
        }
        SetEvent(wake_);
        return true;
    }

private:
    mutable volatile LONG busy_ = 0;
    bool warm_ = false; volatile bool hush_ = false;
    AiJob job_ai_; const char* volatile planMissing_ = nullptr;
    HANDLE thread_ = nullptr, wake_ = nullptr;

    std::wstring path(const wchar_t* f) const { return std::wstring(dir) + f; }
    static void wipe(std::string& s) { if (!s.empty()) SecureZeroMemory(&s[0], s.size()); s.clear(); }
    std::string key(Provider who) const {
        std::string k;
        const HANDLE h = CreateFileW(path(SERVICE[who].keyFile).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            BYTE b[2048]; DWORD n = 0; DATA_BLOB in, out{};
            if (ReadFile(h, b, sizeof b, &n, nullptr) && n) {
                in = {n, b};
                if (CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
                    k.assign((char*)out.pbData, out.cbData);
                    SecureZeroMemory(out.pbData, out.cbData); LocalFree(out.pbData);
                }
            }
            CloseHandle(h);
        }
        if (k.empty()) { char b[256]; const DWORD n = GetEnvironmentVariableA(SERVICE[who].env, b, 256); if (n && n < 256) k = b; }
        return k;
    }

    // Oficjalny program Claude Code: instalator kladzie go w .local\bin, npm jako claude.cmd na sciezce.
public:
    static std::wstring claudeExe() {
        wchar_t b[MAX_PATH];
        const DWORD n = GetEnvironmentVariableW(L"USERPROFILE", b, MAX_PATH);
        if (n && n < MAX_PATH) { const std::wstring p = std::wstring(b) + L"\\.local\\bin\\claude.exe"; if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p; }
        for (const wchar_t* f : {L"claude.exe", L"claude.cmd"}) { const DWORD k = SearchPathW(nullptr, f, nullptr, MAX_PATH, b, nullptr); if (k && k < MAX_PATH) return b; }
        return L"";
    }
private:
    // Uruchamia Claude Code i zbiera to, co wypisze. Logowaniem zajmuje sie wylacznie Claude Code; overlay nie widzi danych konta.
    bool runClaude(const std::wstring& exe, const wchar_t* args, const std::string& input, int seconds, std::string& r) const {
        const std::wstring work = path(L"ai\\claude");  // pusty folder, zeby nie wczytywal ustawien zadnego projektu
        CreateDirectoryW(path(L"ai").c_str(), nullptr); CreateDirectoryW(work.c_str(), nullptr);
        std::wstring cmd = L"\"" + exe + L"\" " + args;
        if (exe.size() > 4 && !_wcsicmp(exe.c_str() + exe.size() - 4, L".cmd")) cmd = L"cmd.exe /d /s /c \"" + cmd + L"\"";
        // Bez kluczy API w srodowisku: inaczej Claude Code obciazylby konto API zamiast abonamentu.
        std::wstring env;
        if (wchar_t* all = GetEnvironmentStringsW()) {
            for (const wchar_t* p = all; *p; p += wcslen(p) + 1)
                if (testPlan || (_wcsnicmp(p, L"ANTHROPIC_API_KEY=", 18) && _wcsnicmp(p, L"ANTHROPIC_AUTH_TOKEN=", 21))) env.append(p, wcslen(p) + 1);
            env += L'\0';
            FreeEnvironmentStringsW(all);
        }
        SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
        HANDLE ci = nullptr, wi = nullptr, ro = nullptr, co = nullptr;
        if (!CreatePipe(&ci, &wi, &sa, 1 << 16) || !CreatePipe(&ro, &co, &sa, 0)) return false;
        SetHandleInformation(wi, HANDLE_FLAG_INHERIT, 0); SetHandleInformation(ro, HANDLE_FLAG_INHERIT, 0);
        const HANDLE nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
        STARTUPINFOW si{}; si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = ci; si.hStdOutput = co; si.hStdError = co;  // bledy tez chcemy widziec
        PROCESS_INFORMATION pi{};
        const bool ok = CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS | CREATE_UNICODE_ENVIRONMENT, &env[0], work.c_str(), &si, &pi);
        CloseHandle(ci); CloseHandle(co); CloseHandle(nul);
        if (!ok) { CloseHandle(wi); CloseHandle(ro); return false; }
        const HANDLE job = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{}; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
        AssignProcessToJobObject(job, pi.hProcess);
        DWORD n = 0;
        if (!input.empty()) WriteFile(wi, input.data(), (DWORD)input.size(), &n, nullptr);
        CloseHandle(wi);
        for (int i = 0; i < seconds * 20; i++) {
            DWORD have = 0; char b[4096];
            if (!PeekNamedPipe(ro, nullptr, 0, nullptr, &have, nullptr)) break;  // program skonczyl
            if (have) { if (ReadFile(ro, b, have < sizeof b ? have : sizeof b, &n, nullptr)) r.append(b, n); continue; }
            if (WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0 && (!PeekNamedPipe(ro, nullptr, 0, nullptr, &have, nullptr) || !have)) break;
        }
        CloseHandle(ro); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); CloseHandle(job);
        return !r.empty();
    }
    // Czy Claude Code jest i czy ktos jest zalogowany. Nie zadaje pytan, wiec nie zuzywa limitow.
    Result checkPlan() const {
        const std::wstring exe = claudeExe();
        std::string r;
        if (exe.empty()) return NO_PLAN;
        if (!runClaude(exe, L"auth status", "", 20, r)) return OFFLINE;
        const char *p = r.data(), *e = p + r.size(), *end = nullptr;
        while (p < e && *p != '{') p++;
        const char* in = pitmenu::path(p, e, &end, "loggedIn");
        return !in ? OFFLINE : *in == 't' ? OK : BAD_KEY;
    }
    // Zapytanie w ramach abonamentu.
    Result plan(std::string& text) {
        const std::wstring exe = claudeExe();
        if (exe.empty()) return NO_PLAN;
        CreateDirectoryW(path(L"ai").c_str(), nullptr); CreateDirectoryW(path(L"ai\\claude").c_str(), nullptr);
        const HANDLE rf = CreateFileW(path(L"ai\\claude\\zasady.txt").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        DWORD n = 0;
        if (rf == INVALID_HANDLE_VALUE) return OFFLINE;
        const char* rules = job_ai_.wholeSystem ? chat::rules() : banter::rules();
        WriteFile(rf, rules, (DWORD)strlen(rules), &n, nullptr); CloseHandle(rf);
        // Opus nie w kazdym planie jest dostepny: wtedy pytamy drugi model i zapamietujemy, ktorego nie ma.
        for (const char* m : {job_ai_.model, job_ai_.model2}) {
            if (planMissing_ && !strcmp(m, planMissing_)) continue;
            const ULONGLONG t0 = GetTickCount64();
            std::string r;
            const std::wstring args = std::wstring(L"-p --model ") + std::wstring(m, m + strlen(m)) + L" --effort low" + (job_ai_.wholeSystem ? L" --tools \"WebSearch\" --allowedTools \"WebSearch\"" : L" --tools \"\"") + L" --system-prompt-file zasady.txt --strict-mcp-config --no-session-persistence --output-format json";
            const bool ran = runClaude(exe, args.c_str(), job_ai_.body, 60, r);
            text = banter::planReply(r.data(), r.size(), job_ai_.wholeSystem ? banter::LONG : banter::SHORT);
            if (!text.empty()) {
                if (m != job_ai_.model && !planMissing_) planMissing_ = job_ai_.model;
                planMs = (LONG)(GetTickCount64() - t0); planUsed = m;
                return OK;
            }
            lastError = ran ? banter::planError(r.data(), r.size()) : "Claude Code nie odpowiedzial w ciagu minuty.";
        }
        return NO_PLAN;
    }

    Result http(const std::string& body, std::string& text) {
        const Provider who = job_ai_.provider;
        std::string k = key(who);
        if (k.empty()) return NO_KEY;
        std::wstring head = L"content-type: application/json\r\n";
        head += who == GROQ ? L"authorization: Bearer " : L"anthropic-version: 2026-10-21\r\nx-api-key: ";
        head += std::wstring(k.begin(), k.end()) + L"\r\n";
        if (job_ai_.fallbackHeader) head += L"anthropic-beta: server-side-fallback-2026-07-01\r\n";
        wipe(k);
        std::string r; DWORD status = 0;
        HINTERNET ses = WinHttpOpen(L"LMU-Overlay", testPort ? WINHTTP_ACCESS_TYPE_NO_PROXY : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
        if (ses) WinHttpSetTimeouts(ses, 5000, 5000, 5000, 25000);
        HINTERNET con = ses ? WinHttpConnect(ses, testPort ? L"127.0.0.1" : SERVICE[who].host, (INTERNET_PORT)(testPort ? testPort : 443), 0) : nullptr;
        HINTERNET req = con ? WinHttpOpenRequest(con, L"POST", SERVICE[who].path, nullptr, nullptr, nullptr, testPort ? 0 : WINHTTP_FLAG_SECURE) : nullptr;
        if (req && WinHttpSendRequest(req, head.c_str(), (DWORD)-1, (void*)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0) && WinHttpReceiveResponse(req, nullptr)) {
            DWORD sz = sizeof status, got = 0; char b[4096];
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &sz, nullptr);
            while (r.size() < 512 * 1024 && WinHttpReadData(req, b, sizeof b, &got) && got) r.append(b, got);
        }
        SecureZeroMemory(&head[0], head.size() * sizeof(wchar_t));
        if (req) WinHttpCloseHandle(req);
        if (con) WinHttpCloseHandle(con);
        if (ses) WinHttpCloseHandle(ses);
        if (status != 200) lastError = status ? "Serwer AI: kod " + std::to_string(status) + ". " + r.substr(0, 200) : "Brak polaczenia z serwerem AI.";
        if (status == 401 || status == 403) return BAD_KEY;
        if (status == 402) return NO_CREDIT;
        if (status == 429) return LIMIT;
        if (status == 404 || status == 400) return GONE;  // np. model wycofany
        if (status != 200) return OFFLINE;  // brak sieci, limit albo przeciazenie: sprobujemy przy nastepnej okazji
        const size_t most = job_ai_.wholeSystem ? banter::LONG : banter::SHORT;
        text = who == GROQ ? banter::groqReply(r.data(), r.size(), most) : banter::reply(r.data(), r.size(), most);
        return text.empty() ? SILENT : OK;
    }

    // Program pomocniczy ze stalym polaczeniem: linia (albo dzwiek) na wejscie, linia na wyjscie.
    // Sciezki wzgledne, bo z polskimi znakami w pelnej sciezce modele sobie nie radza.
    struct Helper {
        HANDLE proc = nullptr, job = nullptr, in = nullptr, out = nullptr;
        bool start(const std::wstring& dir, const wchar_t* args) {
            if (proc && WaitForSingleObject(proc, 0) == WAIT_TIMEOUT) return true;
            stop();
            SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
            HANDLE ci = nullptr, co = nullptr;
            if (!CreatePipe(&ci, &in, &sa, 1 << 20) || !CreatePipe(&out, &co, &sa, 0)) return false;
            SetHandleInformation(in, HANDLE_FLAG_INHERIT, 0); SetHandleInformation(out, HANDLE_FLAG_INHERIT, 0);
            const HANDLE nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
            STARTUPINFOW si{}; si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = ci; si.hStdOutput = co; si.hStdError = nul;
            PROCESS_INFORMATION pi{};
            std::wstring cmd = std::wstring(L"glos.exe ") + args;
            CreateDirectoryW((dir + L"\\out").c_str(), nullptr);
            const bool ok = CreateProcessW((dir + L"\\glos.exe").c_str(), &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, dir.c_str(), &si, &pi);
            CloseHandle(ci); CloseHandle(co); CloseHandle(nul);
            if (!ok) { stop(); return false; }
            CloseHandle(pi.hThread);
            proc = pi.hProcess;
            job = CreateJobObjectW(nullptr, nullptr);  // zamyka sie razem z overlayem, nawet po awarii
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{}; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
            AssignProcessToJobObject(job, proc);
            return true;
        }
        void stop() {
            if (proc) { TerminateProcess(proc, 0); CloseHandle(proc); }
            for (HANDLE* h : {&job, &in, &out}) { if (*h) CloseHandle(*h); *h = nullptr; }
            proc = nullptr;
        }
        bool ask(const void* data, size_t size, std::string& line) {
            DWORD n = 0;
            for (size_t at = 0; at < size; at += n) if (!WriteFile(in, (const char*)data + at, (DWORD)(size - at), &n, nullptr) || !n) return false;
            line.clear();
            for (int i = 0; i < 1000 && line.find('\n') == std::string::npos; i++) {  // najwyzej 20 s
                DWORD have = 0; char b[600];
                if (!PeekNamedPipe(out, nullptr, 0, nullptr, &have, nullptr)) return false;
                if (!have) { Sleep(20); continue; }
                if (ReadFile(out, b, have < sizeof b ? have : sizeof b, &n, nullptr)) line.append(b, n);
            }
            const size_t end = line.find_first_of("\r\n");
            if (end == std::string::npos) { stop(); return false; }
            line.resize(end);
            return true;
        }
    } voice_, ears_;
    bool startVoice() { return voice_.start(path(L"ai"), L""); }

    bool speak(Speech& s, const std::string& text) {
        if (!startVoice()) return false;
        const std::string line = text + "\n"; DWORD n = 0;
        std::string name;
        if (!voice_.ask(line.data(), line.size(), name)) return false;
        const size_t slash = name.find_last_of("\\/");
        const std::string base = slash == std::string::npos ? name : name.substr(slash + 1);
        const std::wstring file = path(L"ai\\out\\") + std::wstring(base.begin(), base.end());
        const HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        const DWORD size = GetFileSize(h, nullptr);
        if (size > 44 && size < 3000000) {
            BYTE hd[44]; s.samples = (int)(size - 44) / 2;
            s.pcm = (int16_t*)HeapAlloc(GetProcessHeap(), 0, size);
            if (!s.pcm || !ReadFile(h, hd, 44, &n, nullptr) || !ReadFile(h, s.pcm, s.samples * 2, &n, nullptr)) s.samples = 0;
        }
        CloseHandle(h);
        DeleteFileW(file.c_str());
        // Glosnosc taka sama jak w nagraniach.
        double sum = 0; int cnt = 0, top = 1;
        for (int i = 0; i < s.samples; i++) { const int a = std::abs(s.pcm[i]); if (a > top) top = a; }
        for (int i = 0; i < s.samples; i++) if (std::abs(s.pcm[i]) > top / 20) { sum += (double)s.pcm[i] * s.pcm[i]; cnt++; }
        if (cnt) { const double g = std::fmin(0.16 * 32768 / std::sqrt(sum / cnt), 0.95 * 32767 / top); for (int i = 0; i < s.samples; i++) s.pcm[i] = (int16_t)(s.pcm[i] * g); }
        return s.samples > 0;
    }
    void loop() {
        for (;;) {
            if (WaitForSingleObject(wake_, voice_.proc || ears_.proc ? 300000 : INFINITE) == WAIT_TIMEOUT) { voice_.stop(); ears_.stop(); continue; }
            Speech* s = new Speech;
            Result r = OK;
            lastError.clear(); hush_ = false;
            if (job_ai_.check) {
                s->check = true; r = checkPlan();
                job_ai_ = AiJob(); InterlockedExchange(&busy_, 0); PostMessageW(notify, msg, r, (LPARAM)s);
                continue;
            }
            const bool voice = voiceInstalled() && startVoice();  // laduje sie w czasie, gdy czekamy na odpowiedz
            if (!job_ai_.mic.empty()) {
                s->heard = true;
                const std::string head = std::to_string(job_ai_.mic.size()) + "\n";
                std::string data = head; data.append((const char*)job_ai_.mic.data(), job_ai_.mic.size() * 2);
                r = ears_.start(path(L"ai"), L"sluch") && ears_.ask(data.data(), data.size(), s->text) ? HEARD : NO_EARS;
            } else if (!job_ai_.say.empty()) {
                s->text = job_ai_.say;
            } else {
                r = job_ai_.provider == CLAUDE_PLAN ? plan(s->text) : http(job_ai_.body, s->text);
                if ((r == LIMIT || r == GONE) && !job_ai_.alt.empty()) r = http(job_ai_.alt, s->text);
            }
            const std::vector<std::string> say = job_ai_.wholeSystem ? chat::pieces(s->text) : std::vector<std::string>{s->text};
            if (r == OK && !(voice && !say.empty() && speak(*s, say[0]))) r = NO_VOICE;
            const int serial = s->serial = job_ai_.serial;
            if (r == OK && say.size() > 1) {
                PostMessageW(notify, msg, r, (LPARAM)s);
                for (size_t i = 1; i < say.size() && !hush_; i++) {
                    s = new Speech; s->part = true; s->serial = serial; s->text = say[i];
                    if (!speak(*s, say[i])) { delete s; break; }
                    PostMessageW(notify, msg, OK, (LPARAM)s);
                }
                job_ai_ = AiJob(); InterlockedExchange(&busy_, 0);
                continue;
            }
            job_ai_ = AiJob();
            InterlockedExchange(&busy_, 0);
            PostMessageW(notify, msg, r, (LPARAM)s);
        }
    }
    static DWORD WINAPI run(void* self) { ((LiveAi*)self)->loop(); return 0; }
};
