# JoyMegaAvr3 1.4 • Ochrona przed przypadkowym włączeniem autofire

[Pliki dla MSX](../dist/1.4/MSX) · [Sumy SHA-256](../dist/1.4/SHA256SUMS.txt) · [Instalacja i odzyskiwanie](Firmware-1.0.md)

W symulacji wersji 1.3 jedna próbka Y podczas rozruchu wystarczyła do uruchomienia ciągłego TRG2. Po przejściu wszystkich wejść w stan wysoki seria trwała nadal. W 1.4 ta sama próba pozostawiła oba wyjścia zwolnione. Nie zarejestrowano sygnałów odbiornika podczas awarii NMS8245, więc jej fizyczna przyczyna pozostaje do potwierdzenia.

## Zachowanie

- Przez pierwsze 500 ms od startu aplikacji adapter blokuje lokalne przełączanie autofire i trybu. Każdy z przycisków X, Y i MODE wymaga następnie trzech kolejnych odczytów zwolnienia i trzech odczytów naciśnięcia z prawidłowym identyfikatorem pada sześcioprzyciskowego. Przycisk trzymany od startu trzeba puścić i nacisnąć ponownie.
- Pierwszy impuls pojawia się po potwierdzeniu naciśnięcia. Od tej chwili liczy się próg około 250 ms rozróżniający krótkie naciśnięcie i przytrzymanie. Z kasuje obie serie, A kasuje pierwszą, B lub C drugą.
- Brak identyfikacji przerywa gest w trakcie przytrzymania. Już zatrzaśnięta seria wyłącza się po 12 kolejnych brakach identyfikacji (około 50 ms). Odbiornik, który po utracie łączności radiowej nadal emuluje pada sześcioprzyciskowego, pozostaje widoczny dla AVR.
- Kierunki, A/B/C/START, pakiety dla hosta i kombinacja aktualizacji nie przechodzą przez nowy filtr. Bootloader i JMFLASH 1.0.3 pozostały bez zmian.

## Aktualizacja przez Nextor DOS 2

Skopiuj trzy pliki MSX do jednego katalogu. Użyj standardowego zegara Z80 i wyłącz programy obsługujące PSG w tle. Przytrzymaj A + START + GÓRA przez około 2,1 s do naprzemiennego migania LED. Dla JOY 1 uruchom `UPDATE`, dla JOY 2 wpisz `JMFLASH /P2 JOYMEGA.JM3`. Sprawdź wersje przed potwierdzeniem Y. Poczekaj na `Verified  1.4` i `Starting adapter`. CRC32 aplikacji wynosi `798981E3`.

## Regresja w symulacji

| Test | Wynik |
|---|---|
| AVR8js, start i ponowne podłączenie | PASS. Próbki X/Y/MODE, długie przytrzymanie od startu, krótki impuls po uzbrojeniu, brak pada, utrata identyfikacji i powrót |
| Sterowanie i aktualizacja | PASS. Ręczne przyciski przy starcie, zmiana trybu i EEPROM, wejście do bootloadera, autofire obu kanałów 11,9999 Hz |
| Mysz i SymbOS 4 | PASS. Ruch 50/60 Hz, precyzja, rolka, odczyty częściowe, zabezpieczenie FF, 3072 ramki na każdy z dwóch portów w obu odmianach MSX i G9K oraz próby skosu |
| JMFLASH i bootloader | PASS. Z80 i model AVR, aktualizacja z 1.0, 1.1, 1.2 i 1.3, porównanie obrazu po 72 stronach, powrót do każdej wersji, RUN, uszkodzenia i przerwany zapis |

Na NMS8245 pozostaje sprawdzić serię zimnych startów z odbiornikiem, działanie menu Carnivore2 i SofaRun oraz kontrolowane włączenie i kasowanie serii Y przyciskiem Z. Przy nawrocie objawu warto sprawdzić reakcję na Z przed wyłączeniem zasilania i zmierzyć TRG2 w celu odróżnienia stałego zera od serii 12 Hz.
