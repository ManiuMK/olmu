// Odtwarzanie nagran inzyniera: rozpakowanie, ton, efekt radia i pierwszenstwo pilnych zdan. Bez zaleznosci od Windows.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

struct Clip { const uint8_t* data = nullptr; uint32_t samples = 0; bool pcm = false; };  // pcm: surowe 16 bitow (zywe AI)

// src/voice.pak: "LMUV1\0\0\0", liczba, potem {skrot zdania, pozycja, liczba probek} rosnaco wg skrotu, potem IMA ADPCM.
class ClipPack {
    const uint8_t* p_ = nullptr; size_t size_ = 0; uint32_t n_ = 0;
    uint32_t u32(size_t at) const { uint32_t v; std::memcpy(&v, p_ + at, 4); return v; }
public:
    void open(const void* data, size_t size) {
        p_ = (const uint8_t*)data; size_ = size; n_ = 0;
        if (!p_ || size < 12 || std::memcmp(p_, "LMUV1", 6)) return;
        const uint32_t n = u32(8);
        if (12 + (uint64_t)n * 12 <= size) n_ = n;
    }
    uint32_t count() const { return n_; }
    static uint32_t key(const wchar_t* t) {
        uint32_t h = 2166136261u;
        for (; *t; t++) { h = (h ^ (*t & 255)) * 16777619u; h = (h ^ (*t >> 8 & 255)) * 16777619u; }
        return h;
    }
    Clip find(const wchar_t* text) const {
        const uint32_t k = key(text);
        uint32_t lo = 0, hi = n_;
        while (lo < hi) { const uint32_t m = (lo + hi) / 2; if (u32(12 + m * 12) < k) lo = m + 1; else hi = m; }
        if (lo == n_ || u32(12 + lo * 12) != k) return {};
        const uint32_t off = u32(16 + lo * 12), n = u32(20 + lo * 12);
        return (uint64_t)off + (n + 1) / 2 <= size_ ? Clip{p_ + off, n, false} : Clip{};
    }
};

class Mixer {
public:
    static constexpr int RATE = 22050;
    static constexpr int TAIL = 2;  // sekundy ciszy po ostatnim slowie: karta zdazy wszystko odegrac, a nastepne "po lewej" rusza bez zwloki
    bool radio = true;
    double tone = 1;       // poltony wzgledem oryginalnego glosu; nagrania sa przygotowane pod +1
    int volume = 90;
    bool hold = false;     // kierowca mowi do mikrofonu: zwykle zdania czekaja, pilne nie

    // Pilne (auto przy boku) wchodzi od razu, reszta czeka w kolejce i po nim konczy zdanie.
    bool play(const Clip& c, bool urgent) {
        if (!c.data) return false;
        if (urgent) { alert_.start(c); return true; }
        if (count_ == N) return false;
        q_[(head_ + count_++) % N] = c;
        return true;
    }
    void cut() {  // kierowca wchodzi w slowo: przerywa rozmowe, ale nie komunikaty inzyniera
        if (calm_.on() && calm_.c.pcm) calm_.live = false;
        int k = 0;
        for (int i = 0; i < count_; i++) { const Clip c = q_[(head_ + i) % N]; if (!c.pcm) q_[(head_ + k++) % N] = c; }
        count_ = k;
    }
    void warmUp() { gap_ = RATE / 7; }  // chwila ciszy na rozruch karty lub sluchawek; pilne zdania nie czekaja
    bool active() const { return alert_.on() || calm_.on() || count_ > 0 || tail_ > 0; }

    void render(int16_t* out, int n) {
        const double step = std::pow(2.0, tone / 12);
        for (int i = 0; i < n; i++) {
            double x = 0;
            if (alert_.on()) x = alert_.next(step);
            else if (hold) {}
            else if (gap_ > 0) gap_--;
            else if (calm_.on()) { x = calm_.next(step); if (!calm_.on()) gap_ = RATE / 9; }
            else if (count_) { calm_.start(q_[head_]); head_ = (head_ + 1) % N; count_--; }
            tail_ = alert_.on() || calm_.on() ? RATE * TAIL : tail_ > 0 ? tail_ - 1 : 0;
            if (radio) x = effect(x);
            x *= volume / 100.0;
            out[i] = (int16_t)(std::fmax(-1, std::fmin(1, x)) * 32767);
        }
    }

private:
    struct Voice {
        Clip c; uint32_t pos = 0; int pred = 0, idx = 0; double frac = 0, a = 0, b = 0; bool live = false;
        bool on() const { return live; }
        void start(const Clip& clip) { c = clip; pos = 0; pred = idx = 0; frac = 1; a = b = 0; live = true; }
        double next(double step) {
            while (frac >= 1) {
                frac -= 1; a = b;
                if (pos >= c.samples) { live = false; return 0; }
                b = decode() / 32768.0;
            }
            const double v = a + (b - a) * frac;
            frac += step;
            return v;
        }
        int decode() {
            if (c.pcm) { int16_t v; std::memcpy(&v, c.data + pos++ * 2, 2); return v; }
            static const int16_t STEP[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
            static const int8_t IDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
            const int n = c.data[pos / 2] >> (pos & 1 ? 4 : 0) & 15, st = STEP[idx];
            pos++;
            int d = st >> 3;
            if (n & 4) d += st;
            if (n & 2) d += st >> 1;
            if (n & 1) d += st >> 2;
            pred += n & 8 ? -d : d;
            pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
            idx += IDX[n & 7];
            idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
            return pred;
        }
    } calm_, alert_;

    // Radio zespolu: waskie pasmo 220-3400 Hz, mocna kompresja i lekkie przesterowanie.
    struct Biquad {
        double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
        Biquad(double f, bool high) {
            const double w = 2 * 3.14159265358979 * f / RATE, c = std::cos(w), al = std::sin(w) / 1.41421356, a0 = 1 + al;
            b0 = (high ? 1 + c : 1 - c) / 2 / a0; b1 = (high ? -(1 + c) : 1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
        }
        double run(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    } hp_{220, true}, lp_{3400, false};
    double env_ = 0;
    double effect(double x) {
        x = lp_.run(hp_.run(x));
        const double lv = std::fabs(x), T = 0.063;  // prog -24 dB
        env_ += (lv - env_) * (lv > env_ ? 0.015 : 0.0008);
        const double g = env_ > T ? std::pow(env_ / T, 1.0 / 6 - 1) : 1;
        return std::tanh(x * g * 6) * 0.72;
    }

    static constexpr int N = 24;
    Clip q_[N]; int head_ = 0, count_ = 0, gap_ = 0, tail_ = 0;
};
