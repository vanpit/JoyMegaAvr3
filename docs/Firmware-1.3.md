# JoyMegaAvr3 1.3 • Szybszy start myszy

Zmiana dotyczy zwykłego ruchu kursora. Pierwszy krok pojawia się po wykryciu naciśnięcia. Przy dłuższym przytrzymaniu kierunku przerwa przed rozpoczęciem przyspieszania trwa 60 ms. W wersji 1.2 trwała 120 ms. Następny krok pojawia się po zebraniu całej jednostki ruchu. Komputer odczytuje go przy kolejnym odpytaniu myszy.

| Czas od naciśnięcia | Zwykły ruch na jednej osi |
|---|---|
| 0–60 ms | Jeden krok na początku |
| 60–220 ms | Wzrost od 40 do 100 kroków/s |
| 220–620 ms | Od 100 do 360 kroków/s |
| 620–920 ms | Od 360 do 480 kroków/s |
| Od 920 ms | 480 kroków/s |

**C** nadal daje jeden krok, 200 ms pauzy i powtarzanie z prędkością 20 kroków/s. Po puszczeniu C z przytrzymanym kierunkiem prędkość rośnie od 40 kroków/s bez ponownej pauzy. Ruch po skosie, ochrona SymbOS 4 i autofire 12 Hz działają jak w [wersji 1.2](Firmware-1.2.md).

## Porównanie w symulacji

W tym samym modelu AVR zmierzono czas od naciśnięcia kierunku w prawo do odczytu drugiego kroku przez MSX.

| Częstotliwość odczytu | 1.2 | 1.3 | Z C w obu wersjach |
|---|---|---|---|
| 50 Hz | 160 ms | 100 ms | 260 ms |
| 60 Hz | 167 ms | 100 ms | 267 ms |

Czas zależy od chwili naciśnięcia względem odczytu MSX. W 1.3 szybkie naciśnięcia trwające 40, 60 i 75 ms dały po jednym kroku. Przy obu częstotliwościach po 100, 200, 300 i 500 ms ciągłego ruchu odczytano odpowiednio 2, 9, 21 i 64 kroki. Dłuższe kliknięcie może już dać drugi krok. Przy precyzyjnym ustawianiu kursora warto przytrzymać C.

Próby na kodzie Z80 SymbOS 4 MSX i G9K objęły 12 288 ramek na obu portach bez wyłączenia myszy. Sprawdzono także odroczenie kroku po 12 parach FF FF. Testy aktualizacji z 1.0, 1.1 i 1.2 objęły transfer 72 stron, COMMIT, RUN i przywrócenie poprzedniej wersji. Na fizycznym NMS8245 pozostaje sprawdzić komfort krótkich ruchów, zmian kierunku i przeciągania z A.

## Instalacja przez Nextor DOS

1. W katalogu z JMFLASH 1.0.3 i UPDATE.BAT wymień [JOYMEGA.JM3](../dist/1.3/MSX/JOYMEGA.JM3). Plik ma 9232 bajty. CRC32 dopełnionej aplikacji wynosi `C5FE7006`.
2. Przytrzymaj A + START + GÓRA do naprzemiennego migania diod. Puść przyciski.
3. Dla JOY 1 wykonaj `JMFLASH /P1 /CHECK JOYMEGA.JM3`. Sprawdź `File 1.3`, wpisz `UPDATE` i potwierdź Y. Dla JOY 2 użyj /P2 przy sprawdzaniu i uruchom `JMFLASH /P2 JOYMEGA.JM3`.
4. Poczekaj na `Verified  1.3` i ponowne uruchomienie adaptera. Aby porównać wersję i sumę po aktualizacji, ponownie wejdź do bootloadera i użyj /CHECK. Wyjdź przez /RUN na wybranym porcie.

Po udanej aktualizacji z 1.2 opcja /ROLLBACK pozwala wrócić do poprzedniego profilu, jeśli /INFO potwierdza dostępność kopii. Kolejna instalacja nadpisuje tę kopię. Do pierwszej instalacji przez ISP służy [FACTORY.HEX](../dist/1.3/ISP/FACTORY.HEX) i [instrukcja ISP](Firmware-1.0.md#pierwsza-instalacja-przez-isp).

Testy uruchamia się według [instrukcji dla 1.2](Firmware-1.2.md#wyniki-symulacji). Domyślny obraz początkowy testu bootloadera to teraz 1.2. Dla 1.1 należy dodatkowo uruchomić `node Tests/loader.cjs 1.1`.
