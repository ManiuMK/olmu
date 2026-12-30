// Mikrofon (otwarty tylko w czasie mowienia) i przycisk rozmowy: klawiatura albo kierownica.
#pragma once
#include <windows.h>
#include <mmsystem.h>
extern "C" {  // naglowki HID w MinGW tego nie robia
#include <hidusage.h>
#include <hidsdi.h>
}
#include <cmath>
#include <vector>

class Mic {
public:
    static constexpr int RATE = 16000;
    bool on() const { return in_ != nullptr; }
    bool start() {
        if (in_) return true;
        WAVEFORMATEX f{WAVE_FORMAT_PCM, 1, RATE, RATE * 2, 2, 16, 0};
        if (waveInOpen(&in_, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL)) { in_ = nullptr; return false; }
        pcm.clear(); heard_ = false; quiet_ = 0; floor_ = 1e9;
        for (int i = 0; i < N; i++) {
            hdr_[i] = {}; hdr_[i].lpData = (LPSTR)buf_[i]; hdr_[i].dwBufferLength = sizeof buf_[i];
            waveInPrepareHeader(in_, &hdr_[i], sizeof hdr_[i]); waveInAddBuffer(in_, &hdr_[i], sizeof hdr_[i]);
        }
        next_ = 0;
        waveInStart(in_);
        return true;
    }
    // Odbiera gotowe kawalki. Zwraca true, gdy po mowie nastala cisza (tryb bez trzymania przycisku).
    bool poll() {
        while (in_ && hdr_[next_].dwFlags & WHDR_DONE) {
            take(hdr_[next_]);
            hdr_[next_].dwFlags &= ~WHDR_DONE;
            waveInAddBuffer(in_, &hdr_[next_], sizeof hdr_[next_]);
            next_ = (next_ + 1) % N;
        }
        return heard_ && quiet_ > 1.1;
    }
    void stop() {
        if (!in_) return;
        poll();
        waveInReset(in_);
        for (int k = 0; k < N; k++) { WAVEHDR& h = hdr_[(next_ + k) % N]; if (h.dwBytesRecorded && h.dwFlags & WHDR_DONE) take(h); }
        for (auto& h : hdr_) waveInUnprepareHeader(in_, &h, sizeof h);
        waveInClose(in_); in_ = nullptr;
    }
    double seconds() const { return (double)pcm.size() / RATE; }
    std::vector<int16_t> pcm;

private:
    static constexpr int N = 8, CHUNK = RATE / 20;  // 50 ms
    HWAVEIN in_ = nullptr; WAVEHDR hdr_[N]; int16_t buf_[N][CHUNK]; int next_ = 0;
    bool heard_ = false; double quiet_ = 0, floor_ = 1e9;
    void take(const WAVEHDR& h) {
        const int16_t* p = (const int16_t*)h.lpData; const int n = (int)h.dwBytesRecorded / 2;
        if (n <= 0 || pcm.size() > RATE * 20) return;
        pcm.insert(pcm.end(), p, p + n);
        double e = 0; for (int i = 0; i < n; i++) e += (double)p[i] * p[i];
        e = std::sqrt(e / n);
        floor_ = std::fmin(floor_ * 1.02 + 1, e);  // tlo: wentylator, silnik z glosnikow
        const bool voice = e > std::fmax(250, floor_ * 2.5);
        if (voice) { heard_ = true; quiet_ = 0; } else quiet_ += (double)n / RATE;
    }
};

// Raw Input: dziala w tle i nie przejmuje kierownicy, wiec force feedback gry zostaje nietkniety.
class TalkButton {
public:
    int device = 0, button = 0;  // device: 0 = brak, 1 = klawiatura (button = kod klawisza), inaczej VID << 16 | PID kontrolera
    bool learning = false;
    bool down() const { return down_; }
    void listen(HWND h) {
        const bool on = device || learning;
        const DWORD fl = on ? RIDEV_INPUTSINK : RIDEV_REMOVE; const HWND t = on ? h : nullptr;
        const bool pad = learning || device > 1, key = learning || device == 1;
        RAWINPUTDEVICE d[4]; int n = 0;
        for (USHORT u : {(USHORT)4, (USHORT)5, (USHORT)8}) if (pad || registered_) d[n++] = {1, u, pad ? fl : (DWORD)RIDEV_REMOVE, pad ? t : nullptr};
        if (key || registered_) d[n++] = {1, 6, key ? fl : (DWORD)RIDEV_REMOVE, key ? t : nullptr};
        for (int i = 0; i < n; i++) RegisterRawInputDevices(&d[i], 1, sizeof d[i]);
        registered_ = on; down_ = false; baseHandle_ = nullptr;
    }
    // true = wlasnie nauczyl sie nowego przycisku
    bool input(HRAWINPUT hr) {
        alignas(8) BYTE b[1024]; UINT n = sizeof b;
        if (GetRawInputData(hr, RID_INPUT, b, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1) return false;
        const RAWINPUT& r = *(RAWINPUT*)b;
        if (r.header.dwType == RIM_TYPEKEYBOARD) {
            const int vk = r.data.keyboard.VKey; const bool press = !(r.data.keyboard.Flags & RI_KEY_BREAK);
            if (learning) {
                if (!press || vk == VK_ESCAPE || vk == VK_RETURN || vk >= 255) return false;
                device = 1; button = vk; learning = false; return true;
            }
            if (device == 1 && vk == button) down_ = press;
            return false;
        }
        if (r.header.dwType != RIM_TYPEHID) return false;
        const Pad* p = pad(r.header.hDevice);
        if (!p || (!learning && p->id != device)) return false;
        USAGE u[128]; ULONG cnt = 128;
        if (HidP_GetUsages(HidP_Input, HID_USAGE_PAGE_BUTTON, 0, u, &cnt, p->data, (PCHAR)r.data.hid.bRawData, r.data.hid.dwSizeHid) != HIDP_STATUS_SUCCESS) return false;
        if (!learning) { down_ = false; for (ULONG i = 0; i < cnt; i++) down_ |= u[i] == button; return false; }
        // Niektore kierownice maja przelaczniki wcisniete na stale: liczy sie dopiero nowy przycisk.
        if (baseHandle_ != r.header.hDevice) { baseHandle_ = r.header.hDevice; baseN_ = cnt; memcpy(base_, u, sizeof(USAGE) * cnt); return false; }
        for (ULONG i = 0; i < cnt; i++) {
            bool old = false; for (ULONG k = 0; k < baseN_; k++) old |= base_[k] == u[i];
            if (!old) { device = p->id; button = u[i]; learning = false; return true; }
        }
        return false;
    }
private:
    struct Pad { HANDLE h; int id; PHIDP_PREPARSED_DATA data; } pads_[8] = {}; int padN_ = 0;
    bool down_ = false, registered_ = false;
    HANDLE baseHandle_ = nullptr; USAGE base_[128]; ULONG baseN_ = 0;
    const Pad* pad(HANDLE h) {
        for (int i = 0; i < padN_; i++) if (pads_[i].h == h) return &pads_[i];
        RID_DEVICE_INFO info{}; info.cbSize = sizeof info; UINT n = sizeof info, size = 0;
        if (GetRawInputDeviceInfoW(h, RIDI_DEVICEINFO, &info, &n) == (UINT)-1 || GetRawInputDeviceInfoW(h, RIDI_PREPARSEDDATA, nullptr, &size) || !size) return nullptr;
        if (padN_ == 8) { for (auto& p : pads_) HeapFree(GetProcessHeap(), 0, p.data); padN_ = 0; }
        void* d = HeapAlloc(GetProcessHeap(), 0, size);
        if (!d || GetRawInputDeviceInfoW(h, RIDI_PREPARSEDDATA, d, &size) == (UINT)-1) { HeapFree(GetProcessHeap(), 0, d); return nullptr; }
        pads_[padN_] = {h, (int)(info.hid.dwVendorId << 16 | (info.hid.dwProductId & 0xFFFF)), (PHIDP_PREPARSED_DATA)d};
        return &pads_[padN_++];
    }
};
