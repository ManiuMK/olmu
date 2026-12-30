// Glos inzyniera (nagrania z exe, zapasowo synteza Windows) i sygnal LIFT. Osobny watek, zeby nigdy nie wstrzymac rysowania.
// Dzwiek jest otwierany tylko na czas mowienia; w ciszy watek spi.
#pragma once
#include <windows.h>
#include <initguid.h>
#include <sapi.h>
#include <mmsystem.h>
#include <cmath>
#include <cstdio>
#include "mixer.h"

class Voice {
public:
    enum State : LONG { NO_POLISH_VOICE = 1 };
    int volume = 90, rate = 1;          // rate: tempo glosu Windows; ustawic przed pierwszym say()
    volatile bool radio = true, useWindows = false, hold = false;
    volatile int tone = 1;              // ton nagran w poltonach
    wchar_t logPath[MAX_PATH] = {};     // niepuste = zapisuj komunikaty (diagnostyka)

    void say(const wchar_t* text, bool urgent, HWND notify, UINT msg) {
        AcquireSRWLockExclusive(&lock_);
        Item& it = q_[(head_ + count_) % N];
        if (count_ < N) { count_++; wcsncpy(it.text, text, 359); it.text[359] = 0; it.urgent = urgent; }
        ReleaseSRWLockExclusive(&lock_);
        notify_ = notify; msg_ = msg;
        if (!pack_.count()) {
            const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(20), RT_RCDATA);  // Windows wczytuje z exe tylko uzywane fragmenty
            if (r) pack_.open(LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r));
        }
        if (!thread_) {
            wake_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            thread_ = CreateThread(nullptr, 256 * 1024, run, this, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
        }
        SetEvent(wake_);
    }

    // Gotowy dzwiek (zywe AI). Przejmuje pamiec; false = poprzedni jeszcze gra i ten przepada.
    bool sayPcm(int16_t* pcm, int samples, const wchar_t* text, HWND notify, UINT msg) {
        AcquireSRWLockExclusive(&lock_);
        const bool ok = !nextPcm_ && !livePcm_;
        if (ok) { nextPcm_ = pcm; nextSamples_ = samples; }
        ReleaseSRWLockExclusive(&lock_);
        if (!ok) { HeapFree(GetProcessHeap(), 0, pcm); return false; }
        say(text, false, notify, msg);
        return true;
    }

    void note(const wchar_t* t) { log(t); }

    // Ciche klikniecie na poczatku i koncu nagrywania pytania.
    void blip(bool up) { play(up ? 1 : 2, up ? 880 : 620, 60, 9000); }
    // Krotki, wysoki sygnal LIFT.
    void beep() {
        const ULONGLONG now = GetTickCount64();
        if (now - beepAt_ < 1500) return;  // drganie odleglosci na granicy nie moze dac dwoch sygnalow
        beepAt_ = now;
        log(L"[sygnał LIFT]");
        play(0, 1320, 130, 20000);
    }

private:
    // Dzwieki liczymy raz i trzymamy w pamieci.
    void play(int slot, int hz, int ms, int loud) {
        static BYTE wavs[3][44 + RATE / 1000 * 130 * 2];
        static bool built[3];
        BYTE* wav = wavs[slot];
        if (!built[slot]) {
            built[slot] = true;
            const DWORD data = RATE / 1000 * ms * 2;
            const auto put = [&](int at, DWORD v, int n) { for (int i = 0; i < n; i++) wav[at + i] = (BYTE)(v >> 8 * i); };
            memcpy(wav, "RIFF", 4); put(4, data + 36, 4); memcpy(wav + 8, "WAVEfmt ", 8); put(16, 16, 4); put(20, 1, 2); put(22, 1, 2);
            put(24, RATE, 4); put(28, RATE * 2, 4); put(32, 2, 2); put(34, 16, 2); memcpy(wav + 36, "data", 4); put(40, data, 4);
            const int n = data / 2;
            for (int i = 0; i < n; i++) {
                const double env = std::fmin(1, std::fmin(i, n - i) / (RATE * 0.004));  // bez trzasku na poczatku i koncu
                put(44 + i * 2, (DWORD)(int)(std::sin(i * 2 * 3.14159265 * hz / RATE) * env * loud * volume / 100) & 0xFFFF, 2);
            }
        }
        PlaySoundW((LPCWSTR)wav, nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
    static constexpr int N = 12, RATE = 44100;
    int16_t *nextPcm_ = nullptr, *livePcm_ = nullptr; int nextSamples_ = 0;
    struct Item { wchar_t text[360]; bool urgent; } q_[N];
    int head_ = 0, count_ = 0;
    SRWLOCK lock_ = SRWLOCK_INIT;
    ULONGLONG beepAt_ = 0;
    HANDLE thread_ = nullptr, wake_ = nullptr;
    HWND notify_ = nullptr; UINT msg_ = 0;
    ISpVoice *calm_ = nullptr, *alert_ = nullptr;  // drugi glos ma wyzszy priorytet: wchodzi w slowo, potem pierwszy konczy

    ClipPack pack_; Mixer mix_;
    HWAVEOUT out_ = nullptr;
    static constexpr int BUFS = 4, FRAMES = Mixer::RATE / 25;  // 4 x 40 ms
    WAVEHDR hdr_[BUFS] = {}; int16_t pcm_[BUFS][FRAMES];
    enum { SAPI_OFF, SAPI_READY, SAPI_NONE } sapi_ = SAPI_OFF;

    void startAudio() {
        if (out_) return;
        WAVEFORMATEX f{WAVE_FORMAT_PCM, 1, Mixer::RATE, Mixer::RATE * 2, 2, 16, 0};
        const MMRESULT e = waveOutOpen(&out_, WAVE_MAPPER, &f, (DWORD_PTR)wake_, 0, CALLBACK_EVENT);
        if (e) { out_ = nullptr; wchar_t t[40]; _snwprintf(t, 40, L"[brak dźwięku, błąd %u]", e); log(t); return; }
        for (int i = 0; i < BUFS; i++) {
            hdr_[i] = {}; hdr_[i].lpData = (LPSTR)pcm_[i]; hdr_[i].dwBufferLength = sizeof pcm_[i];
            waveOutPrepareHeader(out_, &hdr_[i], sizeof hdr_[i]);
            hdr_[i].dwFlags |= WHDR_DONE;
        }
        mix_.warmUp();
    }
    void stopAudio() {
        waveOutReset(out_);
        for (auto& h : hdr_) waveOutUnprepareHeader(out_, &h, sizeof h);
        waveOutClose(out_); out_ = nullptr;
    }
    // Uzupelnia wolne bufory. false = wszystko juz wybrzmialo.
    bool feed() {
        bool busy = false;
        for (int i = 0; i < BUFS; i++) {
            if ((hdr_[i].dwFlags & WHDR_DONE) && mix_.active()) {
                mix_.render(pcm_[i], FRAMES);
                hdr_[i].dwFlags &= ~WHDR_DONE;
                if (waveOutWrite(out_, &hdr_[i], sizeof hdr_[i])) return false;  // np. odlaczono sluchawki
            }
            busy |= !(hdr_[i].dwFlags & WHDR_DONE);
        }
        return busy || mix_.active();
    }

    void log(const wchar_t* t) {
        if (!logPath[0]) return;
        const HANDLE h = CreateFileW(logPath, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return;
        char b[1200]; DWORD put;
        int n = sprintf(b, "%10.2f  ", GetTickCount64() / 1000.0);
        n += WideCharToMultiByte(CP_UTF8, 0, t, -1, b + n, 1100, nullptr, nullptr) - 1;
        b[n++] = '\r'; b[n++] = '\n';
        WriteFile(h, b, n, &put, nullptr);
        CloseHandle(h);
    }

    // Glosy klasyczne i te doinstalowane w Ustawieniach Windows ("OneCore") sa w dwoch roznych miejscach rejestru.
    // Bierzemy pierwszy polski, ktory naprawde da sie uruchomic.
    bool findPolish() {
        for (const wchar_t* cat : {L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\Voices", L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech_OneCore\\Voices"}) {
            ISpObjectTokenCategory* c = nullptr; IEnumSpObjectTokens* e = nullptr; ISpObjectToken* t = nullptr;
            if (FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL, IID_ISpObjectTokenCategory, (void**)&c))) continue;
            if (SUCCEEDED(c->SetId(cat, FALSE)) && SUCCEEDED(c->EnumTokens(L"Language=415", nullptr, &e)) && e) {
                while (!alert_ && e->Next(1, &t, nullptr) == S_OK && t) {
                    calm_ = make(t, SPVPRI_NORMAL);
                    alert_ = calm_ ? make(t, SPVPRI_ALERT) : nullptr;
                    log(alert_ ? L"[polski głos gotowy]" : L"[polski głos jest, ale nie daje się uruchomić]");
                    if (!alert_ && calm_) { calm_->Release(); calm_ = nullptr; }
                    t->Release(); t = nullptr;
                }
                e->Release();
            }
            c->Release();
            if (alert_) return true;
        }
        return false;
    }
    ISpVoice* make(ISpObjectToken* token, SPVPRIORITY pri) const {
        ISpVoice* v = nullptr;
        if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, (void**)&v))) return nullptr;
        if (FAILED(v->SetVoice(token))) { v->Release(); return nullptr; }
        v->SetPriority(pri);
        v->SetVolume((USHORT)volume);
        v->SetRate(rate + (pri == SPVPRI_ALERT ? 2 : 0));
        return v;
    }
    void speakWindows(const Item& it) {
        if (sapi_ == SAPI_OFF) {
            CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            sapi_ = findPolish() ? SAPI_READY : SAPI_NONE;
            if (sapi_ == SAPI_NONE) log(L"[brak polskiego głosu w systemie]");
            if (sapi_ == SAPI_NONE && useWindows) PostMessageW(notify_, msg_, NO_POLISH_VOICE, 0);
        }
        if (sapi_ != SAPI_READY) return;
        const HRESULT hr = it.urgent ? alert_->Speak(it.text, SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, nullptr)
                                     : calm_->Speak(it.text, SPF_ASYNC | SPF_IS_NOT_XML, nullptr);
        if (FAILED(hr)) { wchar_t e[40]; _snwprintf(e, 40, L"[błąd mowy %08lx]", (unsigned long)hr); log(e); }
    }
    void loop() {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);  // glos nie moze sie zacinac, a pracy jest malo
        for (;; WaitForSingleObject(wake_, out_ ? 200 : INFINITE)) {
            Item it;
            for (;;) {
                AcquireSRWLockExclusive(&lock_);
                const bool any = count_ > 0;
                if (any) { it = q_[head_]; head_ = (head_ + 1) % N; count_--; }
                ReleaseSRWLockExclusive(&lock_);
                if (!any) break;
                log(it.text);
                Clip c = useWindows ? Clip{} : pack_.find(it.text);
                AcquireSRWLockExclusive(&lock_);
                if (nextPcm_ && !c.data) { c = {(const uint8_t*)nextPcm_, (uint32_t)nextSamples_, true}; livePcm_ = nextPcm_; nextPcm_ = nullptr; }
                ReleaseSRWLockExclusive(&lock_);
                if (c.data) mix_.play(c, it.urgent);
                // Brak nagrania albo wybrany glos Windows, ktorego nie ma: probujemy drugiego sposobu.
                else { speakWindows(it); if (sapi_ == SAPI_NONE) mix_.play(pack_.find(it.text), it.urgent); }
            }
            mix_.radio = radio; mix_.tone = tone; mix_.volume = volume; mix_.hold = hold;
            if (mix_.active()) startAudio();
            if (out_ && !feed()) stopAudio();
            if (!out_ && livePcm_) {  // zagrane do konca: oddajemy pamiec
                mix_ = Mixer();
                HeapFree(GetProcessHeap(), 0, livePcm_);
                AcquireSRWLockExclusive(&lock_); livePcm_ = nullptr; ReleaseSRWLockExclusive(&lock_);
            }
            if (!out_ && mix_.active()) mix_ = Mixer();  // brak karty dzwiekowej: nie zbieramy zaleglosci na pozniej
        }
    }
    static DWORD WINAPI run(void* self) { ((Voice*)self)->loop(); return 0; }
};
