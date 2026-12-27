# JoyMegaAvr3 1.0 • Instalacja i aktualizacja

**Firmware 1.0 i JMFLASH 1.0.3.** Po pierwszym programowaniu przez ISP sprawdzono odczytem całą pamięć Flash i EEPROM. Na Philipsie NMS8245 ponowna instalacja 1.0 przez port JOY zakończyła się poprawnym COMMIT i RUN. [Raport z testów](NMS8245.md) opisuje również wcześniejsze błędy i zakres weryfikacji.

## Co skopiować

Poniższe ścieżki są względne wobec [dist/1.0](../dist/1.0). Pobieraj pliki w postaci oryginalnej (Raw). Do sprawdzenia pobranych plików służą [sumy SHA-256](../dist/1.0/SHA256SUMS.txt).

| Plik | Przeznaczenie |
|---|---|
| `ISP/FACTORY.HEX` | Obraz całej Flash do pierwszej instalacji lub naprawy przez ISP. Zawiera aplikację, jej kopię A, opis i bootloader. Nie zawiera EEPROM ani ustawień fuse. |
| `MSX/JMFLASH.COM` | Program 1.0.3 dla Nextor w trybie DOS 2. Wymaga standardowego zegara Z80 i wolnego portu JOY. |
| `MSX/JOYMEGA.JM3` | Wsad aktualizacji aplikacji 1.0, 9232 bajty. CRC32 dopełnionego obrazu wynosi `AE82616B`. |
| `MSX/UPDATE.BAT` | Wywołuje instalację z potwierdzeniem na JOY 1. Dla JOY 2 zmień `/P1` na `/P2` albo użyj COM bezpośrednio. |

## Zwykła aktualizacja z MSX

1. Po jednorazowej instalacji bootloadera skopiuj trzy pliki z katalogu MSX do jednego katalogu na nośniku Nextora. Uruchom DOS w trybie Z80 ok. 3,58 MHz. Wyłącz turbo i oprogramowanie obsługujące mysz lub PSG w tle.
2. Przytrzymaj na padzie **A + START + GÓRA** bez innych kierunków przez około 2,1 s. Gdy czerwona i niebieska dioda zaczną świecić na przemian, puść przyciski. Jeżeli aplikacja nie startuje, trzymaj tę kombinację już podczas włączenia zasilania adaptera. Do próby ratunkowej użyj pada przewodowego. Odbiornik radiowy może się nie połączyć na czas. Reset MSX może nie odłączyć zasilania portu.
3. Wybierz port jako pierwszy argument. Dla JOY 2 wykonaj poniższe polecenia. Po odczycie informacji i porównaniu adapter czeka na kolejne polecenie.

```text
JMFLASH /P2 /INFO
JMFLASH /P2 /CHECK JOYMEGA.JM3
JMFLASH /P2 JOYMEGA.JM3
```

4. Sprawdź wartości `Installed` i `File`. Program rozróżnia nowszy i starszy wsad oraz jednakowe wersje o takim samym lub odmiennym CRC32. Na pytanie o zapis odpowiedz **Y** tylko wtedy, gdy chcesz zastąpić kopię zapasową. Program dopuszcza powrót do starszej wersji i ponowną instalację identycznego pliku. Każda kropka oznacza potwierdzoną stronę. Po 72 stronach poczekaj na `Verified` oraz `Starting adapter`.
5. Po samym sprawdzeniu lub anulowaniu uruchom adapter poleceniem `JMFLASH /P2 /RUN`. Dla JOY 1 we wszystkich poleceniach użyj `/P1`. Zamiast polecenia instalacji na JOY 1 możesz wpisać `UPDATE`.

**Powrót do poprzedniego programu.** Wejdź w tryb aktualizacji, odczytaj `/INFO` i sprawdź, czy widzisz `Backup available`. Uruchom np. `JMFLASH /P1 /ROLLBACK` i potwierdź Y. Bootloader ponownie sprawdza poprzednią kopię, unieważnia bieżącą i odtwarza poprzednią. Ta operacja zużywa kopię zapasową. Fabrycznie dostępna jest jedna zatwierdzona wersja. Kolejne rozpoczęcie instalacji usuwa możliwość powrotu do najstarszej kopii. Bieżąca zatwierdzona wersja pozostaje dostępna podczas transferu.

**Gdy brakuje odpowiedzi.** Sprawdź port, tryb aktualizacji i zegar. Przy błędzie po zatwierdzeniu najpierw użyj `/INFO` albo po ponownym uruchomieniu wejdź ponownie do bootloadera i użyj `/CHECK`. Mogło zginąć samo potwierdzenie. Przy przerwaniu przed zatwierdzeniem zacznij transmisję od początku. Bez poprawnych kopii bootloader czeka na pełny plik. Jeśli sam loader nie odpowiada mimo poprawnego okablowania i konfiguracji, pozostaje ISP.

Kod zakończenia DOS wynosi 0 przy powodzeniu, 1 przy błędzie lub anulowaniu, 2 przy różnicy obrazów lub braku aplikacji podczas porównania i 3 przy zgodnym obrazie bez potwierdzonego zatwierdzenia. Błędy loadera 1–5 oznaczają odpowiednio CRC, format, kolejność lub sesję, zapis lub weryfikację Flash oraz brak wymaganej kopii.

### JMFLASH 1.0.3 dla firmware’u 1.0

Jeśli po pierwszej próbie aktualizacji z MSX pojawiło się `Backup available` i zabrakło odpowiedzi na COMMIT, nie ponawiaj zapisu. Na tym samym porcie odczytaj stan np. przez `JMFLASH /P1 /CHECK JOYMEGA.JM3`. Przy `Same version and CRC32` i obecnej kopii zapasowej uruchom aplikację przez `JMFLASH /P1 /RUN`. Po ponownym uruchomieniu urządzenia można ponownie wejść do bootloadera i sprawdzić obie informacje. Sam numer 1.0 nie rozstrzyga, czy ponownie zainstalowano identyczny wsad.

Wersja 1.0.3 wydłuża czas blokowania przerwań Z80 przy COMMIT i ROLLBACK do odebrania gotowości lub około 2,1 s przy nominalnym zegarze, potem czeka z włączonymi przerwaniami. W trakcie tej operacji zegar systemowy i klawiatura mogą na chwilę stanąć. Nie potwierdzono fizycznej przyczyny utraty odpowiedzi na NMS8245.

Po utracie odpowiedzi COMMIT program wysyła INFO z nowym identyfikatorem. Wymaga prawidłowej odpowiedzi, zgodności wersji i CRC32 oraz potwierdzonej zmiany stanu kopii względem odpowiedzi BEGIN. Jeśli istniała działająca aplikacja, po BEGIN nie było kopii zapasowej, a teraz muszą być dwie poprawne kopie. Przy instalacji na pustym urządzeniu musi pojawić się pierwsza poprawna aplikacja. Tylko wtedy pojawi się `COMMIT verified via INFO.` i nastąpi RUN. Gdy stan się nie zmienił, zgodność pliku nie wystarczy do ogłoszenia sukcesu. Program nie ponawia COMMIT.

### Testy dostępne od JMFLASH 1.0.2

Zastąp tylko plik COM. Po wejściu w tryb aktualizacji uruchom na wybranym porcie dwa testy, na przykład dla JOY 1.

```text
JMFLASH /P1 /TEST
JMFLASH /P1 /PROBE JOYMEGA.JM3
```

Od wersji 1.0.2 program utrzymuje niski poziom przed każdą ramką i blokuje przerwania Z80 na czas wysyłania pojedynczego żądania i szybkiego odbioru odpowiedzi. Pozwala na obsługę przerwań pomiędzy ramkami. Na NMS8245 test krótkich ramek w wersji 1.0.2 zakończył się bez ponowień.

`/PROBE` wczytuje i sprawdza plik, pyta o wersję i wysyła 72 ramki DATA z rzeczywistą zawartością stron. Nie wysyła BEGIN, COMMIT ani RUN. Ustawia najstarszy bit indeksu (128–199). Bootloader 1.0 odrzuca te indeksy kodem 3 po sprawdzeniu CRC, przed zapisem. Program sprawdza echo, status i CRC odpowiedzi. Oczekiwany wynik to `PROBE OK. Retries 0`. Numer IDX w komunikacie podaje stronę pliku od 0 do 71. Próba nie sprawdza fizycznego zapisu Flash.

Przy ponowieniach test pokazuje cztery liczby w kolejności Timeout (brak gotowości), RXcrc (błąd CRC odpowiedzi), Echo (niezgodność identyfikatora lub echa), TXcrc (AVR odrzucił CRC żądania). Licznik obejmuje też wstępne INFO. Na czas diagnozy wstrzymaj właściwą aktualizację. Po testach można wrócić do aplikacji przez `JMFLASH /P1 /RUN`.

### Funkcje dostępne od JMFLASH 1.0.1

W razie problemu z pierwszym wydaniem wymień tylko `JMFLASH.COM`. Wsad JM3 i bootloader pozostają takie same. Sprawdź nagłówek programu po uruchomieniu. W trybie bootloadera możesz uruchomić `JMFLASH /P1 /TEST` lub odpowiednik dla drugiego portu. Po pierwszym INFO program wysyła 72 kolejne zapytania INFO bez zapisu, po czym podaje liczbę ponowień. To próba krótkich ramek. Nie testuje długich pakietów DATA ani zapisu Flash.

Podczas instalacji pojawiają się dwa wiersze po 36 kropek, potem `COMMIT 72/72`, `Verified` i `RUN`. Wersje 1.0.1 i 1.0.2 po nieprawidłowym potwierdzeniu COMMIT porównują dostępny obraz z plikiem i nie uruchamiają aplikacji automatycznie. Jeśli obraz się zgadza, a zatwierdzenie pozostało niepewne, kod wyniku to 3.

W razie błędu zanotuj całą linię `CMD … IDX … ERR … D …`. CMD to numer komendy opisany w protokole poniżej. IDX to indeks strony od 0 do 71 dla DATA. ERR oznacza 1 dla braku gotowości, 2 dla niezgodnego CRC odpowiedzi, 3 dla niezgodnego nagłówka lub echa, 4 dla odrzucenia CRC żądania przez AVR i 5 dla niezgodnego obrazu po COMMIT. D to ostatni odczyt linii kierunków przed pobieraniem odpowiedzi lub upływem limitu, dziesiętnie. Komunikat `Loader error` jest odrębnym kodem urządzenia.

## Pierwsza instalacja przez ISP

Dotychczasowe urządzenie z samym `firmware.hex` nie obsługuje JMFLASH. Poniższe czynności wymagają programatora. Kompilacja ani pakiet MSX ich nie wykonują.

1. Potwierdź ATmega328PB, sygnaturę `1E 95 16`, zegar wewnętrzny 8 MHz oraz aktualne fuse i lock bits. Zachowaj osobno odczyty Flash, EEPROM i konfiguracji z konkretnej płytki. Przed podłączeniem ISP odłącz MSX i zapewnij jedno stabilne źródło zasilania. Przed wdrożeniem dobierz i sprawdź zabezpieczenie BOD do rzeczywistego napięcia płytki.
2. Po zabezpieczeniu kopii zaprogramuj przez ISP pełny `FACTORY.HEX` i zweryfikuj wszystkie 32 KiB. Pełne kasowanie może wyczyścić EEPROM. W razie potrzeby przywróć ustawienie trybu z adresu 0. Zarezerwuj adres `03FFh` dla bootloadera, domyślnie `FFh`.
3. Dopiero po weryfikacji obrazu ustaw start w sekcji bootloadera 4 KiB, czyli BOOTSZ = 00 i BOOTRST = 0. Przy potwierdzonym wysokim bajcie `D9h` daje to `D8h`. Zachowaj SPIEN i funkcję RESET. Nie przenoś wartości bajtów w ciemno między urządzeniami. [Microchip, fuse](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-C7972027-7588-4DC4-A86A-B6AB9C639317.html) i [rozmiar sekcji](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-4461A906-1947-42EF-9B1B-6513A4B16605.html).
4. Na końcu zabezpiecz loader przed samonadpisaniem. Tryb BLB12:BLB11 = 10 blokuje SPM do bootloadera i pozostawia odczyt znacznika z aplikacji. BLB02:BLB01 = 11 zezwala na operacje loadera w obszarze aplikacji. Odczytaj ustawienia po zapisie. [Microchip, blokady](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-EADFCE66-B1C7-489C-9D0F-53FEB6120B50.html) i [spadki napięcia](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-1424434A-5452-4C52-AEB3-AF4810DCAEDA.html).
5. Sprawdź zwykły start, tryby pada, wejście do loadera, `/INFO`, `/CHECK` i `/RUN` na obu portach. Pierwszą próbę zapisu wykonaj z dostępnym ISP i kopią zapasową. Przy powrocie przez ISP do wersji sprzed 1.0 przywróć też pierwotny wektor resetu i ustawienia. Wgranie samej aplikacji po wyczyszczeniu bootloadera z aktywnym BOOTRST może uniemożliwić normalny start.

## Zmiany po audycie

| Problem | Rozwiązanie w 1.0 |
|---|---|
| Przerwanie podczas obliczeń z niezerowym r1 | Standardowa procedura ISR zapisuje stan, zeruje r1 na czas pracy i go odtwarza. |
| Nieprawidłowa pierwsza odpowiedź | Pełna ramka neutralna powstaje przed włączeniem przerwań. |
| Mieszanie próbek i portów | Dwa bufory. Każda faza zawiera stan kierunków i triggerów. Publikacja następuje atomowo poza aktywną transmisją. |
| Zgubione PCIF2 | Brak ręcznego kasowania na końcu ISR. Timer ustępuje oczekującemu zboczu. |
| Utrata rolki | Ruch jest rozliczany dla każdej osi po nadaniu dolnego półbajtu. Niepełny odczyt X/Y nie kasuje Z. |
| Przytrzymany MODE | Po wyjściu z pracy zegarowanej MODE, X i Y wymagają zwolnienia przed kolejną zmianą. |
| Pojedyncze zbocze w OFF | Dopiero kolejne zgodne zbocze w czasie ramki potwierdza pracę zegarowaną. Pojedyncze zbocze nadal wywołuje krótką odpowiedź. |

Ruch X i Y jest liczony w dziesiątych częściach kroku z ograniczeniem przed jitterem. Zachowano funkcję `fast_jitter_soft()`, próg ruchu i dotychczasową asymetrię jittera Z. Zmieniły się czasy wykonania kodu, więc konkretna sekwencja próbek może być inna. Rozpoznawanie sześciu przycisków sprawdza cztery kierunki w fazie identyfikacji. Przed wydaniem sprawdź również klony, M30, autofire, szybkie odczyty Mega Drive, wolny skos w SymbOS 4 i reakcję na kombinację aktualizacji w grach.

## Budowanie i format

Źródłem numeru firmware’u jest `JoyMegaAvr3 - source/src/version.h`. Zmień JM_MAJOR i JM_MINOR przed budową kolejnej wersji. Obydwie liczby mają zakres 0–255. Numer protokołu, modelu i wersja narzędzia są niezależne. Program MSX odczytuje numer z zatwierdzonego opisu sprawdzonej aplikacji w trybie bootloadera.

Do kompilacji użyto Python 3.13, PlatformIO z atmelavr 5.1.0, AVR GCC 7.3.0 i z88dk-z80asm 2.4. Uruchom w katalogu głównym źródeł z narzędziami w PATH lub ze standardową instalacją PlatformIO.

```text
python tools/build.py
```

Wynik znajdziesz w `work/release`. Skrypt buduje offline bez komunikacji z programatorem, gdy wymagane pakiety są zainstalowane. PlatformIO ma limit 9216 B i zablokowany bezpośredni upload. Samodzielny wynik PlatformIO jest tylko aplikacją. W kompilacji 1.0 aplikacja zajmuje 3112 B, bootloader 2688 B oraz 4 B znacznika na końcu Flash.

| Adresy bajtowe Flash | Funkcja |
|---|---|
| 0000–23FF | Obszar wykonawczy, 9 KiB |
| 2400–47FF i 4800–6BFF | Kopie A i B, każda po 72 strony |
| 6C00–6C7F i 6C80–6CFF | Dwa niezależne opisy zatwierdzonych kopii |
| 6D00–6FFF | Rezerwa |
| 7000–7FFF | Bootloader i znacznik JMB1 pod adresem 7FFC |

Plik JM3 ma 16-bajtowy nagłówek. Bajty 0–3 to ASCII `JM3!`, 4 to protokół 1, 5 to płytka 3, 6–7 to wersja główna i podrzędna. Dalej występują długość aplikacji (2 B), CRC32 IEEE całości dopełnionej FF do 9216 B (4 B) i CRC16 CCITT-FALSE pierwszych 14 bajtów (2 B). Po nagłówku następuje cały dopełniony obraz. Liczby wielobajtowe mają porządek little-endian. Opis w Flash dodaje licznik instalacji (4 B), numer kopii (1 B) i CRC16 pierwszych 21 bajtów. CRC chroni przed przypadkowym błędem. Używaj wyłącznie wsadów z zaufanego źródła, ponieważ loader nie sprawdza podpisu autora.

Po resecie loader sprawdza opisy i CRC obrazów, wybiera poprawną kopię o najwyższym numerze instalacji i naprawia różniące się strony obszaru wykonawczego. Przed skokiem sprawdza jego CRC. Nie wykryje błędu funkcjonalnego aplikacji o poprawnym CRC. W tym przypadku użyj ręcznego powrotu. Aktualizacja z MSX nie zmienia bootloadera, fuse ani trybu zapisanego w EEPROM.

### Protokół JOY

PSG R15 wybiera port bitem 6. Bit 4 lub 5 steruje pinem 8, a R14 zwraca cztery linie kierunków. JMFLASH przywraca R15 po każdej wymianie. Nie zmienia R7 ani kierunku triggerów. [MSX2 Technical Handbook, rozdział 5](https://github.com/Konamiman/MSX2-Technical-Handbook/blob/master/md/Chapter5a.md#5-universal-io-interface).

Stan spoczynkowy w czasie transmisji jest niski. Na początku ramki host wysyła długi impuls, wzorzec zera i wzorzec jedynki. W symulacji Z80 trwały około 586, 42 i 122 µs. Kolejność bitów w bajcie od najstarszego. Żądanie zawiera kod, indeks, bajt sesji, dane i CRC16. Kody 1–6 oznaczają INFO, BEGIN z nagłówkiem 16 B, DATA ze stroną 128 B, COMMIT, ROLLBACK i RUN. Indeks jest zerowy poza DATA, gdzie wynosi 0–71. Po zgłoszeniu gotowości półbajtem A host odczytuje 36 półbajtów, starszy jako pierwszy. Odpowiedź zawiera JM, protokół, model, echo trzech pierwszych bajtów żądania, status, wersję, CRC32, dwie flagi ważności i CRC16. Ponowienia obejmują tylko INFO i DATA, maksymalnie trzy próby. Po utracie odpowiedzi COMMIT sprawdź stan urządzenia.

## Weryfikacja

Po zbudowaniu plików zainstaluj lokalnie moduły avr8js 0.21.0 dla Node.js z wbudowanym zlib.crc32 oraz SkoolKit 10.2 dla Pythona. Uruchom w tej kolejności bez wyłączania asercji.

```text
node Tests/adapter.cjs
python Tests/nextor.py
node Tests/loader.cjs
```

- Test aplikacji obejmuje trzy tryby, r1, drugie zbocze, zmianę stanu w środku ramki, MODE, rolkę, żądanie z EEPROM i 600 ramek ruchu przy 50 i 60 Hz.
- Test Z80 wykonuje COM z modelem DOS i PSG. Sprawdza oba porty, anulowanie, brak odpowiedzi, powtórzenie po błędzie, nieprawidłowe pliki, porównanie, zapis, powrót i uruchomienie. Zapisuje impulsy do `work/trace.json`.
- Test bootloadera odtwarza te impulsy w AVR8js, symuluje bufor strony oraz SPM i sprawdza odpowiedzi. Obejmuje także brak ważnego obrazu, awarię zapisu, duplikat strony, przerwany transfer, reset podczas kopiowania, uszkodzoną kopię i rollback.
- Dodatkowo odtworzono 3072 ramki nowej aplikacji osobno dla obu portów w procedurach myszy SymbOS 4 MSX i G9K. Nie odnotowano odcięcia. Metodę opisuje wcześniejszy raport SymbOS. Test wymaga zewnętrznych plików systemu, których nie dołączono.

To testy etapowe. Emulator Z80 używa modelu BDOS, a AVR modelu zapisu strony. Nie obejmują analogowych poziomów sygnału, realnych przerwań systemowych, tolerancji generatorów ani fizycznego zachowania pamięci przy zaniku napięcia.
