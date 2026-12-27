# JoyMegaAvr3 · Audyt firmware’u

[Wersja 34e1c3f z 29 czerwca 2026](https://github.com/vanpit/JoyMegaAvr3/tree/34e1c3f438c2123d10358a27bb760b823c6e6017) · ATmega328PB · 8 MHz

**Najważniejsze zalecenie** — poprawić obsługę przerwań i przygotowanie ramek, zachowując obecną mapę klawiszy. W zwykłym trybie joysticka, przy stałym MSX_OUT, większość opisanych kolizji nie występuje. Najbardziej narażone są wejście w odczyt zegarowany i ruch myszy. Nie znalazłem podstaw do zalecania zmian PCB na podstawie tego audytu.

## Co sprawdziłem

Przejrzałem cały plik źródłowy, [konfigurację](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/platformio.ini), [README](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/README.md), przypisania sygnałów w pliku PCB i deasemblację obrazu wynikowego. Standardowy build PlatformIO, Atmel AVR 5.1.0, avr-g++ 7.3.0, dał **dokładnie te same 4772 bajty Flash** co [opublikowany HEX](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/Firmware%20-%20HEX/firmware.hex). Statyczne użycie RAM wynosi 68 z 2048 B, bez stosu. Nie mierzyłem maksymalnej głębokości stosu.

SHA-256 obrazu binarnego Flash po dekodowaniu Intel HEX wynosi `52315e839c39c405ea4898692c969770d6578a87377e653a0215863c9b23dd16`.

Testy wykonałem w AVR8js 0.21.0 na kodzie maszynowym. Symulowałem GPIO, timery, EEPROM i wybrane odpowiedzi pada. Standardowa próba zaczyna się przy PD0 = 0, po 2 ms pracy. Osiem zboczy co około 50 µs, próbka 20 µs po każdym zboczu. To przyjęty przebieg testowy. Nie mierzyłem konkretnego MSX, oscylatora RC, sygnałów elektrycznych ani faktycznego momentu próbkowania przez gry. Symulator nie odwzorowuje wszystkich szczegółów ATmega328PB. Wyniki nie określają częstości błędów na urządzeniu.

## Wysoki priorytet

### 1. Przerwanie PCINT może odczytać całkiem inny adres

**Potwierdzone w deasemblacji i symulacji.** [main.cpp, w. 221–295](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L221-L295).

Ręcznie napisane przerwanie `ISR_NAKED` dodaje `r1` do starszego bajtu adresu obu tablic i wpisuje ten rejestr do TCNT0. Traktuje go jak stałe zero. Tymczasem w tym konkretnym HEX-ie funkcja biblioteczna `__addsf3x` wykorzystuje parę r1:r0 jako pamięć tymczasową. Instrukcje `movw` pod adresami bajtowymi 0x1036 i 0x103C poprzedzają wyzerowanie r1 pod 0x1042. Standardowa obsługa przerwania chroni ten rejestr. [Konwencja AVR-LibC](https://avrdudes.github.io/avr-libc/avr-libc-user-manual/FAQ.html).

W regularnej próbie 60 Hz przy naprzemiennym wciskaniu i zwalnianiu prawego kierunku w ramce 248 na 300 wystąpiło przerwanie z r1 = 127. Wszystkie osiem zboczy obsłużono.

| Parametr | Oryginalny HEX | Kontrola z ochroną r1 |
|---|---|---|
| Adres odczytu PORTD | 0x801C | 0x011C |
| Adres odczytu PORTC | 0x8014 | 0x0114 |
| Wartość zapisana do TCNT0 | 127 | 0 |
| Wykryte anomalie w 300 ramkach | 1 | 0 |

W modelu X wyniósł +12 i na pierwszej fazie obie linie strzału były niskie. **Na sprzęcie pewny jest błąd wyliczenia adresu przy takim r1.** Wartość odczytana spoza SRAM może różnić się od wyniku emulatora. Kontrola zachowuje, zeruje i odtwarza r1 w symulatorze bez doliczania cykli. Nie jest testem skompilowanej poprawki. Dla stałego kierunku przy 50 i 60 Hz oraz naprzemiennego przy 50 Hz detektor nie zgłosił anomalii w trzech seriach po 300 ramek.

**Poprawka.** Po zapisaniu SREG zachować r1, wyzerować go i odtworzyć przed powrotem. Alternatywnie użyć własnego wyzerowanego rejestru dla obu ADC i TCNT0. Samo `clr r1` uszkodziłoby przerwane obliczenia. Sprawdzić czas do wystawienia PORTC po zmianie.

### 2. Pierwszy odczyt zegarowany może sygnalizować wciśnięte przyciski

**Odtworzone dla Mouse, Mega Drive i OFF.** [main.cpp, w. 298–310](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L298-L310), [main.cpp, w. 510–578](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L510-L578), [main.cpp, w. 815–842](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L815-L842).

W trybie domyślnym program wypełnia tylko fazy 0 i 1. Pierwsze zbocze przełącza stan, ale ISR natychmiast czyta dotychczasowe tablice. Pętla może czekać jeszcze około 4 ms. Fazy 2–7 po starcie zawierają zera, a po powrocie z poprzedniej sesji mogą zawierać stare dane.

| Ustawienie | Pierwsza ramka po starcie | Kolejna po 16 ms przerwy |
|---|---|---|
| Mouse | 3F 00 00 00 00 00 00 3F | 30 30 30 30 31 30 30 30 |
| Mega Drive | 3F 00 00 00 00 00 00 3F | 33 3F 33 3F 30 3F 33 3F |
| OFF | 3F 00 00 00 00 00 00 3F | 3F 3F 3F 3F 3F 3F 3F 3F |

Liczby szesnastkowe reprezentują sześć linii od bitu 0 w kolejności U, D, L, R, TRG1, TRG2. 00 oznacza oba triggery w stanie niskim. W trybie myszy cztery dolne bity przenoszą dane. Przy takim starcie program jednorazowo wykrywający urządzenie może dostać błędny identyfikator. Program regularnie ponawiający odczyt może tego nie ujawnić.

**Poprawka.** Utrzymywać osobno stan joysticka i pełną gotową ramkę wybranego trybu. Przed włączeniem przerwań przygotować odpowiedź startową. Pierwsze zbocze ma od razu wybrać aktualną ramkę. Samo wypełnienie zer jedynkami nie zapewni identyfikatora myszy.

### 3. Jedna ramka może zawierać fragmenty dwóch pomiarów

**Odtworzone przez dobranie chwili pierwszego zbocza.** [main.cpp, w. 233–261](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L233-L261), [main.cpp, w. 920–935](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L920-L935), [main.cpp, w. 983–1000](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L983-L1000), [main.cpp, w. 1090–1096](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L1090-L1096).

Podczas budowy ramki pętla osobno zmienia dane PORTD i kolejne elementy tablicy dla PORTC. Przerwanie może pobrać górną połowę X przed publikacją, a dolną po publikacji. W próbie ruchu w prawo poprzednie X było 0x00, nowe 0xFD (−3). Na wyjście trafiło **0x0D (+13)**. Wystarczyło rozpocząć odczyt tuż przed kopiowaniem tablicy, przy adresie 0x0C58. Ten przypadek jest niezależny od błędu r1.

**Poprawka.** Przygotować kompletną ramkę obu portów poza ISR, a na pierwszym zboczu zatrzasnąć indeks gotowego bufora do końca transmisji. Pętla nie może nadpisać używanego bufora. Przy dwóch buforach trzeba odroczyć kolejną publikację, jeśli oba są zajęte. Nie blokować przerwań na czas budowania ramki.

### 4. Kasowanie PCIF2 gubi oczekujące zbocze

**Odtworzone przez sterowanie chwilą zbocza.** [main.cpp, w. 190–221](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L190-L221), [main.cpp, w. 272–288](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L272-L288).

Po wejściu w PCINT2 sprzęt sam kasuje flagę. Zapis jedynki do PCIF2 kasuje również nowe zgłoszenie powstałe w trakcie ISR. [Dokumentacja ATmega328PB, PCIFR](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-E8A84799-A79A-4F43-ACFD-905174CD70FB.html).

- Zbocze po odczycie PD0 w obsłudze Timer0 ustawiło flagę. Timer skasował ją i PCINT nie został wykonany ani razu.
- Drugie szybkie zbocze po wystawieniu PORTC wewnątrz PCINT dało łącznie jedno wykonanie ISR. Pierwszy scenariusz może dotyczyć nawet pojedynczego zbocza.

**Poprawka.** Usunąć bezwarunkowe kasowanie PCIF2 z końca obu procedur. W inicjalizacji użyć bezpośredniego przypisania maski. Przy jednoczesnym timeout i zboczu rozstrzygać fazę na podstawie ostatniego obsłużonego poziomu i stabilnego stanu sekwencji. Samo usunięcie zapisów nie gwarantuje synchronizacji na granicy timeoutu.

## Średni priorytet

### 5. Pierwszy krok rolki może zniknąć

**Odtworzone na wejściach symulowanego pada 6-przyciskowego.** [main.cpp, w. 203–215](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L203-L215), [main.cpp, w. 533–562](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L533-L562).

Timer zeruje wszystkie trzy przyrosty przy pierwszym timeout po sekwencji. Jeśli już po odczycie przez hosta pętla wykryje Z, ale zrobi to przed tym zerowaniem, przyrost +1 zniknie. Licznik przytrzymania jest już ustawiony, więc następna próbka nie odtworzy kroku. W kontroli wysłano 01. Dla przesunięć początku odczytu o 2,7–3,3 ms względem końca wybranej iteracji pętli zaobserwowałem kolejno +1 w akumulatorze, 0 po 2 ms i 00 w następnej ramce. To przykładowe punkty czasowe, nie wyznaczone granice.

Dodatkowo operacje na czterobajtowych `volatile float` nie są atomowe na tym AVR. Przerwanie może wyzerować zmienną między dostępami do kolejnych bajtów. W deasemblacji zapis X zajmuje cztery instrukcje STS pod 0x0CBC–0x0CC8. Nie przypisuję tego dodatkowego ryzyka do odtworzonej utraty kroku, która wynika z samej kolejności zdarzeń.

**Poprawka.** Pętla powinna być jedynym właścicielem akumulatorów. Rozdzielić przyrost już zgłoszony i ruch zebrany później. Odbiór potwierdzać dla rzeczywiście odczytanych osi, uwzględniając hosty czytające tylko X i Y. Dla rolki ograniczyć zaległość, aby po długiej sesji bez odczytu Z nie odtworzyć serii starych zdarzeń.

### 6. Przytrzymanie MODE przy wyjściu z myszy może trwale przełączyć tryb

**Odtworzone.** [main.cpp, w. 510–531](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L510-L531), [main.cpp, w. 571–578](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L571-L578).

MODE pełni w myszy funkcję przycisku. Gdy host przestanie odpytywać adapter, po około sekundzie powraca tryb zwykły. Trzymany MODE zostaje uznany za nowe naciśnięcie. W teście 2 (Mouse) zmieniło się na 1 (Mega Drive), a po puszczeniu i odczekaniu 2,2 s EEPROM zawierał 1. Analogicznie warto sprawdzić X i Y, które zmieniają funkcję na autofire.

**Poprawka.** Po powrocie do trybu zwykłego uzbroić każdą funkcję konfiguracyjną dopiero po zaobserwowaniu zwolnienia przycisku. Zapisywać ustawienie tylko po świadomej zmianie.

### 7. Pojedyncze zbocze przełącza tryb na około sekundę, również w OFF

**Zachowanie potwierdzone, intencja do rozstrzygnięcia.** [main.cpp, w. 263–274](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L263-L274), [main.cpp, w. 529–569](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L529-L569), [main.cpp, w. 1098–1123](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L1098-L1123).

Przy wciśniętym lewo w OFF adapter zwracał 3B, 10 ms po jednym zboczu 3F, a po 1020 ms ponownie 3B. Pętla po wejściu w tryb zegarowany wyłącza też autofire. Taki efekt może być zamierzony, jeśli OFF ma symulować odłączone urządzenie podczas sondowania portu. Jeśli OFF ma zachowywać funkcję joysticka niezależnie od MSX_OUT, obecny kod tego nie zapewnia.

**Zalecenie.** Najpierw ustalić zachowanie OFF dla programów wykrywających mysz. Rozważyć natychmiastową odpowiedź na pierwsze zbocze, ale odroczyć trwałą zmianę stanu i reset autofire do potwierdzenia sekwencji.

## Pozostałe obserwacje

- **Konwersja ruchu.** Bezpośrednie rzutowanie ujemnego float na uint8_t przy wartości po obcięciu poniżej zera ma niezdefiniowane zachowanie w C++. Ograniczyć zakres, skonwertować najpierw do int8_t, potem do uint8_t. Warto rozważyć arytmetykę stałoprzecinkową, np. 18 dziesiątych na krok. [Reguła C++](https://eel.is/c%2B%2Bdraft/conv.fpint). [main.cpp, w. 925–933](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L925-L933).
- **Prędkość.** Sprawdzanie limitu przed dodaniem 1,8 pozwala przejść z 9 na 10,8. Dodatkowe losowe przesunięcie może zwiększyć wynik do 11. Dla Z warunek dodawania przesunięcia obejmuje +2 i +3, lecz pomija −2 i −3. Jeśli asymetria nie jest zamierzona, stosować wartość bezwzględną i ograniczać wynik końcowy. [main.cpp, w. 535–557](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L535-L557), [main.cpp, w. 930–932](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L930-L932).
- **Czas przytrzymania.** Komentarz podaje 172,8 ms. Licznik rośnie w pętli zawierającej 4 ms oczekiwania. Od próbki 1 do 120 w modelu upłynęło 500,18 ms. Prędkość autofire również zależy od czasu pętli. Bity 5, 4 i 3 dają okresy 64, 32 i 16 iteracji. [main.cpp, w. 149–161](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L149-L161), [main.cpp, w. 467–507](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L467-L507).
- **Rozpoznawanie pada.** Decyzja o sześciu przyciskach zależy tylko od niskich U i D w fazie 5. Wynik testu L i R w zmiennej joy_is_3_keys nie jest wykorzystywany. Rozważyć sprawdzenie pełnej sygnatury i zachowania klonów przy kolejnej fazie. W trybie Mega Drive emulowana jest sygnatura sześciu przycisków także bez rozpoznanego pada sześcioprzyciskowego. [main.cpp, w. 759–806](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L759-L806), [main.cpp, w. 868–918](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L868-L918).
- **Dokumentacja.** START daje także TRG1, C daje TRG2. A kasuje autofire 1, B lub C kasują autofire 2, a START nie kasuje autofire 1. W instrukcji programowania widnieje ATmega329pb-m, podczas gdy PCB i konfiguracja wskazują ATmega328PB-M. [README](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/README.md), [main.cpp, w. 457–465](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L457-L465), [main.cpp, w. 824–833](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L824-L833).

## Kolejność prac i test na sprzęcie

1. Zabezpieczyć r1 i poprawić obsługę flag. Porównać czasy od obu zboczy PD0 do stabilnego PORTD i PORTC przed zmianą i po niej.
2. Przygotować pierwszą ramkę zawczasu i zatrzaskiwać ją na czas odczytu. Zarejestrować MSX_OUT, cztery kierunki i dwa triggery od pierwszego zapytania po starcie, następnie po ponad sekundzie przerwy. Powtórzyć dla wszystkich ustawień.
3. Oddzielić akumulatory od transmisji. Sprawdzić ruch w prawo przeplatany spoczynkiem, pojedyncze Z i Y oraz odczyty cztero- i ośmiofazowe przy 50 i 60 Hz. Zmieniać odstęp od ostatniego zbocza wokół 1,44 ms.
4. Sprawdzić wyjście z programu z wciśniętym MODE, X i Y oraz powrót zasilania. Ustalić oczekiwane zachowanie OFF i opisać je w README.

## Powtórzenie prób

Skrypt `audyt.cjs` przyjmuje ścieżkę do oryginalnego HEX. Używa adresów instrukcji i danych tej konkretnej wersji, dlatego sprawdza sumę obrazu. Po zmianie firmware’u trzeba ponownie zmapować punkty obserwacji z pliku ELF. Testy celowane wyzwalają zbocze przy określonej instrukcji, a serie 50/60 Hz korzystają z zegara symulacji. Detektor serii sprawdza liczbę wywołań ISR, zakres X od −12 do 0, zwolnienie triggerów oraz dane Y, identyfikatora, przycisków dodatkowych i Z. Nie wykrywa wszystkich możliwych błędów ruchu.

Zapisz kod z załącznika na końcu raportu jako `audyt.cjs` w pustym katalogu. Umieść tam również `firmware.hex` z audytowanej wersji i wykonaj poniższe polecenia. Testowano z Node.js 26.14.0.

```powershell
npm install --ignore-scripts --no-save avr8js@0.21.0
node .\audyt.cjs .\firmware.hex
```

Skrypt nie korzysta z programatora ani z portu szeregowego. Poniżej pełny zapis uruchomienia.

```text
Mouse 3f 00 00 00 00 00 00 3f  |  30 30 30 30 31 30 30 30  | ISR 16
MD 3f 00 00 00 00 00 00 3f  |  33 3f 33 3f 30 3f 33 3f  | ISR 16
OFF 3f 00 00 00 00 00 00 3f  |  3f 3f 3f 3f 3f 3f 3f 3f  | ISR 16
Zbocze w Timer0: PCIF2 1 -> 0 ISR 0 default 1
Drugie zbocze w PCINT: ISR 1 faza 2
OFF, trzymane lewo, przed / po 10 ms / po 1020 ms: 3b 3f 3b
Ruch w prawo, X stary / nowy / wysłany: 00 fd 0d ramka: 30 3d 30 30 31 30 30 30
Z, przesunięcie 0 us, dz po próbce / +2ms / wysłane: 1 1 01
Z, przesunięcie 2700 us, dz po próbce / +2ms / wysłane: 1 0 00
Z, przesunięcie 2900 us, dz po próbce / +2ms / wysłane: 1 0 00
Z, przesunięcie 3100 us, dz po próbce / +2ms / wysłane: 1 0 00
Z, przesunięcie 3300 us, dz po próbce / +2ms / wysłane: 1 0 00
MODE trzymany po zakończeniu odczytu myszy, podczas / po / EEPROM: 2 1 1
Od próbki 1 do 120 przy trzymaniu Z, ms: 500.184875
HEX, stały kierunek w prawo, 50 Hz, anomalie na 300 ramek: 0 []
HEX, stały kierunek w prawo, 60 Hz, anomalie na 300 ramek: 0 []
HEX, prawo / zwolnienie, 50 Hz, anomalie na 300 ramek: 0 []
HEX, prawo / zwolnienie, 60 Hz, anomalie na 300 ramek: 1 [[248,12,8,"00 3c 30 30 31 30 30 30"]]
Przerwanie z niezerowym r1: [["146","Z","801c"],["158","Z","8014"],["TCNT0",127,"r1 na wejściu",127]]
Kontrola r1, prawo / zwolnienie, 60 Hz, anomalie na 300 ramek: 0 []
Przerwanie z niezerowym r1: [["146","Z","11c"],["158","Z","114"],["TCNT0",0,"r1 na wejściu",127]]
```

<details>
<summary>Załącznik do raportu · kod symulacji audyt.cjs</summary>

```javascript
// JoyMegaAvr3 34e1c3f, Node.js + avr8js@0.21.0. Symulacja cyfrowa bez sprzętu.
// node audyt.cjs "ścieżka do firmware.hex"
const a = require('avr8js'), fs = require('node:fs'), assert = require('node:assert/strict');
const image=Buffer.alloc(4772,255);
for(const line of fs.readFileSync(process.argv[2],'utf8').trim().split(/\r?\n/)){
  assert.equal(line[0],':');
  const b=Buffer.from(line.slice(1),'hex');
  assert.equal(b.reduce((s,n)=>s+n,0)%256,0);
  if(b[3]===1)break;
  assert.equal(b[3],0);
  b.copy(image,b.readUInt16BE(1),4,4+b[0]);
}
assert.equal(require('node:crypto').createHash('sha256').update(image).digest('hex'),
  '52315e839c39c405ea4898692c969770d6578a87377e653a0215863c9b23dd16');
function board(mode=2,control=false){
  const flash = new Uint16Array(16384);
  new Uint8Array(flash.buffer).set(image);
  const cpu=new a.CPU(flash,2048), mem=cpu.data;
  const b=new a.AVRIOPort(cpu,a.portBConfig), c=new a.AVRIOPort(cpu,a.portCConfig);
  const d=new a.AVRIOPort(cpu,a.portDConfig);
  const ee=new a.EEPROMMemoryBackend(1024);
  ee.memory[0]=mode;
  new a.AVREEPROM(cpu,ee);
  new a.AVRTimer(cpu,a.timer0Config);
  new a.AVRTimer(cpu,a.timer1Config);
  let high=false, pcint=0, saved=0;
  const trace=[];
  for(const pin of [0,1,2,7]) b.setPin(pin,true);
  for(const pin of [6,7]) d.setPin(pin,true);
  function step(){
    // Wariant kontrolny modeluje tylko ochronę r1, bez kosztu czasowego.
    if(cpu.pc===0x12e/2){
      pcint++;
      saved=mem[1];
      if(control)mem[1]=0;
    }
    if(saved){
      const pc=cpu.pc*2;
      if(pc===0x146 || pc===0x158) trace.push([pc.toString(16),'Z',((mem[31]<<8)|mem[30]).toString(16)]);
      if(pc===0x174) trace.push(['TCNT0',mem[1],'r1 na wejściu',saved]);
      if(pc===0x186){
        if(control)mem[1]=saved;
        saved=0;
      }
    }
    a.avrInstruction(cpu);cpu.tick();
  }
  function until(t){while(cpu.cycles<t) step();}
  function us(n){until(cpu.cycles+8*n);}
  function at(addr){
    const limit=cpu.cycles+100000;
    while(cpu.pc!==addr/2 && cpu.cycles<limit) step();
    assert.equal(cpu.pc*2,addr);
  }
  function edge(){high=!high; d.setPin(0,high);}
  function read(){
    // Kolejność bitów od najmłodszego: U D L R TRG1 TRG2. 1 = stan wysoki.
    const x=mem[0x28], y=mem[0x2b];
    return ((x>>5)&1)|((x>>3)&2)|((x>>1)&4)|((x<<1)&8)|((y<<3)&48);
  }
  function packet(n=8,interval=50){
    const samples=[];
    for(let i=0;i<n;i++){edge();us(20);samples.push(read());us(interval-20);}
    return samples;
  }
  us(2000);
  assert.equal(mem[0x10e],mode);
  assert.equal(read(),63);
  return {cpu,mem,b,c,d,at,step,edge,read,packet,us,until,trace,ee,count:()=>pcint};
}
const hex=arr=>arr.map(x=>x.toString(16).padStart(2,'0')).join(' ');
for(const mode of [2,1,0]){
  const s=board(mode);
  const first=s.packet();
  s.us(16000);
  const next=s.packet();
  console.log(['OFF','MD','Mouse'][mode],hex(first),' | ',hex(next),' | ISR',s.count());
}
{
  const s=board();
  s.at(0x230); // po odczycie PD0=0 w TIMER0_COMPA
  s.edge();
  const flag=s.mem[0x3b]&4;
  s.us(30);
  console.log('Zbocze w Timer0: PCIF2',flag>>2,'->',(s.mem[0x3b]&4)>>2,'ISR',s.count(),'default',s.mem[0x10f]);
}
{
  const s=board();
  s.edge();s.at(0x15c); // po wystawieniu PORTC, przed zapisem PCIFR
  s.edge();s.us(40);
  console.log('Drugie zbocze w PCINT: ISR',s.count(),'faza',s.mem[0x100]);
}
{
  const s=board(0);
  s.b.setPin(0,false);
  s.us(5000);
  const left=s.read();
  s.edge();s.us(10000);const during=s.read();
  s.us(1010000);
  console.log('OFF, trzymane lewo, przed / po 10 ms / po 1020 ms:',hex([left,during,s.read()]));
}
{
  const s=board();
  s.packet();s.us(6000);
  s.b.setPin(1,false); // prawo
  s.at(0x75a);s.step(); // koniec pierwszej pętli z kierunkiem
  s.at(0xc58); // po wyliczeniu nowej ramki, przed kopiowaniem do portc_phase_full
  const raw=x=>((x>>5)&1)|((x>>3)&2)|((x>>1)&4)|((x<<1)&8);
  const xAt=p=>(raw(s.mem[p+1])<<4)|raw(s.mem[p+2]);
  const old=xAt(0x113), next=xAt(0x123);
  const p=s.packet();
  const got=((p[0]&15)<<4)|(p[1]&15);
  console.log('Ruch w prawo, X stary / nowy / wysłany:',hex([old,next,got]),'ramka:',hex(p));
}
// Pad 6-przyciskowy. TH przełącza stany fazy identyfikacji i przycisku Z.
function padZ(s,button='Z'){
  let phase=0, pressed=false;
  s.d.addListener((v,old)=>{
    if(!((v^old)&32))return;
    phase=(phase+1)%8;
    s.d.setPin(6,phase!==5 && !(phase===6 && pressed && button==='Z'));
    s.d.setPin(7,phase!==5);
    for (const pin of [0,1]) s.b.setPin(pin,![1,3,5].includes(phase) && !(phase===6 && pressed && button===(pin?'MODE':'X')));
  });
  return value=>{pressed=value};
}
for(const delay of [0,2700,2900,3100,3300]){
  const s=board(),press=padZ(s);
  s.packet();s.us(6000);s.at(0x75a);
  s.us(delay);
  s.packet(); // odczyt przed naciśnięciem
  press(true);
  s.at(0x75a);
  const z=()=>new DataView(s.mem.buffer).getFloat32(0x12b,true);
  const captured=z();
  s.us(2000);
  const later=z();
  s.us(11000);
  const p=s.packet();
  console.log('Z, przesunięcie',delay,'us, dz po próbce / +2ms / wysłane:',captured,later,hex([((p[6]&15)<<4)|(p[7]&15)]));
}
{
  const s=board(),press=padZ(s,'MODE');
  s.packet();s.us(10000);press(true);s.us(30000);
  const mode=s.mem[0x10e];
  s.us(1000000);
  const after=s.mem[0x10e];
  press(false);s.us(2200000);
  console.log('MODE trzymany po zakończeniu odczytu myszy, podczas / po / EEPROM:',mode,after,s.ee.memory[0]);
}
{
  const s=board(),press=padZ(s);
  s.packet();s.us(10000);press(true);
  let first=0;
  for(let i=0;i<130;i++){
    s.at(0x75a);s.step();
    if(s.mem[0x12f]===1)first=s.cpu.cycles;
    if(s.mem[0x12f]===120){
      console.log('Od próbki 1 do 120 przy trzymaniu Z, ms:',(s.cpu.cycles-first)/8000);
      break;
    }
  }
}
// Równe odstępy w cyklach CPU, bez wyzwalania na adresie instrukcji.
for(const [change,hz,control] of [[false,50],[false,60],[true,50],[true,60,false],[true,60,true]]){
  const s=board(2,control);
  s.packet();s.us(8000);
  s.b.setPin(1,false);
  const t0=s.cpu.cycles;
  const anomalies=[];
  for(let i=1;i<=300;i++){
    s.until(t0+Math.round(i*8000000/hz));
    if(change)s.b.setPin(1,i%2===0);
    const before=s.count(), p=s.packet();
    const x=(((p[0]&15)<<4)|(p[1]&15))<<24>>24;
    if(x>0||x< -12||s.count()-before!==8||p.some(v=>(v&48)!==48)||hex(p.slice(2))!=='30 30 31 30 30 30'){
      anomalies.push([i,x,s.count()-before,hex(p)]);
    }
  }
  console.log(control?'Kontrola r1,':'HEX,',change?'prawo / zwolnienie,':'stały kierunek w prawo,',hz,'Hz, anomalie na 300 ramek:',anomalies.length,JSON.stringify(anomalies.slice(0,5)));
  if(s.trace.length) console.log('Przerwanie z niezerowym r1:',JSON.stringify(s.trace.slice(0,6)));
}
```

</details>
