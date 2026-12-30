# Zmiany

## 2.7.8

- Naprawione puste kwadraty zamiast logotypów marek.

## 2.7.7

- `Klasyfikacja` i `Auta w pobliżu`: znaczek marki zamiast trzech liter. Marki bez gotowego logotypu (na przykład Oreca, Lexus i Alpine) mają tabliczkę z dwiema literami.

## 2.7.6

- `Klasyfikacja`: można wybrać, ilu kierowców pokazać z twojej klasy (od 1 do 14) i ilu z innych klas (od 0 do 3, zero je ukrywa).
- `Auta w pobliżu`: można pokazać po 1, 2 albo 3 auta przed i za tobą.
- Suwaki są w launcherze na stronie `Overlaye`, a te same opcje w menu pod prawym przyciskiem myszy. Każda sesja i każdy profil mają własne ustawienie.

## 2.7.5

- Ikona silnika robi się czerwona także wtedy, gdy silnik zgaśnie albo straci moc, a nie tylko przy przegrzaniu. W overlayu `Uszkodzenia` widać pod nią powód.
- Przejrzane wszystkie napisy w overlayach i launcherze: nic się nie ucina ani nie nachodzi, także przy długich nazwiskach i czasach.
- Pełne słowa zamiast części skrótów, na przykład `KWALIFIKACJE` i `Zawieszenie`.

## 2.7.4

- `Sprawdź aktualizacje` odpowiada zawsze, także w trakcie jazdy (wcześniej overlay milczał, dopóki nie zjechało się z toru).
- Pytanie o aktualizację i postęp pobierania są w launcherze.

## 2.7.3

- Temperatura opon jest bliższa tej z ekranu gry: środek między powierzchnią a warstwą wewnętrzną zamiast temperatury karkasu, która była o 2-3 stopnie wyższa.
- `Surowe dane` przy overlayu `Opony` pokazują temperaturę każdej warstwy z dokładnością do 0,1 stopnia.

## 2.7.2

- Poprawione kolory opon: wynikają teraz z pokazanej temperatury, a nie z szybko stygnącej powierzchni. Zielony = do 15 stopni od optymalnej dla danej mieszanki.
- Temperatura optymalna jest czytana poprawnie także wtedy, gdy gra podaje ją w kelwinach. AI nie powie już, że dobre opony są za zimne.

## 2.7.1

- Poprawiona temperatura hamulców: była zawyżona o 273 stopnie (gra podaje ją w kelwinach). Dotyczyło to też kolorów hamulców i danych dla AI.

## 2.7.0

- Telemetrię można rozdzielić na dwa overlaye, `Wykres` i `Inputy`, i połączyć z powrotem: przycisk na stronie `Overlaye` albo menu pod prawym przyciskiem. Osobne inputy pokazują procenty i skręt kierownicy.

## 2.6.1

- Poprawione położenie napisów wersalikami w launcherze i overlayach: na Windowsie były przesunięte w prawo, a długie wystawały z przycisków (błąd poprawki z 2.4.1).

## 2.6.0

- Profile: cały zestaw overlayów (co jest włączone, położenia, rozmiary, szerokości i kolory) pod własną nazwą. Przełącza się je na stronach `Overlaye` i `Układ ekranu` albo w menu pod prawym przyciskiem. Zmiany zapisują się same w aktywnym profilu.

## 2.5.0

- Rozciąganie overlayów na boki, do 250% szerokości: za lewą lub prawą krawędź na ekranie i na miniaturze albo suwakiem `Szerokość` na stronie `Overlaye`. Litery i rysunki się nie zniekształcają.
- Menu pod prawym przyciskiem w wyglądzie launchera, krótsze, z ikonami. Na panelu pokazuje opcje tego panelu.
- Podczas ustawiania na prawdziwym ekranie tło jest przyciemnione i zablokowane: kliknięcia, kółko i klawiatura nie trafiają do gry ani innych okien. Widać osie ekranu, a `Esc` kończy ustawianie.

## 2.4.1

- Przełącznik zmiany układu z sesją nazywa się teraz `AUTO`. Napisy w launcherze nie są już ucinane.

## 2.4.0

- Zamiast napisu „Silnik” jest ikona, w uszkodzeniach i na desce: zielona = działa, czerwona = przegrzany.

## 2.3.0

- Uszkodzenia w formie schematu auta, tak jak w HUD-zie LMU: obrys, koła, hamulce, zawieszenie każdego koła i tylne skrzydło. Zniknęły napisy „Części” i „Uderzone miejsca”.

## 2.2.0

- Nowy overlay `Deska z oponami`: deska i opony na jednym tle. Włączenie go wyłącza dwa osobne panele, wyłączenie je przywraca.

## 2.1.0

- Wyrównywanie overlaya do ekranu: do lewej, środka i prawej oraz do góry, środka i dołu. Przyciski są na stronie `Układ ekranu`, a przy ustawianiu na prawdziwym ekranie w menu pod prawym przyciskiem.
- Przeciągany overlay przyciąga się do środka i krawędzi ekranu.
- Naprawione menu pod prawym przyciskiem na panelu w trybie ustawiania.

## 2.0.0

- Zupełnie nowy wygląd overlayów: grafitowe panele, numery aut w kolorach klas, Twój wiersz na czerwono (kolor do wyboru).
- Klasyfikacja i auta w pobliżu pokazują opony, energię, markę, kary, awans od startu i odstęp do auta przed każdym rywalem.
- Nowy panel sesji. Więcej danych w pozostałych: bieżący czas okrążenia, cel oszczędzania na okrążenie lub dwa więcej, stan opon na mecie, kontrolki, energia i bateria na desce, miejsca aut na mapie.
- Klasa LMGT3 jest pomarańczowa, tak jak w grze.
- Nowy launcher: pulpit z wykresem tempa sesji, podgląd każdego overlaya na żywo i miniatura ekranu, na której przesuwa się je myszą.
- Położenia paneli ustawiają się od nowa, bo mają inne wymiary. To, które są włączone, zostaje.

## 1.1.0

- Launcher: jedno okno ze wszystkim na swoim miejscu. Start pokazuje, czego brakuje, i uruchamia grę; osobne strony mają rozmowa, panele, głos, AI i ustawienia.
- AI odpowiada na dowolne pytania, nie tylko o wyścig. Claude z abonamentu może też wyszukać świeże informacje w internecie.
- Pytanie można napisać w launcherze; widać tam ostatnią rozmowę.
- Dłuższe odpowiedzi czytane są zdanie po zdaniu, więc głos rusza szybciej. Nowe pytanie przerywa poprzednią odpowiedź.
- Nowe w ustawieniach: głośność, przezroczystość tła, kolor przewodni, start z Windows.
- Poza torem AI nie dostaje już przykładowych danych jako prawdziwych.

## 1.0.2

- W rozmowie z AI inżynier nie mówi już „Chwila, sprawdzam”.
- Do wyboru trzy modele Claude z abonamentu: Opus (najmądrzejszy), Sonnet i Haiku (najszybszy).
- Menu `Rozmowa z inżynierem` pokazuje, który model odpowiedział ostatnio i ile to trwało.

## 1.0.1

- Logowanie do Claude jednym kliknięciem: `Żywe AI -> Zaloguj do Claude`, bez wpisywania poleceń w terminalu.
- Overlay zamyka się w całości, gdy Windows prosi o zamknięcie któregoś z paneli.

## 1.0.0

- Pierwsza wersja z instalatorem i aktualizacjami.
- Rozmowa z inżynierem odpowiada przez AI na dowolne pytania, nie tylko na słowa kluczowe.
- Sprawdzanie Claude Code pokazuje wynik i powód błędu.
