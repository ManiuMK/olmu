// ai\glos.exe: lokalna synteza mowy dla zywego AI (Supertonic 3 przez sherpa-onnx). Osobny program, zeby overlay byl lekki.
// Czyta linie UTF-8 ze standardowego wejscia, zapisuje out\N.wav (22,05 kHz, mono) i wypisuje nazwe pliku.
// "glos.exe sluch" dziala w druga strone: dostaje liczbe probek i surowy dzwiek 16 kHz, wypisuje rozpoznany tekst (Parakeet v3).
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "sherpa-onnx/c-api/c-api.h"

#ifdef _WIN32
#include "bzlib.h"
// "glos.exe rozpakuj plik.tar.bz2 folder": tylko zwykle pliki z archiwum, bez podfolderow. Starszy Windows sam nie umie bz2.
static int unpack(const char* file, const char* dir) {
    FILE* f = fopen(file, "rb");
    if (!f) return 1;
    int e = 0;
    BZFILE* z = BZ2_bzReadOpen(&e, f, 0, 0, nullptr, 0);
    char h[512]; static char buf[1 << 16];
    const auto get = [&](char* p, int n) { return e == BZ_OK && BZ2_bzRead(&e, z, p, n) == n && (e == BZ_OK || e == BZ_STREAM_END); };
    int files = 0; bool bad = false;
    while (!bad && get(h, 512) && h[0]) {
        long long size = strtoll(std::string(h + 124, 12).c_str(), nullptr, 8), left = size;
        std::string name(h, strnlen(h, 100));
        const size_t slash = name.find_last_of('/');
        name = slash == std::string::npos ? name : name.substr(slash + 1);
        const bool want = (h[156] == '0' || !h[156]) && !name.empty() && name.find_first_of(":\\") == std::string::npos && name.rfind(".wav") == std::string::npos;
        FILE* o = want ? fopen((std::string(dir) + "/" + name).c_str(), "wb") : nullptr;
        bad = want && !o;
        for (left = (size + 511) / 512 * 512; left > 0 && !bad; left -= sizeof buf < left ? sizeof buf : left) {
            const int n = (int)(left < (long long)sizeof buf ? left : (long long)sizeof buf);
            if (!get(buf, n)) { bad = true; break; }
            const long long real = size < n ? size : n;
            if (o && real > 0 && fwrite(buf, 1, (size_t)real, o) != (size_t)real) bad = true;
            size -= n;
        }
        if (o) { fclose(o); files++; printf("  %s\n", name.c_str()); fflush(stdout); }
    }
    BZ2_bzReadClose(&e, z); fclose(f);
    return bad || files < 5;
}
#endif

static int listen() {
    SherpaOnnxOfflineRecognizerConfig c;
    memset(&c, 0, sizeof c);
    c.feat_config.sample_rate = 16000; c.feat_config.feature_dim = 80;
    auto& m = c.model_config;
    m.transducer.encoder = "sluch/encoder.int8.onnx"; m.transducer.decoder = "sluch/decoder.int8.onnx"; m.transducer.joiner = "sluch/joiner.int8.onnx";
    m.tokens = "sluch/tokens.txt"; m.model_type = "nemo_transducer"; m.num_threads = 3; m.provider = "cpu";
    c.decoding_method = "greedy_search";
    const SherpaOnnxOfflineRecognizer* r = SherpaOnnxCreateOfflineRecognizer(&c);
    if (!r) return 1;
    std::string line;
    while (std::getline(std::cin, line)) {
        const long n = atol(line.c_str());
        if (n <= 0 || n > 16000 * 30) break;
        std::vector<int16_t> pcm(n);
        std::cin.read((char*)pcm.data(), n * 2);
        std::vector<float> x(4800, 0.f);
        for (int16_t v : pcm) x.push_back(v / 32768.f);
        x.resize(x.size() + 8000, 0.f);
        const SherpaOnnxOfflineStream* s = SherpaOnnxCreateOfflineStream(r);
        SherpaOnnxAcceptWaveformOffline(s, 16000, x.data(), (int32_t)x.size());
        SherpaOnnxDecodeOfflineStream(r, s);
        const SherpaOnnxOfflineRecognizerResult* q = SherpaOnnxGetOfflineStreamResult(s);
        std::string t = q && q->text ? q->text : "";
        for (char& ch : t) if ((unsigned char)ch < 32) ch = ' ';
        printf("%s\n", t.c_str()); fflush(stdout);
        if (q) SherpaOnnxDestroyOfflineRecognizerResult(q);
        SherpaOnnxDestroyOfflineStream(s);
    }
    SherpaOnnxDestroyOfflineRecognizer(r);
    return 0;
}

int main(int argc, char** argv) {
#ifdef _WIN32
    _setmode(0, _O_BINARY); _setmode(1, _O_BINARY);
#endif
    if (argc > 1 && !strcmp(argv[1], "sluch")) return listen();
#ifdef _WIN32
    if (argc > 3 && !strcmp(argv[1], "rozpakuj")) return unpack(argv[2], argv[3]);
#endif
    SherpaOnnxOfflineTtsConfig c;
    memset(&c, 0, sizeof c);
    auto& s = c.model.supertonic;
    s.duration_predictor = "glos/duration_predictor.int8.onnx"; s.text_encoder = "glos/text_encoder.int8.onnx";
    s.vector_estimator = "glos/vector_estimator.int8.onnx"; s.vocoder = "glos/vocoder.int8.onnx";
    s.tts_json = "glos/tts.json"; s.unicode_indexer = "glos/unicode_indexer.bin"; s.voice_style = "glos/voice.bin";
    c.model.num_threads = 2; c.model.provider = "cpu"; c.max_num_sentences = 1;
    const SherpaOnnxOfflineTts* tts = SherpaOnnxCreateOfflineTts(&c);
    if (!tts) return 1;

    std::string line;
    for (int n = 0; std::getline(std::cin, line); n++) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        SherpaOnnxGenerationConfig g;
        memset(&g, 0, sizeof g);
        g.sid = 9; g.num_steps = 10; g.speed = 1.04f; g.silence_scale = 1; g.extra = "{\"lang\":\"pl\"}";  // jak w tools/make_voice.py
        const SherpaOnnxGeneratedAudio* a = SherpaOnnxOfflineTtsGenerateWithConfig(tts, line.c_str(), &g, nullptr, nullptr);
        std::vector<int16_t> pcm;
        if (a && a->n > 0) {
            const int step = a->sample_rate / 22050;
            const auto at = [&](int i) { return i < 0 || i >= a->n ? 0.f : a->samples[i]; };
            for (int i = 0; i < a->n; i += step) {  // filtr polpasmowy przed zmniejszeniem czestotliwosci
                float v = at(i);
                if (step == 2) v = 0.5f * at(i) + 0.3045f * (at(i - 1) + at(i + 1)) - 0.0745f * (at(i - 3) + at(i + 3)) + 0.02f * (at(i - 5) + at(i + 5));
                pcm.push_back((int16_t)(v > 1 ? 32767 : v < -1 ? -32767 : v * 32767));
            }
        }
        if (a) SherpaOnnxDestroyOfflineTtsGeneratedAudio(a);
        char name[32]; snprintf(name, sizeof name, "out/%d.wav", n % 100);
        if (FILE* f = fopen(name, "wb")) {
            const uint32_t b = (uint32_t)pcm.size() * 2, h[11] = {0x46464952, b + 36, 0x45564157, 0x20746d66, 16, 0x10001, 22050, 44100, 0x100002, 0x61746164, b};
            fwrite(h, 4, 11, f); fwrite(pcm.data(), 2, pcm.size(), f); fclose(f);
        }
        printf("%s\n", name); fflush(stdout);
    }
    SherpaOnnxDestroyOfflineTts(tts);
}
