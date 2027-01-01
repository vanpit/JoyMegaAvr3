# JoyMegaAvr3 1.5 • Stabilizacja odbiornika

[Pliki dla MSX](../dist/1.5/MSX) · [Sumy SHA-256](../dist/1.5/SHA256SUMS.txt) · [Instalacja i odzyskiwanie](Firmware-1.0.md)

Po zgłoszeniu sporadycznego TRG1 na jednym z trzech adapterów z wersją 1.4 dodano okres stabilizacji. Fizyczna przyczyna zdarzeń TRG1 i TRG2 na NMS8245 pozostaje nieustalona.

## Od uruchomienia aplikacji AVR

| Czas | Zachowanie |
|---|---|
| 0–2 s | Obie diody migają razem 10 razy po 100 ms światła i 100 ms przerwy. TH pozostaje wysoki, wszystkie kierunki i triggery są zwolnione. Adapter ignoruje stroby MSX. |
| 2 s | Aplikacja zeruje stany autofire, filtry przycisków i liczniki transmisji oraz ustawia neutralne bufory. |
| 2–2,05 s | Adapter wykonuje 12 sekwencji odczytu pada. Wyniki są odrzucane, także dla kombinacji aktualizacji. |
| Od około 2,05 s | Działają zwykłe przyciski, kierunki, komunikacja z hostem i wykrywanie kombinacji aktualizacji. Diody sygnalizują tryb. |
| Od około 2,5 s | Kończy się zachowana z 1.4 blokada lokalnego przełączania autofire i trybu. Każdy z X, Y i MODE wymaga trzech odczytów zwolnienia, następnie trzech odczytów naciśnięcia. |

Przed włączeniem wyjść AVR zapisuje do ich rejestrów poziomy nieaktywne. Czas liczony jest od wejścia do aplikacji po bootloaderze, również po RUN z JMFLASH. Bootloader nadal sam sprawdza kombinację ratunkową. Reset MSX bez restartu AVR nie uruchamia stabilizacji ponownie.

## Aktualizacja

W Nextor DOS 2 przy standardowym zegarze Z80 wyłącz obsługę myszy i PSG w tle. Skopiuj wszystkie trzy pliki z katalogu MSX. Przytrzymaj A + START + GÓRA do naprzemiennego migania LED, następnie puść. Na JOY 1 uruchom `UPDATE`, na JOY 2 wpisz `JMFLASH /P2 JOYMEGA.JM3`. Sprawdź wersję pliku przed potwierdzeniem Y. Poczekaj na `Verified  1.5` i `Starting adapter`, a następnie na zakończenie wspólnych mignięć.

CRC32 aplikacji wynosi `00DDC7EF`. Aplikacja zajmuje 5158 z 9216 bajtów. Bootloader oraz JMFLASH 1.0.3 pozostały bez zmian.

## Weryfikacja

- AVR8js przy 8 MHz wykazał 10 synchronicznych mignięć. Pierwsze opadające zbocze TH nastąpiło po 2000,124 ms, a pierwszy zwykły odczyt po 2050,254 ms. Test objął aktywne wejścia pada i stroby hosta podczas rozruchu.
- Regresja AVR objęła trzy tryby, wejście do aktualizacji, EEPROM, zaniki identyfikacji, ponowne podłączenie, autofire obu kanałów 12 Hz oraz ruch myszy przy 50 i 60 Hz.
- SymbOS 4 MSX i G9K przeszedł testy na obu portach po 3072 ramki na kombinację oraz oba warianty przenoszenia ruchu po skosie.
- Symulacja Z80 i AVR objęła oba porty, przesłanie 72 stron, weryfikację, RUN, aktualizację z każdej wersji 1.0–1.4 i powrót do niej, przerwany zapis oraz uszkodzenia obrazu.

Na NMS8245 sprawdź przede wszystkim zimne starty adaptera, na którym wystąpił TRG1. Zanotuj, czy objaw pojawia się jeszcze podczas wspólnego migania, czy dopiero po nim, oraz czy Z kasuje problem. Warto rozróżnić wyłączenie zasilania od resetu samego komputera.
