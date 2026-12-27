# JoyMegaAvr3 1.1 • Autofire 12 Hz

Wersja 1.1 zastępuje trzy prędkości autofire jedną. Zmiana dotyczy zwykłego joysticka. Bootloader, protokół aktualizacji i JMFLASH 1.0.3 pozostają zgodne z 1.0. Nie zmieniano funkcji jittera, mapowania myszy ani przycisków Mega Drive.

## Sterowanie

| Przycisk | Działanie |
|---|---|
| X | Autofire A, wyjście TRG1 |
| Y | Autofire B, wyjście TRG2 |
| Z | Wyłączenie obu kanałów |
| A | Ręczny TRG1 i wyłączenie autofire A |
| B lub C | Ręczny TRG2 i wyłączenie autofire B |
| START | Ręczny TRG1 bez kasowania autofire |

**Krótkie naciśnięcie** X lub Y przełącza ogień ciągły. Pierwszy impuls pojawia się od razu po wykryciu naciśnięcia. Przytrzymanie przez około **250 ms** lub dłużej daje serię kończącą się po puszczeniu. Jeśli kanał już strzela, kolejne naciśnięcie zachowuje jego rytm do puszczenia, a następnie go wyłącza. Oba kanały mogą pracować jednocześnie.

Po anulowaniu autofire trzeba puścić X lub Y przed następnym włączeniem. Przejście do transmisji zegarowanej wyłącza oba kanały. Po powrocie do joysticka puszczenie przytrzymanego X lub Y nie włączy automatycznego ognia. Stan autofire nie jest zapisywany w EEPROM.

## Aktualizacja z 1.0

1. Jeżeli masz już JMFLASH 1.0.3 i UPDATE.BAT, podmień na nośniku Nextora tylko [JOYMEGA.JM3](../dist/1.1/MSX/JOYMEGA.JM3). Możesz również skopiować cały [katalog MSX](../dist/1.1/MSX). Wsad ma 9232 bajty. CRC32 dopełnionej aplikacji wynosi `75C91677`.
2. W DOS przytrzymaj A + START + GÓRA przez około 3 sekundy. Puść po rozpoczęciu naprzemiennego migania czerwonej i niebieskiej diody.
3. Na JOY 1 sprawdź wersje poleceniem `JMFLASH /P1 /CHECK JOYMEGA.JM3`. Oczekuj `Installed 1.0`, `File 1.1` i `File is NEWER.`. Wpisz `UPDATE` i potwierdź Y. Na JOY 2 zamień /P1 na /P2 i zamiast UPDATE wpisz `JMFLASH /P2 JOYMEGA.JM3`.
4. Poczekaj na `Verified  1.1` i uruchomienie adaptera. Aby potwierdzić stan po restarcie, wejdź ponownie w tryb aktualizacji, powtórz /CHECK i sprawdź `Same version and CRC32.` oraz `Backup available.`. Wyjdź przez `JMFLASH /P1 /RUN` na wybranym porcie.

Jeśli planujesz sprawdzić powrót do 1.0, **nie wgrywaj wcześniej 1.1 po raz drugi**. Rozpoczęcie następnej instalacji zastępuje poprzednią kopię zapasową. Po udanej aktualizacji z 1.0 powrót jest dostępny przez `JMFLASH /P1 /ROLLBACK` lub odpowiednik dla JOY 2. Operacja usuwa bieżącą kopię 1.1.

Pełny obraz [FACTORY.HEX](../dist/1.1/ISP/FACTORY.HEX) służy wyłącznie do instalacji lub naprawy przez ISP. Przy pierwszej instalacji zastosuj [procedurę ISP z wersji 1.0](Firmware-1.0.md#pierwsza-instalacja-przez-isp) z plikiem z katalogu 1.1.

## Implementacja i weryfikacja

Timer1 pracuje nadal z częstotliwością 1 MHz. Kanały porównania A i B mają niezależne fazy. Każde następne zbocze jest wyznaczone względem poprzedniego terminu co 41 667 µs. Daje to nominalnie 12 Hz i wypełnienie 50%. Po sześciu półokresach naciśnięcie traktowane jest jako przytrzymanie. Program sprawdza puszczenie przycisku w dwóch kolejnych próbkach i klasyfikuje je na podstawie pierwszej. Dokładna granica zależy od chwili próbkowania pada.

Testy wykonano na skompilowanym obrazie w symulacji. Wersja 1.1 czeka na sprawdzenie na sprzęcie.

- Aplikacja zajmuje 3686 bajtów. Symulator zmierzył 11,9999 Hz na każdym kanale przy nominalnym zegarze 8 MHz. Dla 50 i 60 odczytów na sekundę wykryto 24 impulsy w dwie sekundy w każdej z dziesięciu sprawdzonych faz próbkowania.
- Sprawdzono czasy 80, 235, 265 i 580 ms, pracę równoczesną, anulowanie, zmianę trybu i blokadę samoczynnego wznowienia.
- Przetestowano transfer 72 stron z JMFLASH 1.0.3 do modelu AVR z obrazem fabrycznym 1.0, zatwierdzenie 1.1, odtworzenie po przerwaniu kopiowania i rollback do 1.0. Porównano także binarnie obszar bootloadera obu wersji.
- Odtworzono po 3072 ramki dla każdego portu w procedurach myszy SymbOS 4 MSX i G9K. Nie odnotowano odcięcia myszy.

Budowanie i uruchamianie testów opisuje [instrukcja 1.0](Firmware-1.0.md#budowanie-i-format). Testy migracji korzystają z zachowanych plików w `dist/1.0`.
