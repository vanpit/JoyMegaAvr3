# JoyMegaAvr3 1.2 • Mysz w SymbOS 4

Wersja do testów na sprzęcie. Przeszła symulację AVR i Z80. Zachowuje autofire 12 Hz z [1.1](Firmware-1.1.md), bootloader i JMFLASH 1.0.3. Rozmiar aplikacji wynosi 4568 z 9216 bajtów. Wsad JOYMEGA.JM3 ma 9232 bajty. CRC32 dopełnionej aplikacji wynosi `AE1048EC`.

## Aktualizacja z 1.0 lub 1.1

1. Skopiuj pliki z [katalogu MSX](../dist/1.2/MSX) do jednego katalogu na nośniku Nextora. Jeśli masz JMFLASH 1.0.3 i UPDATE.BAT, wystarczy wymienić JOYMEGA.JM3.
2. W Nextor DOS przytrzymaj **A + START + GÓRA** przez około 2–3 sekundy. Puść po rozpoczęciu naprzemiennego migania czerwonej i niebieskiej diody.
3. Dla JOY 1 wpisz `JMFLASH /P1 /CHECK JOYMEGA.JM3`. Sprawdź zainstalowaną wersję i `File 1.2`, następnie wpisz `UPDATE` i potwierdź Y. Dla JOY 2 użyj /P2 przy sprawdzaniu i uruchom `JMFLASH /P2 JOYMEGA.JM3`. UPDATE.BAT zawsze używa JOY 1.
4. Poczekaj na `Verified  1.2` i uruchomienie adaptera. Aby sprawdzić zapis, ponownie wejdź do bootloadera, wykonaj /CHECK i sprawdź `Same version and CRC32.`. Wyjdź poleceniem `JMFLASH /P1 /RUN` lub odpowiednikiem dla JOY 2.

Jeżeli po aktualizacji widzisz `Backup available.`, możesz wrócić do poprzedniego firmware poleceniem `JMFLASH /P1 /ROLLBACK` na wybranym porcie. Kolejna instalacja nadpisuje kopię. Do sprawdzenia zapisu wystarczy /CHECK.

Pełny [FACTORY.HEX](../dist/1.2/ISP/FACTORY.HEX) zawiera aplikację, kopię i bootloader. Przy pierwszej instalacji lub naprawie przez ISP stosuj [instrukcję ISP](Firmware-1.0.md#pierwsza-instalacja-przez-isp) z plikiem z wersji 1.2.

## Ruch kursora

Pierwsze wykryte naciśnięcie daje od razu jeden krok na każdej aktywnej osi. Krótkie naciśnięcie może zakończyć się przed odczytem MSX. Adapter zachowa przesunięcie do wysłania. Krok oznacza jednostkę raportu myszy. Liczba pikseli zależy od ustawień systemu.

| Czas trzymania kierunku | Prędkość w trybie zwykłym |
|---|---|
| 0–120 ms | Jeden krok na początku, potem pauza |
| 120–300 ms | Od 25 do 90 kroków/s |
| 300–700 ms | Od 90 do 360 kroków/s |
| 700–1000 ms | Od 360 do 480 kroków/s |
| Powyżej 1 s | 480 kroków/s |

**C** trzymane od początku ruchu daje jeden krok, 200 ms pauzy, następnie 20 kroków/s. Wciśnięcie C podczas ruchu przełącza na precyzyjne tempo bez dodatkowego kroku. Po zwolnieniu C przyspieszanie zaczyna się od 25 kroków/s. Zmiana na przeciwny kierunek rozpoczyna ruch od nowa. Dodanie składowej po skosie zachowuje rozpęd. Po pierwszym kroku ruch po przekątnej wykorzystuje 70,7% prędkości na każdej osi.

W aktywnym trybie myszy Timer1 wyznacza 300 odczytów pada na sekundę. Daje to nominalnie 6 próbek przy 50 Hz i 5 przy 60 Hz. Po zwolnieniu kierunku adapter nie generuje dalszych kroków. Niewysłane całe kroki oczekują na odczyt do limitu ±31 na oś, aby ograniczyć skok po długiej przerwie. Przyciski Y i Z obsługują rolkę. Usunięto losowe zmiany przesunięcia X, Y i rolki.

## Zgodność z SymbOS 4

[Analiza sterownika](SymbOS4-JoyMegaAvr3.md) wykazała, że 16 kolejnych par `FF FF` powoduje wyłączenie odczytu. Firmware liczy odebrane pary X/Y. Jeżeli po 12 takich parach kolejna również miałaby wartość −1, −1, adapter wysyła 0, 0 i zachowuje ruch. W następnym odczycie zwraca −1, −1 po puszczeniu kierunku lub −2, −2 przy kolejnym takim samym kroku. Przycisków i rolki to odroczenie nie obejmuje. Ponowny odczyt już pobranej osi przed przygotowaniem nowej ramki daje zero.

## Wyniki symulacji

- Wykryte naciśnięcia trwające 8 ms dały po jednym kroku w ośmiu kierunkach z C i bez C. Sprawdzono też niepełne odczyty, zmianę kierunku przy pełnej prędkości, rolkę, przyciski i autofire.
- Przy 50 i 60 Hz po 100, 300, 500, 1000 i 2000 ms odczytano odpowiednio 1, 11, 42, 225 i 705 kroków na jednej osi. Przy pełnej prędkości w badanej serii odczytano 9 lub 10 kroków przy 50 Hz oraz 8 przy 60 Hz. Rzeczywiste czasy zależą od zegara adaptera i odpytywania przez komputer.
- Odtworzono po 3072 ramki na obu portach w obu procedurach Z80 z SymbOS 4 MSX i G9K, łącznie 12 288 ramek bez odcięcia. W dodatkowym teście 13 i 14 kolejnych naciśnięć po skosie zmieniło współrzędne ze (100, 100) na (113, 113) i (114, 114). Próba kontrolna z 16 niezmodyfikowanymi parami FF FF wyłączała port.
- Testy bootloadera objęły transfer 72 stron, COMMIT, RUN, przerwanie zapisu i rollback dla obrazów początkowych 1.0 i 1.1. Obszar bootloadera pozostał identyczny.

Do odtworzenia testów użyj [środowiska opisanego w 1.0](Firmware-1.0.md#budowanie-i-format). Ostatnie polecenie wymaga osobnego oryginalnego archiwum SymbOS MSX 4.0 wskazanego w analizie sterownika. Uruchom z katalogu projektu w podanej kolejności.

```text
python tools/build.py
node Tests/adapter.cjs
python Tests/nextor.py
node Tests/loader.cjs
node Tests/loader.cjs 1.0
python Tests/symbos.py SymbOS4-MSX.zip
```

## Próba na NMS8245

W trybie czerwonej diody sprawdź krótkie ruchy, ustawienie kursora na małym elemencie z C i przeciąganie z A. Przytrzymaj prawo i dół przez kilka sekund z C i bez C, a potem wróć w lewo i w górę. Sprawdź, czy po puszczeniu kursor staje i czy po zmianie kierunku mysz nadal reaguje. Na koniec sprawdź rolkę i autofire w trybie joysticka. Wynik sprzętowy dla 1.2 pozostaje do potwierdzenia.
