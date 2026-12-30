# LMU Overlay

Overlay do **Le Mans Ultimate**: klasyfikacja, mapa, radar, paliwo i strategia, głos inżyniera, żarty i rozmowa z AI.

![Podgląd z przykładowymi danymi](docs/podglad.png)

**[Pobierz instalator](https://github.com/ManiuMK/olmu/releases/latest/download/LMU-Overlay-Setup.exe)**

Tylko odczytuje dane, które gra sama udostępnia na tym komputerze (pamięć współdzielona i lokalne REST API).
Niczego w grze nie zmienia. Z internetem łączy się, żeby sprawdzić aktualizacje (można wyłączyć w menu)
i gdy sam włączysz „Żywe AI”.

## Uruchomienie

1. W grze: `Settings -> Gameplay -> Enable Plugins` = **ON**, a tryb obrazu **Borderless** (lub okno).
   W trybie pełnoekranowym (Fullscreen) overlay nie będzie widoczny.
2. Pobierz i uruchom instalator (nie wymaga praw administratora). Nie jest podpisany, więc Windows może ostrzec:
   *Więcej informacji -> Uruchom mimo to*. Dodatki, czyli głos AI (130 MB) i rozumienie mowy (470 MB), pobierze sam;
   można je też dodać później z menu overlaya.
3. Otworzy się **launcher**. Strona `Start` pokazuje, co jest gotowe, a czego brakuje, i uruchamia grę.
4. `Ustaw panele na ekranie` (albo **Ctrl+Shift+F9**): przeciągaj panele myszą, **kółkiem nad panelem** zmieniaj jego rozmiar,
   a za lewą lub prawą krawędź rozciągaj go na boki. Tło jest wtedy zablokowane. **Esc** zatwierdza.

![Launcher](docs/launcher.png)

Strona `Overlaye` pokazuje podgląd każdego panelu, a `Układ ekranu` pozwala przesuwać je na miniaturze ekranu i wyrównać do jego środka lub krawędzi.
Przy ustawianiu na prawdziwym ekranie wyrównanie jest w menu pod prawym przyciskiem na panelu.

![Układ ekranu](docs/launcher-uklad.png)

Zamknięcie launchera nie wyłącza overlaya: czeka na grę przy zegarze. Kliknięcie tam ikony otwiera launcher, prawy przycisk daje to samo jako menu.

**Aktualizacje:** overlay sprawdza je po uruchomieniu i co 12 godzin, nigdy w trakcie jazdy. Pyta o zgodę, pobiera instalator z tego
repozytorium, sprawdza sumę SHA-256, podmienia się i uruchamia ponownie. Ustawienia, mapy i klucze zostają.

**Przejście ze starej wersji z folderu:** skopiuj z niego `LMU-Overlay.ini` i folder `maps` (oraz `groq.key` lub `ai.key`, jeśli są)
do `%LOCALAPPDATA%\Programs\LMU Overlay`.

## Panele

| Panel | Zawartość |
|---|---|
| Sesja | czas do końca, pozycja w klasie i ogólnie, okrążenie, limity toru, godzina w grze |
| Delta i flagi | różnica do najlepszego okrążenia, **przewidywany** czas, flagi i kary |
| Pasek LIFT | tylko gdy oszczędzanie skreśla cały postój: ile metrów wcześniej puścić gaz, odliczanie, `LIFT!`, `TOCZ SIĘ` |
| Klasyfikacja | wszystkie klasy, twoja szerzej: znaczek marki, kary i boks, awans od startu, mieszanka opon, energia, ostatni czas, strata do lidera klasy, odstęp do auta przed; można wybrać, ilu kierowców pokazać z twojej klasy i z innych |
| Auta w pobliżu | do 3 przed i 3 za tobą na torze (do wyboru), z oponami i energią; czerwone = okrążenie przed tobą, niebieskie = dublowane, żółte pole = poniżej 1 s |
| Deska | bieg, prędkość, obroty, kontrolki (świecą, gdy coś działa), energia, bateria, TC, ABS, balans, mapa, stabilizatory |
| Deska z oponami | deska i opony na jednym tle; domyślnie wyłączona, po włączeniu zastępuje te dwa osobne panele |
| Telemetria | wykres gazu, hamulca i kierownicy razem z inputami; żółty hamulec = działa ABS. Przycisk `Rozdziel` robi z niej dwa panele: wykres oraz inputy z procentami i skrętem kierownicy |
| Paliwo i energia | ile zostało, zużycie średnie i ostatnie, zasięg, ile dolać do mety, cel zużycia na okrążenie lub dwa więcej |
| Strategia | (wyścig) kiedy boks, co ustawić w menu pitstopu, fuel ratio, czas postoju, pozycja po nim, cel oszczędzania |
| Opony | 3 temperatury bieżnika, temperatura karkasu, zużycie na okrążenie i **stan na mecie**, ciśnienie, hamulce, mieszanka |
| Okrążenia i sektory | bieżący czas, okrążenie idealne i przewidywane, sektory (fioletowy = najlepszy w klasie, zielony = twój rekord), 5 ostatnich okrążeń ze zużyciem |
| Mapa toru | wszystkie auta, twoja klasa z numerem miejsca; uczy się sama w ciągu pierwszego okrążenia i zapisuje w folderze `maps` |
| Pogoda | temperatury, deszcz, mokro, grip i prognoza szans deszczu na całą sesję |
| Radar | pojawia się, gdy ktoś jest obok; czerwony pasek = auto przy twoim boku |
| Uszkodzenia | pojawia się, gdy coś jest uszkodzone; schemat auta: obrys, koła (kolor = temperatura), hamulce, strzałki zawieszenia, tylne skrzydło, ikona silnika (czerwona = wyłączony, przegrzany albo bez mocy); żółty = lekko, czerwony = mocno, miga = brakuje części |
| Po postoju | (wyścig, gdy czeka cię boks) pozycja w klasie po postoju i auta, między którymi wyjedziesz na tor |

## Głos inżyniera i sygnał LIFT

- Głos jest **wbudowany** (nagrania żywego, neuronowego głosu Supertonic 3), działa bez internetu i bez instalowania czegokolwiek w Windows.
- Menu `Głos i dźwięk`: **ton głosu** (5 stopni, od głębokiego do naturalnego), **efekt radia zespołu**, test głosu i sygnału.
  Po każdej zmianie od razu słychać próbkę. Możesz też przełączyć się na polski głos Windows, jeśli masz go w systemie.
- Mówi o: boksie (2 i 1 okrążenie wcześniej oraz na ostatnim), energii i ratio do ustawienia, pozycji po postoju, LIFT, małej ilości
  paliwa lub energii, flagach, karach, kapciu, aerodynamice, deszczu, rekordzie okrążenia, czasie do końca, ostatnim okrążeniu i mecie.
- **Auta przy boku** ("po lewej", "po prawej", "czysto") mają pierwszeństwo i wchodzą w słowo innym komunikatom.
- Sygnał LIFT gra w chwili, gdy trzeba puścić gaz. Wszystko wyłączysz osobno w menu `Głos i dźwięk`.

## Humor

- **Nagrane żarty** (167, w 24 sytuacjach): menu `Głos i dźwięk -> Poczucie humoru`: Poważny / Czasem zażartuje / Komik.
  Konkret zawsze pada pierwszy. Żartów nie ma, gdy ktoś jest przy twoim boku ani przy LIFT. Ten sam nie wraca, dopóki nie skończą się pozostałe.
- **Ctrl+Shift+F10** = "co słychać?": żart na życzenie, a z włączonym AI komentarz do bieżącej sytuacji.

### Żywe AI (opcjonalne, domyślnie wyłączone)

AI wymyśla komentarz z danych wyścigu, a głos powstaje na twoim komputerze, taki sam jak w nagraniach.
Potrzebny jest głos AI (dodatek w instalatorze albo `Żywe AI -> Pobierz głos AI`).
Potem w menu `Głos i dźwięk -> Żywe AI` wybierz jedną z dróg i kliknij `Test: powiedz coś`:

- **Claude z twojego abonamentu** (Pro, Max lub wyższy; darmowe konto nie wystarczy), bez klucza i doładowań:
  zainstaluj Claude Code (code.claude.com/docs/en/setup), potem kliknij `Żywe AI -> Zaloguj do Claude`. Overlay sam go wywołuje. `Sprawdź, czy wszystko działa` pokaże, czego brakuje.
  Komentarze zużywają limity abonamentu, te same co zwykła praca z Claude Code. Logowaniem zajmuje się tylko Claude Code,
  overlay nie widzi danych konta. Opcja jest do własnego użytku na własnym koncie: jeśli dasz overlay komuś innemu, loguje się na swoje.
- **Groq za darmo:** załóż konto na console.groq.com (bez karty płatniczej), utwórz klucz API i wklej go w `Klucz Groq (darmowy)...`.
  Są dwa modele, każdy z własnym limitem dziennym; gdy jeden się wyczerpie, overlay pyta drugi, a potem zostają nagrane żarty.
- **Claude przez API (płatne):** klucz z platform.claude.com, ustaw tam limit wydatków. Szacunek: Opus 5.6 ok. 0,5-1 centa
  amerykańskiego za komentarz, Haiku 5.5 ok. 20 centów za tysiąc. Gdy Opus odmówi odpowiedzi, serwer sam próbuje innego modelu Claude.

- Odzywa się co okrążenie, co 3 okrążenia (i na mecie) albo tylko na klawisz. Czeka, aż nikogo nie będzie przy boku.
- **Prywatność:** wysyłane są tor, sesja, klasa, pozycja, czasy, odstępy, stan auta, pogoda i ostatnie komentarze AI, bez nazwisk.
  Zasady Groq: console.groq.com/docs/your-data. Przy Opus 5.6 Anthropic przechowuje dane do 30 dni.
  Klucze leżą w `groq.key` i `ai.key`, zaszyfrowane przez Windows.
- Silnik mowy pracuje z niskim priorytetem, startuje przy pierwszym komentarzu i wyłącza się po 5 minutach ciszy.
  Zajmuje wtedy ok. 350 MB pamięci; karty graficznej nie używa.

## Rozmowa z inżynierem

**Przytrzymaj Ctrl+Shift+F10, zapytaj, puść.** Np. „Jak wyglądają opony?”, „Kto jest za mną?”, „Kiedy boks?”, „A ile mi brakuje do podium?”.

1. Zainstaluj dodatki głos AI i rozumienie mowy (w instalatorze albo z menu `Rozmowa z inżynierem`).
2. W tym samym menu `Przypisz przycisk`: naciśnij przycisk na kierownicy albo klawisz. Test bez przycisku: `Zapytaj teraz (mów po sygnale)`.

- **Nagranie głosu nie opuszcza komputera**: mowę rozpoznaje program na miejscu, mikrofon działa tylko, gdy trzymasz przycisk.
  Do wybranego AI trafia sam tekst pytania i dane z gry (bez nazwisk, rywale mają tylko numery aut).
- **AI odpowiada na wszystko**, nie tylko o wyścig. Pytanie można też napisać w launcherze, na stronie `Rozmowa`.
  O aucie i sesji mówi tylko z danych gry, a Claude z abonamentu może sam wyszukać w internecie świeże informacje (wtedy odpowiada dłużej).
- Odpowiada AI wybrane w `Żywe AI`; pamięta 4 ostatnie pytania. Najszybsze są Groq i Haiku; Opus z abonamentu jest mądrzejszy, ale wolniejszy.
- **Bez AI** (wyłączone, limit, brak internetu) odpowiada z danych na proste pytania: paliwo, opony, boks, pogoda, uszkodzenia, auto z przodu i z tyłu, pozycja, czas.
- Rozumienie mowy zajmuje ok. 900 MB pamięci RAM i wyłącza się po 5 minutach bez pytań. Karty graficznej nie używa.
- W słuchawkach rozumie lepiej: z głośników mikrofon łapie dźwięk gry.

## Profile

Profil to cały zestaw overlayów pod własną nazwą: co jest włączone, położenia, rozmiary, szerokości, krycie i kolory, osobno na trening, kwalifikacje i wyścig.
Przycisk z nazwą profilu jest na stronach `Overlaye` i `Układ ekranu`. Zmiany zapisują się same w aktywnym profilu.
Każdy profil to plik w folderze `profile` obok programu, więc można go skopiować na inny komputer.

## Układy

Trening, kwalifikacje i wyścig mają **osobne układy** (widoczność, miejsce i rozmiar paneli); overlay przełącza je sam przy zmianie sesji.
W trybie ustawiania wybierz z menu `Układ`, który edytujesz, albo skopiuj gotowy do pozostałych.

## Warto wiedzieć

- Zużycie pojawia się po pierwszym pełnym okrążeniu, a delta po pierwszym pełnym i uznanym. Okrążenia z boksem,
  tankowaniem i FCY nie są liczone do średniej. Średnie przechodzą z treningu do wyścigu (to samo auto i tor).
- "Dolać do mety" to wyliczenie **bez zapasu** i suma na cały wyścig, nie na jeden postój.
- "W boksie ustaw" to **poziom** z menu gry (Virtual Energy w %, a w autach bez energii litry), z zapasem 0,2 okrążenia.
  W nawiasie jest, ile litrów faktycznie dojdzie. Gdy zgłosisz zjazd, wszystko liczy się dla postoju na końcu tego okrążenia.
- **Fuel ratio** jest pobierane z menu pitstopu w grze. Żółte `0.80 » 0.84` oznacza, że przy obecnym ustawieniu paliwo
  skończy się przed energią i lepiej ustawić 0.84.
- **Lift:** overlay uczy się twoich hamowań i po każdym okrążeniu poprawia odległość. Wskazówki dostajesz, gdy do końca
  zostały najwyżej 3 postoje i wystarczy oszczędzić do 8%.
- **Po postoju** zakłada, że zjeżdżasz teraz, a rywale jadą dalej. Stratę w alei overlay mierzy, obserwując postoje na danym torze;
  dopóki żadnego nie widział, przyjmuje 25 s i pisze "ok.".
- **Wydajność:** panele rysują się tylko po zmianie treści, każdy w swoim tempie. Najwięcej kosztują pedały, radar i deska
  (ok. 30 klatek/s); na słabszym komputerze wyłącz je w menu.

## LMU-Overlay.ini (obok exe; edytuj przy zamkniętym overlayu)

`accent=00D6BE` kolor launchera i `my_row=DE1C2A` kolor twojego wiersza (RRGGBB), `opacity` krycie tła 0-100, `scale` rozmiar wszystkiego 50-300,
`fuel_ratio=0.85` własne ratio (0 = z gry), `max_saving_percent` najwięcej oszczędzania dla LIFT (0 = wyłącz).
W sekcji `[voice]`: `volume` 0-100, `pitch` ton głosu w półtonach (-8 do 8, zwykle 1), `rate` tempo głosu Windows (-10 do 10), `log=1` zapisuje komunikaty do `voice.log`.

## Kompilacja

`./build.sh` (Linux/WSL: `apt install g++-mingw-w64-x86-64 nsis`). Nagrania `src/voice.pak` tworzy `tools/make_voice.py`. Potrzebne rzeczy spoza repozytorium:

- `SHERPA=` folder `sherpa_onnx` z `pip download sherpa-onnx-core==2.0.4 --platform win_amd64 --only-binary=:all: --no-deps` (rozpakowany),
- `BZIP2=` źródła bzip2 1.0.8.

Test: `g++ -std=c++17 tests/test_logic.cpp -o t && ./t` (z głównego folderu).
**Nowe wydanie:** zmień numer w `src/version.h`, dopisz opis w `ZMIANY.md` i wyślij na `main`. GitHub Actions zbuduje program, sprawdzi go
na prawdziwym Windowsie i opublikuje wydanie; overlaye same zaproponują aktualizację. (`./release.sh` robi to samo ręcznie.)
`tests/mock_lmu.cpp` udaje grę. Układ danych w `src/lmu_data.h` pochodzi z
[pyLMUSharedMemory](https://github.com/TinyPedal/pyLMUSharedMemory) (licencja MIT, treść w `LICENSE-pyLMUSharedMemory.txt`).
Głos: [Supertonic 3](https://github.com/supertone-inc/supertonic) firmy Supertone (kod MIT, model OpenRAIL-M), uruchamiany przez
[sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx) (Apache 2.0). To głos syntetyczny.
Żarty są w `src/jokes.h`; po zmianie nagraj głos od nowa. Licencje składników folderu `ai` są w `installer/ai/LICENCJE.txt`.
Rozumienie mowy: [Parakeet TDT 0.6B v3](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3) firmy NVIDIA (CC BY 4.0), w wersji z projektu sherpa-onnx.
Czcionka: [Barlow Condensed](https://github.com/jpt/barlow) (SIL OFL 1.1, treść w `src/fonts/OFL.txt`), przycięta do potrzebnych znaków.

Znaczki marek: rysunki z [Simple Icons](https://simpleicons.org), złożone w czcionkę przez `tools/make_marki.py`. Logotypy są znakami towarowymi swoich właścicieli i służą tu tylko do rozpoznania auta. Overlay nie jest z tymi firmami powiązany.
