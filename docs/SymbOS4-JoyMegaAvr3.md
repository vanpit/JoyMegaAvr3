# JoyMegaAvr3 i SymbOS 4.0 na MSX
## Dlaczego sterownik przestaje odpytywać mysz

**Werdykt.** SymbOS 4.0 wyłącza aktywny odczyt myszy po **16 kolejnych ramkach z parą X = FF i Y = FF**. Przyrosty na przewodzie wynoszą wtedy −1 i −1. Dowolnie długi stały ruch tylko po jednej osi, np. FF 00, nie spełnia tego warunku. Zmiany przycisków, rolki ani prawidłowy identyfikator rozszerzenia nie chronią przed wyłączeniem.

**Związek z JoyMegaAvr3.** W lokalnej wersji z 3 czerwca 2026 z godz. 14:55 odtworzyłem ten mechanizm przy wolnym ruchu po skosie w prawo i w dół. Zmiana samych limitów wolnego ruchu z ±1 na ±2 usunęła problem w tej próbie bez dodawania jittera. Dla pojedynczego kierunku nie udało się odtworzyć odcięcia. Nie wiadomo, czy ten konkretny zapis źródła był wgrany podczas pierwotnej obserwacji.

**Rekomendacja.** Zachować działający HEX jako punkt odniesienia. Do porównania na sprzęcie wybrać wariant bez jittera z limitem ±2. Jeśli potrzebna jest precyzja jednego kroku, można deterministycznie kodować tylko problematyczny skos. Nie ma podstaw, aby dla zgodności z tym sterownikiem zmieniać każdy ruch lub rolkę.

## 1. Na czym opiera się wniosek

W [publicznych repozytoriach Prodatrona](https://github.com/Prodatron?tab=repositories) i [pakietach producenta](https://symbos.org/download.php) nie znalazłem oryginalnego pliku ASM tego sterownika. [Dokumentacja programistyczna](https://github.com/Prodatron/symdoc-developer/blob/13f125a73925a76b9016de5ebe874b591b8aec2b/SymbOS-Device.txt) opisuje interfejs urządzeń. Warunek odcięcia ustaliłem bezpośrednio z kodu maszynowego wydanego dla MSX.

Pobrałem [oficjalny pakiet MSX 4.0 z 31 stycznia 2025 r.](https://symbos.org/store/get.php?file=2) i przeanalizowałem pliki z `SymbOS-MSX40-Update.zip`. W obu wariantach odtworzyłem mapę pamięci potrzebną do uruchomienia procedury. Porównałem wynik własnego rozpakowania wszystkich ośmiu bloków z wynikiem wykonania procedur rozpakowujących z odpowiednich plików COM. Bloki były identyczne bajt w bajt.

| Wariant | Plik | SHA-256 |
|---|---|---|
| Standardowy MSX | SYMBOS.BIN | `aa718ad01f37f01f2db0c6f687b6c9ec53ee1545ba1f458a95ebda6092b0ce0b` |
| V9990 | SYMG9K.BIN | `84cf2230e036f05a670d79f18ce6afd7aefd5d6309d8a6d99580ba951c768d4e` |

Wyniki odnoszą się do tych wydań, ścieżki portu joysticka i procedury myszy MSX. Nie obejmują innych sterowników, np. myszy USB podłączonej przez osobny interfejs, ani niezidentyfikowanego wydania testowego systemu.

## 2. Jak SymbOS rozpoznaje zanik myszy

Adresy szesnastkowe w tabeli dotyczą pamięci widzianej przez Z80 po mapowaniu modułów. Nie są offsetami w skompresowanym pliku BIN. Opisy zmiennych i pseudokod są moją interpretacją instrukcji.

| Adres | Rola w badanym kodzie |
|---|---|
| `7075–70AD` | Sprawdzenie aktywnego portu, obsługa żądania ponownego skanowania i wybór portu. |
| `70AE–70E8` | Próbkowanie przycisków, wywołanie odczytu danych, przeliczenie ruchu. |
| `7107` | Stan wyboru portu. Wartości 10h i 60h wybierają porty, 00h wyłącza cykliczne odczyty myszy. |
| `7108` | Licznik kolejnych podejrzanych próbek. |
| `710A–714C` | Odczyt X, Y, bajtu rozszerzenia i rolki. Pierwsze dwa bajty zostają zachowane na czas obsługi rozszerzenia. |
| `714D–7169` | Porównanie obu przeliczonych osi z 1, próg 10h, kasowanie stanu portu lub zerowanie licznika. |
| `716A–7199` | Składanie bajtu z dwóch półbajtów, negacja znaku instrukcją NEG, sterowanie PSG i próbkowanie czterech linii. |
| `B4DA–B4F3` / `B189–B1A2` | Osobna sonda startowa, odpowiednio w SYMBOS i SYMG9K. |

### Skąd bierze się FF FF

Każdy bajt ruchu jest składany ze starszego i młodszego półbajtu. Następnie Z80 zmienia znak. W kodzie porównanie dotyczy wartości **+1 po negacji**, więc na złączu musi wystąpić **FFh przed negacją**. Sprawdzenie dotyczy obu osi w tej samej ramce. Nie występuje tu porównanie ruchu z zapamiętaną poprzednią parą X/Y.

```text
jeśli surowe_X == FFh i surowe_Y == FFh:
    licznik = (licznik + 1) modulo 256
    jeśli licznik >= 16:
        aktywny_port = 0
w przeciwnym razie:
    licznik = 0
```

Cztery odczyty półbajtów równe F oznaczają, że wszystkie cztery linie danych były wysokie w każdej z czterech chwil próbkowania X i Y. Taki wynik jest zgodny zarówno z wolnym ruchem po skosie, jak i z brakiem odpowiedzi na liniach podciągniętych do stanu wysokiego. Interpretacja tej sekwencji jako wykrywania odłączonej myszy wynika z działania układu i procedury. Nie dysponuję komentarzem autora do tego fragmentu.

**Co widzi użytkownik.** Przy stanie 00h procedura 7075h bez żądania skanowania wraca przed odczytem współrzędnych. W teście po 16. ramce następne wywołanie nie wykonało żadnej z ośmiu próbek. To wystarcza do wyjaśnienia trwałego braku reakcji. Aktywność systemu na innych portach może trwać. Warto puścić kierunki i nacisnąć **GRAPH + SELECT**, aby zlecić ponowne wykrycie. Skrót dokumentuje [historia zmian SymbOS](https://symbos.org/changelg.htm). W teście ustawiłem flagę ponownego skanu 7074h i podałem neutralną odpowiedź. Odczyty wróciły.

**Przy uruchamianiu** SymbOS wykonuje oddzielną sondę do 15 prób na port. Wystarczy jedna para różna od FF FF, aby opuścić tę pętlę z wynikiem dodatnim. Podczas pracy, przy liczniku początkowym 0, granicą jest 16. próbka. Od pierwszej do szesnastej próbki mija 15 odstępów, około 300 ms przy 50 Hz albo 250 ms przy 60 Hz. Są to przykłady dla założonych częstotliwości, a nie zmierzony okres przerwań komputera.

## 3. Testy na oryginalnym kodzie Z80

Podprogramy uruchomiłem w SkoolKit 10.2 z modelem rejestrów PSG. W obu wydaniach sprawdziłem **wszystkie 65 536 par X/Y** na wejściu do decyzji 714Dh przy liczniku ustawionym na 15. Tylko FF FF wyłączyło wybrany port. To test samego rozgałęzienia po przeliczeniu bajtów. Osobno wykonałem pełny odczyt od 7075h z próbkowaniem portów dla obu wartości wyboru złącza.

| Wejście w kolejnych ramkach | Wynik |
|---|---|
| 256 × FF 00 lub 256 × 00 FF | Mysz pozostaje aktywna. |
| 256 × FE FE, 01 01, 00 00 lub większy stały ruch | Mysz pozostaje aktywna. |
| 15 × FF FF, potem 00 FF | Licznik wraca do zera. |
| 16 × FF FF przy zmiennych przyciskach i rolce | Wyłączenie w 16. ramce mimo prawidłowego identyfikatora. |
| 512 ramek naprzemiennie FE FE i 00 00 | Mysz pozostaje aktywna, średni surowy ruch wynosi −1, −1. |

## 4. Co zmieniło się w JoyMegaAvr3

Historia źródła w publicznym Git nie pokazuje kolejnych prób. Odszukałem wcześniejsze zapisy tego samego pliku w lokalnej historii VS Code. Daty poniżej są czasem lokalnym zapisu pliku. Nie są dowodem wgrania danej kompilacji do urządzenia.

| 3 czerwca 2026 | Zmiana istotna dla problemu |
|---|---|
| 14:55:43 · XhvM.cpp | Tryb wolny pod X. Każda oś zatrzymuje się na ±1. Prawo + dół ustala −1, −1. |
| 19:15:59 · x6Bz.cpp | Limit wolnego ruchu ±2, próg zerowania wartości o module mniejszym od 2. Bez jittera. |
| 19:46:50 · UIaa.cpp | Pierwsza odnaleziona próba dodania `rand() % 3 - 1` do X. |
| 20:05:22 · EiKG.cpp | Funkcja `fast_jitter_3()` dla obu osi. |
| 20:13:33 · qAya.cpp | Wariant `fast_jitter_soft()` dla obu osi. |
| [Wersja opublikowana](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L533-L562) | Tryb wolny pod C, limit ±2, jitter dodawany po sprawdzeniu progu. |

Wczesna wersja w wierszach 140–143 i 527–531 ograniczała obie osie niezależnie. Dlatego długie trzymanie prawego kierunku generowało FF 00, a dolnego 00 FF. Wciśnięcie krzyżaka po przekątnej mogło uruchomić oba kierunki jednocześnie, dając FF FF. To kluczowa różnica dla opisu „trzymałem jeden przycisk”. Jeśli aktywna była rzeczywiście tylko jedna oś, ten mechanizm wymaga jeszcze wyjaśnienia, skąd brało się FF na drugiej.

## 5. Porównanie pięciu obrazów AVR

Zbudowałem kopie porównawcze w PlatformIO z Atmel AVR 5.1.0 i avr-g++ 7.3.0. Ostatni wariant to oryginalny obraz z [repozytorium JoyMegaAvr3](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/Firmware%20-%20HEX/firmware.hex). Testy wyjść AVR wykonałem w AVR8js 0.21.0.

Dla każdego obrazu zebrałem 12 serii po 256 ramek. Łącznie 15 360 ramek z AVR. Testowałem 50 i 60 Hz, kierunki prawo, dół, prawo + dół oraz prędkość zwykłą i wolną. Każda seria zaczynała się od jednej ramki rozruchowej pominiętej w statystykach. Użyłem odstępów między strobami i próbkami wynikających z wykonania kodu Z80 dla pętli opóźniającej 719Ah, z przeliczeniem dla 3,579545 MHz. AVR pracował w modelu 8 MHz.

Ślady AVR były następnie odtwarzane w obu wydaniach sterownika Z80. Po wyłączeniu portu przerywałem odtwarzanie danej serii. Ramki wygenerowane dalej przez model AVR służą wyłącznie do opisu wejścia. To test dwóch etapów. Nie obejmuje sprzężenia zwrotnego po wyłączeniu, pełnego systemu MSX, rzeczywistych opóźnień magistrali, alternatywnej pętli czasowej ani zakłóceń elektrycznych.

| Obraz | Ruch wolny w prawo | Ruch wolny w prawo i w dół | Odcięcia w 12 seriach |
|---|---|---|---|
| `early` · zapis 14:55 | FF 00 stale | FF FF stale | **2**, w ramce 16 przy 50 i 60 Hz |
| `limit2` · ten sam kod, tylko cztery limity ±2 | FE 00 stale | FE FE stale | 0 |
| `old` · zapis 19:15 bez jittera | FE 00 stale | FE FE stale | 0 |
| `nojit` · opublikowane źródło bez dodawania jittera | FE 00 stale | FE FE stale | 0 |
| `published` · publiczny HEX | X od −3 do −1 | Jedno FF FF, bez serii | 0 |

Najważniejszą kontrolą jest **early → limit2**. W tej parze kompilacji zmieniłem wyłącznie cztery stałe. Powtarzalność ruchu pozostała taka sama. O wyłączeniu decydowała wartość pary.

## 6. Ocena rozwiązania opartego na objawach

[Obecny kod kodowania osi](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L925-L933) najpierw sprawdza próg, a później dodaje wynik [fast_jitter_soft()](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L1135-L1142). Funkcja bierze trzy najmłodsze bity Timer1. Sześć spośród ośmiu stanów daje 0, jeden daje −1 i jeden +1. To nie gwarantuje rozkładu 75/12,5/12,5% w rzeczywistych ramkach. Zależy on od momentów odczytu licznika. Kolejne wywołania dla X i Y nie muszą być niezależne.

- **Co mogło pomóc.** Zmienianie wartości może przerwać konkretną serię FF FF. Zmiana czasu wykonywania kodu może też przesunąć moment aktualizacji danych względem próbkowania. Wpływu czasowego na pierwotny przypadek nie potwierdziłem.
- **Co pomogło w kontrolowanej próbie.** Sam limit ±2 zapobiegł utrzymywaniu wartości −1 na obu osiach. Zmiana pojawiła się w historii przed jitterem.
- **Koszt obecnego rozwiązania.** Przy wolnym ruchu w prawo i 50 Hz kontrola bez jittera przesłała 256 razy −2. Publiczny HEX dał 27 razy −3, 206 razy −2 i 23 razy −1. W tych warunkach zmienia się chwilowa prędkość, a suma wyniosła −516 zamiast −512. Nie przesądza to o odczuwalności na ekranie.
- **Jitter potrafi odtworzyć podejrzaną parę.** Do −2 może dodać +1 już po sprawdzeniu progu. W publicznym HEX, w ramce 183 wolnego skosu przy 50 Hz, odczytano FF FF 10 00. W następnej ramce FE FE wyzerowało licznik. Osobno w ramce 98 wystąpiło FE FE 00 00, bez oczekiwanej sygnatury rozszerzenia. To druga obserwacja, bez wykazanego związku z wyłączeniem portu.
- **Rolka.** Zmiana Z nie wpływa na licznik odłączenia, podobnie jak stan przycisków. Nie uzasadniałbym jittera Z ochroną przed tym mechanizmem.

## 7. Co zmienić i jak sprawdzić na fizycznym MSX

1. **Najpierw pomiar bez zmiany firmware’u.** Przechwycić pin 8 złącza MSX i cztery linie kierunków, najlepiej także oba triggery. Użyć analizatora z wejściami zgodnymi z poziomami badanego złącza. Zarejestrować przynajmniej sekundę przed ustaniem sekwencji i sekundę po nim. Dekodować X i Y ze starszą połówką jako pierwszą, bit 0 = UP, 1 = DOWN, 2 = LEFT, 3 = RIGHT. Ustalić poziomy w chwilach próbkowania, nie tylko tuż po zboczach.
2. **Porównać przyciski oddzielnie.** Sprawdzić wolne prawo, dół, prawy dolny skos, lewy górny skos oraz sam przycisk myszy bez ruchu. Historycznie spowalniał X, dziś C. Po ewentualnym odcięciu puścić kierunki i użyć GRAPH + SELECT.
3. **Zinterpretować wynik.** Seria 16 × FF FF przed ustaniem regularnych zapytań potwierdza zgodność z tą ścieżką. Jeśli na złączu było stale FF 00, a odczyty trwają, należy szukać przyczyny zatrzymania kursora w innym miejscu. Jeśli zapytania znikają mimo innej pary, najpierw porównać wersję BIN, port, rzeczywiste chwile odczytu i synchronizację półbajtów. Warto przy tym wrócić do wcześniejszych ustaleń o utracie zboczy i niespójnych ramkach. Pojedyncza wadliwa ramka nie wystarcza do wyłączenia przy zerowym liczniku.
4. **Próba A/B.** Na tym samym komputerze i padzie porównać publiczny HEX z wersją bez jittera przy zachowaniu limitu ±2. Nie zmieniać jednocześnie ISR ani częstotliwości odpytywania. Późniejsze poprawki spójności ramki testować osobno.
5. **Jeżeli potrzebny jest dokładny ruch −1, −1**, przetestować przeplatanie FE FE i 00 00 tylko dla takiego ruchu. Średnia z pary ramek pozostaje −1, −1 na poziomie protokołu. Przez 512 prób Z80 nie odciął tej sekwencji. Zmienia się jednak płynność, a po skalowaniu i zaokrąglaniu wynik na ekranie może być inny. Liczyć ramki faktycznie przekazane hostowi, a nie obiegi pętli AVR.

**Granica ustaleń.** Test odtwarza rzeczywiste wyłączenie odczytu na historycznej implementacji dla prawego dolnego skosu. Nie potwierdza, że pojedynczy fizyczny przycisk w pierwotnym zdarzeniu wygenerował taki skos ani że użytkownik miał dokładnie te pliki systemowe. Nie programowałem urządzenia, nie zmieniałem oryginalnego projektu i nie publikowałem materiałów.

## Załącznik do weryfikacji

Pakiet testowy przekazano autorowi projektu lokalnie. W repozytorium dostępny jest także [wcześniejszy audyt JoyMegaAvr3](Audyt-JoyMegaAvr3.md).

Plik `SymbOS4-JoyMegaAvr3-testy.zip` zawiera test Z80, generator śladów AVR, zapis wyników, pięć zestawów ramek oraz dwa historyczne pliki źródłowe z lokalnej historii projektu. Instrukcje są w README. Do odtworzenia testów sterownika potrzebny jest oficjalny ZIP MSX 4.0. Pakiet testowy nie zawiera systemu SymbOS ani plików do flashowania.
