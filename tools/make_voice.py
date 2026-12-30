#!/usr/bin/env python3
"""Nagrywa wszystkie zdania inzyniera i sklada je w src/voice.pak (dolaczany do exe).
Wymaga: pip install sherpa-onnx numpy oraz modeli z github.com/k2-fsa/sherpa-onnx/releases (tag tts-models i asr-models):
sherpa-onnx-supertonic-3-tts-int8-2026-05-11 (glos) i sherpa-onnx-whisper-small (kontrola wymowy).
Uzycie: make_voice.py folder_glosu folder_whisper cache.pkl | make_voice.py --list"""
import re, struct, sys
from concurrent.futures import ProcessPoolExecutor
from os import path

RATE = 22050
SPEAKER = 9                 # Supertonic 3, meski
TONE = 1                    # overlay odtwarza o tyle poltonow wyzej, wiec nagrywamy odpowiednio wolniej
SPEED = 1.1

# Liczby zawsze slownie: cyfry ten glos potrafi przeczytac po angielsku.
ONES = "zero jeden dwa trzy cztery pięć sześć siedem osiem dziewięć dziesięć jedenaście dwanaście trzynaście czternaście piętnaście szesnaście siedemnaście osiemnaście dziewiętnaście".split()
TENS = "_ _ dwadzieścia trzydzieści czterdzieści pięćdziesiąt sześćdziesiąt siedemdziesiąt osiemdziesiąt dziewięćdziesiąt".split()
ORD1 = "_ pierwsza druga trzecia czwarta piąta szósta siódma ósma dziewiąta dziesiąta jedenasta dwunasta trzynasta czternasta piętnasta szesnasta siedemnasta osiemnasta dziewiętnasta".split()
ORD10 = "_ _ dwudziesta trzydziesta czterdziesta pięćdziesiąta sześćdziesiąta".split()
def num(n):
    if n >= 100: return ("sto" if n < 200 else "dwieście") + (" " + num(n % 100) if n % 100 else "")
    return ONES[n] if n < 20 else TENS[n // 10] + (" " + ONES[n % 10] if n % 10 else "")
def nth(n): return ORD1[n] if n < 20 else ORD10[n // 10] + (" " + ORD1[n % 10] if n % 10 else "")

def phrases():
    p = {}                                      # zdanie z programu -> co przeczytac
    def add(t, say=None): p[t] = re.sub(r"\d+", lambda m: num(int(m[0])), say or t)
    for t in ("Auto po lewej.", "Auto po prawej.", "Auta po obu stronach.", "Czysto.", "Jeszcze po lewej.", "Jeszcze po prawej.",
              "Neutralizacja. Zwolnij.", "Zielona flaga. Jedziemy.", "Niebieska flaga.", "Żółta flaga.", "Masz karę do odbycia.",
              "Kapeć, lewy przód.", "Kapeć, prawy przód.", "Kapeć, lewy tył.", "Kapeć, prawy tył.", "Zaczyna padać.", "Przestało padać.",
              "Boks za dwa okrążenia.", "Boks za jedno okrążenie.", "Boks na końcu tego okrążenia.", "Trzeba oszczędzać.",
              "Możesz jechać pełnym tempem.", "Energii na mniej niż jedno okrążenie!", "Energii na mniej niż dwa okrążenia.",
              "Paliwa na mniej niż jedno okrążenie!", "Paliwa na mniej niż dwa okrążenia.", "Została godzina.", "Zostało 30 minut.",
              "Zostało 10 minut.", "Zostało 5 minut.", "Zostało 5 okrążeń.", "Ostatnie okrążenie.", "Najlepsze okrążenie.",
              "Radio działa. Słyszę cię dobrze.", "Nie słyszę cię, powtórz.", "Chwila, sprawdzam.", "Tego nie wiem.",
              "Sztuczna inteligencja nie odpowiada. Mówię prosto z danych."): add(t)
    here = path.dirname(path.abspath(__file__))
    for t in re.findall(r'\{J_\w+, L"(.*?)"\}', open(path.join(here, "../src/jokes.h"), encoding="utf-8").read()): add(t)
    add("Limity toru.")
    for n in range(1, 21): add(f"Uszkodzona aerodynamika, {n * 5} procent.")
    for n in range(1, 63):
        add(f"Meta. Pozycja {n} w klasie.", f"Meta. Pozycja {nth(n)} w klasie.")
        add(f"Po postoju pozycja {n} w klasie.", f"Po postoju pozycja {nth(n)} w klasie.")
    for n in range(1, 101): add(f"Ustaw energię na {n} procent.")
    for n in range(1, 131):
        few = n % 10 in (2, 3, 4) and n % 100 not in (12, 13, 14)
        add(f"Ustaw paliwo na {n} {'litr' if n == 1 else 'litry' if few else 'litrów'}.")
    for n in range(40, 131):
        z = f"{n % 100}" if n % 100 >= 10 else f"zero {n % 100}"
        add(f"Zmień fuel ratio na {n // 100},{n % 100:02d}.", f"Zmień fjuel rejszio na {'jeden' if n >= 100 else 'zero'}, {z}.")
    for n in range(10, 251, 5):
        add(f"Trzeba oszczędzać. Puszczaj gaz {n} metrów wcześniej.")
        add(f"Teraz lift {n} metrów wcześniej.")
    for n in range(0, 11): add(f"{n},")
    for n in range(0, 60): add(f"{n:02d}", f"{n}." if n >= 10 else f"zero {n}.")
    return p

def key(t):                                     # FNV-1a po UTF-16, tak samo liczy mixer.h
    h = 2166136261
    for b in t.encode("utf-16-le"): h = (h ^ b) * 16777619 & 0xFFFFFFFF
    return h

STEP = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]

def adpcm(x):                                   # IMA ADPCM, 4 bity na probke
    pred = idx = 0; out = bytearray(); hold = None
    for v in x:
        st = STEP[idx]; d = int(v) - pred; c = 0
        if d < 0: c = 8; d = -d
        diff = st >> 3
        if d >= st: c |= 4; d -= st; diff += st
        if d >= st >> 1: c |= 2; d -= st >> 1; diff += st >> 1
        if d >= st >> 2: c |= 1; diff += st >> 2
        pred = max(-32768, min(32767, pred - diff if c & 8 else pred + diff))
        idx = max(0, min(88, idx + IDX[c & 7]))
        if hold is None: hold = c
        else: out.append(hold | c << 4); hold = None
    if hold is not None: out.append(hold)
    return bytes(out)

voice = None
def init(model):
    global voice
    import sherpa_onnx as so
    d = model.rstrip("/") + "/"
    voice = so.OfflineTts(so.OfflineTtsConfig(model=so.OfflineTtsModelConfig(num_threads=1, supertonic=so.OfflineTtsSupertonicModelConfig(
        duration_predictor=d + "duration_predictor.int8.onnx", text_encoder=d + "text_encoder.int8.onnx", vector_estimator=d + "vector_estimator.int8.onnx",
        vocoder=d + "vocoder.int8.onnx", tts_json=d + "tts.json", unicode_indexer=d + "unicode_indexer.bin", voice_style=d + "voice.bin"))))

# Wykrzyknik wyraznie ozywia krotkie komunikaty. Znacznikow <laugh> i <sigh> nie uzywamy: po polsku brzmia jak przypadkowa sylaba.
EXCITED = ("Auto po lewej.", "Auto po prawej.", "Auta po obu stronach.", "Neutralizacja. Zwolnij.", "Zielona flaga. Jedziemy.", "Niebieska flaga.", "Żółta flaga.",
           "Najlepsze okrążenie.", "Ostatnie okrążenie.", "Boks na końcu tego okrążenia.", "Limity toru.", "Możesz jechać pełnym tempem.")
def script(t, say):
    if t in EXCITED or t.startswith("Kapeć"): return say[:-1] + "!"
    return say

def record(item):
    import numpy as np, sherpa_onnx as so
    from math import gcd
    t, say, steps = item
    g = so.GenerationConfig(); g.sid = SPEAKER; g.num_steps = steps; g.extra["lang"] = "pl"
    g.speed = SPEED * (1.12 if t.startswith(("Aut", "Czysto", "Jeszcze po")) else 1.0) / 2 ** (TONE / 12)
    a = voice.generate(script(t, say), g)
    x = np.array(a.samples)
    n = len(x); f = np.fft.rfft(x)              # 44,1 -> 22,05 kHz bez przydzwiekow
    x = np.fft.irfft(f[:n // 4 + 1], n // 2) / 2
    loud = np.flatnonzero(np.abs(x) > 0.012 * np.abs(x).max())
    x = x[max(0, loud[0] - 400):loud[-1] + 1200]
    n = min(400, len(x) // 4)                   # lagodne konce, bez trzaskow
    x[:n // 4] *= np.linspace(0, 1, n // 4); x[-n:] *= np.linspace(1, 0, n)
    voiced = np.abs(x) > 0.05 * np.abs(x).max()
    x = x * min(0.16 / np.sqrt((x[voiced] ** 2).mean()), 0.95 / np.abs(x).max())   # rowna glosnosc wszystkich zdan
    return t, (x * 32767).astype(np.int16)

def words(t):                                    # do porownania: male litery, liczby cyframi, bez znakow
    t = re.sub(r"[^\wąćęłńóśźż ]", " ", t.lower().replace("%", " procent "))
    return " ".join(t.split())

asr = None
def init_check(folder):
    global asr
    import sherpa_onnx as so
    d = folder.rstrip("/") + "/small-"
    asr = so.OfflineRecognizer.from_whisper(encoder=d + "encoder.int8.onnx", decoder=d + "decoder.int8.onnx", tokens=d + "tokens.txt", language="pl", num_threads=2)
def norm(t):                                     # liczby cyframi albo slownie, porzadkowe i "0," - wszystko do jednej postaci
    t = t.lower().replace("%", " procent ").replace("fjuel", "fuel").replace("rejszio", "ratio")
    for a, b in [(ORD10[i // 10] + " " + ORD1[i % 10], i) for i in range(21, 63) if i % 10] + [(ORD10[i], i * 10) for i in range(2, 7)] + [(ORD1[i], i) for i in range(1, 20)]:
        t = re.sub(rf"\b{a}\b", num(b), t)
    t = re.sub(r"\d+", lambda m: " " + num(int(m[0]) % 300) + " ", t)
    return re.sub(r"[^\wąćęłńóśźż]", "", t)
def check(item):                                 # jak dobrze program rozpoznaje nagranie (0..1)
    import numpy as np
    from difflib import SequenceMatcher
    t, say, x = item
    s = asr.create_stream()
    s.accept_waveform(int(RATE * 2 ** (TONE / 12)), np.concatenate([np.zeros(9000), x / 32768, np.zeros(max(9000, 110000 - len(x)))]).astype(np.float32))
    asr.decode_stream(s)
    a, b = norm(say), norm(s.result.text)
    return SequenceMatcher(None, a, b).ratio(), s.result.text

if __name__ == "__main__":
    import pickle, numpy as np
    P = phrases()
    if sys.argv[1] == "--list": print("\n".join(P)); sys.exit()
    assert len({key(t) for t in P}) == len(P)
    model, whisper, cache = sys.argv[1], sys.argv[2], sys.argv[3]
    C = pickle.load(open(cache, "rb")) if path.exists(cache) else {}       # zdanie -> (ocena, nagranie, co uslyszal program)
    for steps in (12, 16, 9, 20):                # zle powiedziane zdania nagrywamy od nowa z innymi ustawieniami
        todo = [(t, s, steps) for t, s in P.items() if t not in C or C[t][0] < 0.85]
        if not todo: break
        with ProcessPoolExecutor(4, initializer=init, initargs=(model,)) as ex: clips = list(ex.map(record, todo, chunksize=4))
        with ProcessPoolExecutor(2, initializer=init_check, initargs=(whisper,)) as ex: score = list(ex.map(check, [(t, P[t], x) for t, x in clips], chunksize=8))
        for (t, x), (q, h) in zip(clips, score):
            if t not in C or q > C[t][0]: C[t] = (q, x, h)
        pickle.dump(C, open(cache, "wb"))
        print(steps, "krokow: nagranych", len(todo), "do poprawki", sum(C[t][0] < 0.85 for t in P), flush=True)
    order = sorted(P, key=key)
    head = b"LMUV1\0\0\0" + struct.pack("<I", len(order)); off = len(head) + 12 * len(order); body = b""
    for t in order: head += struct.pack("<III", key(t), off + len(body), len(C[t][1])); body += adpcm(C[t][1])
    open(path.join(path.dirname(path.abspath(__file__)), "../src/voice.pak"), "wb").write(head + body)
    print(len(order), "zdan,", round(sum(len(C[t][1]) for t in order) / RATE), "s,", round(len(head + body) / 2**20, 1), "MB")
