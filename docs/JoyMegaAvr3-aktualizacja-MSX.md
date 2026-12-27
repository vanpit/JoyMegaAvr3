# JoyMegaAvr3 · Aktualizacja firmware’u z Nextor DOS przez port joysticka

> Dokument historyczny. Implementację i obowiązującą składnię poleceń opisuje [Firmware 1.0](Firmware-1.0.md). W JMFLASH 1.0 wybór portu podaje się jako pierwszy argument.

**Ocena wykonalności dla obecnej płytki.** Projekt daje wystarczające połączenia i pojemność Flash. Zalecam jednorazową instalację bootloadera przez ISP, a później aktualizacje samej aplikacji z MSX. Nie przewiduję lutowania dodatkowych elementów. Przed wdrożeniem trzeba potwierdzić transmisję na sprzęcie i zmieścić bootloader w 4096 bajtach.

To projekt techniczny. Nazwy plików, polecenia, protokół i układ pamięci są propozycją. Nie powstały jeszcze wykonywalne programy aktualizujące. Nie przeprogramowano adaptera.

## 1. Jak użytkownik wykona aktualizację

Pakiet na dysk Nextora w nazwach 8.3 zawierałby trzy pliki.

| Plik | Rola |
|---|---|
| `JMFLASH.COM` | Program Z80 do sprawdzenia obrazu, rozpoznania urządzenia, transmisji, ponowień i weryfikacji. |
| `JOYMEGA.JM3` | Obraz aplikacji z informacją o modelu, wersji, długości i CRC. |
| `UPDATE.BAT` | Opcjonalny skrót uruchamiający program z plikiem i numerem portu. |

Przykładowa zawartość dla portu 1, bez automatycznego potwierdzania zapisu:

```bat
JMFLASH JOYMEGA.JM3 /P1
```

1. Uruchom MSX z podłączonym adapterem. W proponowanej wersji podstawowej przy włączaniu zasilania przytrzymaj na padzie **A + START + GÓRA**. Bootloader potwierdzi wejście naprzemiennym miganiem LED i zaczeka na start DOS. Zwolnij przyciski.
2. Wpisz `UPDATE`. Dla portu 2 użyj `JMFLASH JOYMEGA.JM3 /P2`. Program ma najpierw sprawdzić plik, rozpoznać model i odczytać bieżącą wersję. Bez prawidłowej odpowiedzi zapis jest zabroniony.
3. Po potwierdzeniu program pokaże postęp. Dopiero po sprawdzeniu całego obrazu poprosi adapter o instalację. Komunikat powodzenia musi oznaczać zweryfikowanie skopiowanej aplikacji, nie samo wysłanie pliku. Zgubione końcowe potwierdzenie wymaga sprawdzenia wersji po ponownym wejściu w tryb aktualizacji.
4. Po udanej weryfikacji bootloader uruchomi aplikację. Dla uszkodzonej funkcjonalnie wersji przewiduję `JMFLASH /ROLLBACK /P1`, dostępne w trybie bootloadera nawet wtedy, gdy aplikacja nie działa.

Kombinacja startowa jest do sprawdzenia z padami 3- i 6-przyciskowymi oraz bezprzewodowym M30. Trzeba dać odbiornikowi czas na połączenie. Reset samego MSX może nie odciąć zasilania portu. Wygodniejszy wariant dla działającej aplikacji to wykrycie dłuższego przytrzymania kombinacji już w DOS, żądanie do bootloadera i reset AVR przez watchdog. Tę opcję dodałbym dopiero po sprawdzeniu wersji startowej. Tryb ratunkowy musi działać niezależnie od aplikacji.

Nextor wywodzi się z MSX-DOS 2.31. Proponuję zwykły plik COM, funkcje plikowe DOS 2 i kod powrotu do interpretera poleceń. BAT ułatwia wywołanie. Pętla transmisji należy do programu Z80. [Nextor](https://github.com/Konamiman/Nextor) · [MSX2 Technical Handbook, rozdział 3](https://github.com/Konamiman/MSX2-Technical-Handbook/blob/master/md/Chapter3.md).

## 2. Dlaczego obecna płytka wystarcza

Numery poniżej dotyczą standardowego gniazda MSX. Numeracja pól lutowniczych złącza w projekcie jest odwrócona względem standardowych numerów sygnałów. Przy diagnostyce trzeba śledzić nazwy sieci.

| Standard MSX | Sieć i AVR | Zadanie w bootloaderze |
|---|---|---|
| 8 | MSX_OUT → PD0 | Impulsy z MSX do AVR, jedyna linia nadawcza hosta. |
| 1–4 | UP, DOWN, LEFT, RIGHT → PC5, PC4, PC3, PC2 | Czterobitowe odpowiedzi adaptera, status i odczyt danych. |
| 6, 7 | TRG1 i TRG2 przez R1 i R2, po 470 Ω, do PD1 i PD2 | AVR w trybie wejścia bez podciągania na czas aktualizacji. Program nie wykorzystuje tych linii do nadawania. |
| RESET | PC6 → ISP_RST | Brak połączenia resetu z portem MSX. |

Właściwe połączenia są w [PCB przy AVR](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20pcb/JoyMegaAvr3.kicad_pcb#L780-L868), [złączu MSX](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20pcb/JoyMegaAvr3.kicad_pcb#L1952-L2029), [R1](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20pcb/JoyMegaAvr3.kicad_pcb#L3783-L3797) i [R2](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20pcb/JoyMegaAvr3.kicad_pcb#L2493-L2507). [Aplikacja](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/src/main.cpp#L633-L654) obecnie aktywnie steruje triggerami. Rozwiązanie z pinem 8 unika konieczności przełączania ich kierunku przez hosta i nie wymaga wykorzystywania nietypowych właściwości poszczególnych komputerów.

## 3. Proponowana transmisja

**MSX → AVR.** Dwa rodzaje impulsów na pinie 8. Krótki oznacza 0, długi 1. Timer1 mierzy czas stanu wysokiego. Przerwa w stanie niskim może się wydłużyć podczas obsługi przerwań. Na początku każdej sesji, a w razie potrzeby każdego bloku, wysyłana jest znana sekwencja kalibracyjna. Odbiornik odrzuca impulsy o niejednoznacznej długości. Jako punkt startowy do pomiarów proponuję 40 i 120 µs. Ostateczne progi wymagają prób także na szybszych MSX.

**AVR → MSX.** Podczas odczytu odpowiedzi host generuje impulsy zegarowe w osobnej fazie protokołu. Adapter wystawia kolejno półbajty na czterech kierunkach. Odpowiedź zawiera identyfikator sesji, numer bloku, status i sumę kontrolną. Po zapisie strony AVR wystawia stan gotowości dopiero po odczycie kontrolnym. Stan linii po odłączeniu nie może być uznawany za sukces.

**PSG.** W rejestrze 15 bit 4 steruje pinem 8 pierwszego portu, bit 5 drugiego, a bit 6 wybiera port odczytywany przez rejestr 14. Zachować pozostałe bity, w tym sterowanie drugiego portu. Nie zmieniać kierunków w R7. Chronić wybór rejestru i impuls krótką sekcją krytyczną. Po powrocie z przerwania ponownie wybrać właściwy rejestr. Nie blokować przerwań na cały transfer ani podczas operacji dyskowych. Przewidzieć odzyskanie stanu PSG przy anulowaniu i błędzie. Inny sterownik myszy lub rezydent modyfikujący PSG może zakłócać transmisję. W takim przypadku program powinien przerwać po ograniczonej liczbie prób. [MSX2 Technical Handbook, rozdział 5, rys. 5.21–5.22](https://github.com/Konamiman/MSX2-Technical-Handbook/blob/master/md/Chapter5a.md#5-universal-io-interface).

**Blok.** Komenda, numer sesji, indeks strony, długość, do 128 bajtów danych i CRC-16. Wysyłka jednej strony, potwierdzenie, następna strona. Duplikat po utracie ACK potwierdzić ponownie po porównaniu danych. Błędna kolejność, zły CRC, brak odpowiedzi lub przerwanie powinny pozostawić aktualną instalację bez zmian do momentu zatwierdzenia całego obrazu.

**Czas.** Obecne 4772 B to 38 stron. Przy założonych 5–10 kbit/s sam ładunek z dopełnieniem zająłby 3,9–7,8 s. Do tego dochodzą nagłówki, potwierdzenia, kasowanie, programowanie, weryfikacja i kopiowanie. Kilkanaście sekund to rozsądny cel prototypu. Nie jest to pomiar przepustowości.

## 4. Rozmieszczenie Flash i odporność na przerwanie

ATmega328PB umożliwia użycie własnego protokołu i zaprogramowanie Flash z sekcji bootloadera. Przy największej sekcji jest to 2048 słów, 4096 bajtów. W dokumentacji początek to adres słowa 0x3800, w adresacji bajtowej linkera 0x7000. Strona ma 64 słowa, czyli 128 bajtów. [Microchip, samoprogramowanie](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-F264F219-E7B7-4649-935F-CEC066CD9A6B.html) · [parametry sekcji](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-4461A906-1947-42EF-9B1B-6513A4B16605.html).

| Bajtowe adresy Flash | Pojemność | Funkcja |
|---|---:|---|
| 0000–23FF | 9 KiB | Aplikacja wykonywana pod stałym adresem 0. |
| 2400–47FF | 9 KiB | Kopia A. |
| 4800–6BFF | 9 KiB | Kopia B. |
| 6C00–6FFF | 1 KiB | Oddzielne strony opisów A i B, pozostałe strony w rezerwie. |
| 7000–7FFF | 4 KiB | Bootloader chroniony przed samonadpisaniem. |

Obecna aplikacja ma 4772 B, więc w tym układzie pozostaje 4444 B zapasu na rozwój. Oba obrazy są zbudowane do wykonania od adresu 0. A i B służą wyłącznie do przechowywania. Nie trzeba relokować kodu ani tablicy wektorów.

1. Przy instalacji ISP umieścić działający program pod adresem 0 i w A, z ważnym opisem A. Bootloader po każdym resecie wybiera najnowszą poprawną kopię. Sprawdza opis i CRC całego obrazu dopełnionego FF do 9 KiB. Jeżeli obszar wykonawczy jest identyczny, nie przepisuje go.
2. Przed transmisją sprawdzić, czy istnieje ważna kopia bieżącej aplikacji. Unieważnić wyłącznie opis nieaktywnej kopii. Dopiero potem zapisywać tam nowe strony. Host przekazuje indeks 0–71, a bootloader wyznacza adres. Nie udostępniać polecenia dowolnego zapisu adresowego.
3. Nowy opis zapisać jako ostatni, po weryfikacji kompletnego obrazu i otrzymaniu polecenia zatwierdzenia. Opis powinien wiązać urządzenie, identyfikator kopii, długość, wersję, rosnący numer instalacji, CRC obrazu i własny CRC. Numer instalacji jest niezależny od numeru wersji firmware’u.
4. Skopiować wybraną kopię pod adres 0 i porównać wynik. Przed zatwierdzeniem utrata zasilania pozostawia poprzednią kopię. Po zatwierdzeniu przerwane kopiowanie zostanie ponowione z prawidłowej kopii. Jeżeli obie są uszkodzone, pozostać w trybie odzyskiwania. Przy przywracaniu poprzedniej wersji najpierw sprawdzić ją w całości, dopiero potem unieważnić nowszy opis. Cofnięcie jest dostępne, dopóki poprzedniej kopii nie zastąpi kolejna aktualizacja.
5. Ograniczyć aplikację w linkerze i narzędziu tworzącym obraz do 9216 B. Bootloader, jego stałe i funkcje pomocnicze do zapisu muszą mieścić się w jego sekcji. Podczas SPM nie wywoływać kodu z niedostępnego obszaru RWW. Po zapisie ponownie zezwolić na jego odczyt. [Microchip, RWW](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-00363602-B60C-4A08-A731-2FD81A885103.html).

### Wynik modelu przerwań zapisu

W prostym modelu wykonałem aktualizację w obie strony między obrazami 4346 B i 4772 B, dla obu początkowych lokalizacji A/B. Model używa 72 stron na obraz, unieważnia stary opis docelowy, zapisuje kopię i jej opis, a następnie obszar wykonawczy. W każdym z 146 kroków sprawdziłem 129 pozycji przerwania kasowania i 129 pozycji przerwania programowania. Łącznie 4 × 146 × 258 = **150 672 przypadki**, wliczając granice i powtarzające się stany. We wszystkich wybrana kopia była kompletna i zgodna z oczekiwaną fazą zatwierdzenia.

Model zakłada kolejno zmieniane bajty strony, nienaruszone pozostałe strony, sprawny bootloader i udane ponowne kopiowanie po powrocie zasilania. Nie symuluje fizyki zaniku napięcia, losowych błędów bitów ani czasu rzeczywistego. Nie testuje jeszcze kodu bootloadera.

## 5. Pierwsze programowanie i ograniczenia

- Publiczny HEX nie zawiera bootloadera w górnej sekcji ani obsługi przyjęcia obrazu. Pierwsza instalacja w gotowych egzemplarzach wymaga dostępu do ISP. W nowych urządzeniach wystarczy uwzględnić bootloader przy fabrycznym programowaniu.
- Odczytać rzeczywiste fuse i lock bits. Zaplanować BOOTRST kierujący reset do bootloadera, BOOTSZ dla 4 KiB, pozostawienie ISP i ochronę sekcji bootloadera przed SPM przy zachowaniu możliwości zapisu aplikacji. Dobrać BOD do rzeczywistego zasilania. [Microchip, fuse](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-C7972027-7588-4DC4-A86A-B6AB9C639317.html) · [ochrona sekcji](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-EADFCE66-B1C7-489C-9D0F-53FEB6120B50.html) · [spadki napięcia](https://onlinedocs.microchip.com/oxy/GUID-0EC909F9-8FB7-46B2-BF4B-05290662B5C3-en-US-12.1.1/GUID-1424434A-5452-4C52-AEB3-AF4810DCAEDA.html).
- [Obecne ustawienia PlatformIO](https://github.com/vanpit/JoyMegaAvr3/blob/34e1c3f438c2123d10358a27bb760b823c6e6017/JoyMegaAvr3%20-%20source/platformio.ini) obejmują `-e` przy uploadzie ISP. Pełne kasowanie może usunąć bootloader i ustawienia EEPROM. Oddzielić procedurę fabryczną od aktualizacji. Przed pierwszą migracją zachować EEPROM i odczyt konfiguracji. Nie umieszczać w paczce MSX fuse, lock bits, bootloadera ani danych użytkownika.
- CRC wykrywa przypadkowe uszkodzenia. Nie uwierzytelnia autora obrazu. Dla prywatnego urządzenia zakładam zaufany plik oraz fizyczne wejście w tryb aktualizacji. Przy dystrybucji wymagającej autoryzacji aktualizacji trzeba osobno oszacować weryfikację podpisu i rozmiar kodu.

## 6. Pierwszy eksperyment

Zacząłbym od `JMTEST.COM` i testowego odbiornika AVR, bez instrukcji zapisu Flash. Przesłać wzorce 00, FF, AA, 55 i pseudolosowe strony, porównać dane zwrotne i policzyć ponowienia na obu portach oraz przy różnych prędkościach CPU. Zmierzyć rzeczywiste szerokości impulsów i czas oczekiwania na gotowość. Sprawdzić błędny port i zwykłe odczyty myszy SymbOS, które nie mogą rozpoczynać aktualizacji.

Dopiero po tym teście zbudować bootloader, skontrolować rozmiar i mapę linkera, przetestować wadliwy plik, przerwanie transmisji, utratę zasilania w każdej fazie, powrót do poprzedniego obrazu oraz start z niesprawną aplikacją. Na końcu powtórzyć testy joysticka, autofire, Mega Drive i myszy.
