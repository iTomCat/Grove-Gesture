# Pierścień 24 WS2812 sterowany gestami

Odłącz USB i baterię MB102 przed zmianą połączeń.

## Czujnik Grove

Ustaw ESP32 jak na zdjęciu IMG_1958, z USB u góry i pierwszą parą pinów w rzędzie 1. Kolumna A jest po lewej, J po prawej. Jeśli ESP32 zostało przesunięte, kieruj się nazwami pinów. Użyj kabla Grove z czterema końcówkami męskimi do płytki stykowej. Sprawdź nadruk modułu, szczególnie przy niestandardowym kablu.

| Grove | Typowy kolor | Otwór | ESP32 |
|---|---|---|---|
| GND | czarny | A19 | GND |
| VCC | czerwony | J19 | 3V3 |
| SDA | biały | A14 | GPIO21 |
| SCL | żółty | A17 | GPIO22 |

## Pierścień i przycisk

| Element | Połączenie |
|---|---|
| DIN | A11 (GPIO18) przez 330 Ω przy DIN |
| Zasilanie pierścienia | 5 V z MB102 |
| GND pierścienia | GND z MB102 i A13 (GND ESP32) |
| Przycisk chwilowy | J9 (GPIO27) i J6 (GND) |

## Uruchomienie

1. Włącz MB102 zasilany baterią 9 V. Na pierścień podaj wyłącznie 5 V. Następnie podłącz ESP32 przez USB.
2. W PlatformIO wybierz projekt Grove-Gesture i Upload. Jeśli trzeba, przytrzymaj IO0 do rozpoczęcia zapisu.
3. Po starcie pojawi się tęcza. Przycisk i ruch w prawo wybierają następny efekt, ruch w lewo poprzedni. Po ostatnim efekcie wraca pierwszy. [Podgląd sześciu animacji](podglad.html)
4. Przesuwaj dłoń 5–10 cm nad czujnikiem. Monitor 115200 pokazuje odczyty czujnika, decyzje filtra i wybrany efekt.
5. Przy braku czujnika nadal możesz używać przycisku. Jeśli widzisz komunikat o braku czujnika, odłącz zasilanie i sprawdź przewody według tabeli.

[Dokumentacja czujnika](https://wiki.seeedstudio.com/Grove-Gesture_v1.0/)

## Sterowanie pierścieniem

| Gest | Działanie |
|---|---|
| Góra / dół | Włącz / wyłącz światło |
| Prawo / lewo | Następny / poprzedni efekt |
| Zbliżenie / oddalenie | Wszystkie diody czerwone / białe |
| Obrót zgodnie z ruchem wskazówek zegara | Jaśniej |
| Obrót przeciwnie do ruchu wskazówek zegara | Ciemniej |

Gest w bok lub przycisk przywraca animacje. W [efekty.h](src/efekty.h) ustaw minimum (`MIN_JASNOSC`), maksimum (`MAX_JASNOSC`) i jasność po uruchomieniu (`JASNOSC_STARTOWA`), a następnie wgraj program. Obecny zakres to 0–255, start 120.
Po zgaszeniu lampę można włączyć gestem w górę lub przyciskiem P27. Lampa pamięta efekt i jasność do restartu ESP32.

## Regulacja obrotem

### Jasność poniżej 1

Przyciemnianie najpierw zatrzymuje się na 1. Kolejne kroki w lewo dają 0,9 → 0,8 → … → 0. W tym zakresie krok `KROK_PONIZEJ_1 = 0.1f` jest stały niezależnie od prędkości. Przy 0 diody gasną, ale obrót w prawo znów zwiększa jasność. Po dojściu do 1 następny krok w prawo korzysta z normalnej regulacji. Jeśli chcesz zatrzymać się na 0,1, ustaw `MIN_JASNOSC = 0.1f`.

Tylko między 0 a 1 ESP32 szybko przełącza diody między zgaszeniem a kolorem efektu przy jasności 1. Przy 0,1 każda dioda pokazuje swój kolor przez 1 z 10 klatek. Błyski są rozłożone w czasie między diodami. Przy bardzo małych wartościach może być widoczne migotanie, szczególnie w ruchu i na nagraniu. W monitorze pojawi się np. `Jasnosc 0.30/255`.

### Płynne przejścia i przyspieszenie od 1

W monitorze widać jasność docelową. Diody płynnie osiągają ją w około 240 ms. Kolejny gest aktualizuje cel, a przejście zaczyna się od aktualnie widocznej jasności. Czas ustawisz w [efekty.h](src/efekty.h) przez `CZAS_ZMIANY_JASNOSCI_MS`. Wartość 0 wyłącza wygładzanie.

Zacznij zakreślać dłonią koło wokół środka czujnika. ESP32 rozpoznaje łuk z pięciu pozycji dłoni, zwykle po około 120° ruchu (`start z luku`). Może też zareagować na wcześniejsze zgłoszenie obrotu przez PAJ7620U2 (`start z czujnika`). Obie drogi dają jeden pierwszy krok o `ZMIANA_VALUE_BRIGHT` (10). Od tej chwili program mierzy czas kolejnych półobrotów na podstawie pozycji dłoni. W monitorze pojawi się np. `Polobrot 600 ms | Zmiana +18`.

| Czas półobrotu | Zmiana jasności w prawo / w lewo |
|---|---|
| 900 ms lub dłużej | +10 / −10 |
| 600 ms | +18 / −18 |
| 300 ms lub krócej | +40 / −40 |

W [efekty.h](src/efekty.h) możesz zmienić oba progi czasu (`WOLNY_POLOBROT_MS`, `SZYBKI_POLOBROT_MS`) i maksymalny mnożnik kroku (`MNOZNIK_SZYBKIEGO_OBROTU`). Między progami krok rośnie kwadratowo. Mnożnik 1 wyłącza przyspieszenie.

## Potwierdzenie gestu

Pasywny przetwornik piezo z zestawu Forbota podłącz przez 330 Ω do J11 (GPIO25), a drugi przewód do wspólnej masy. Zwykły gest daje piknięcie 20 ms. Osiągnięcie minimum daje pojedynczy niski ton 180 ms, a maksimum wysoki ton 180 ms. Dalsze kręcenie w tę samą stronę jest ciche. Włączenie gestem lub przyciskiem daje dwa rosnące tony, wyłączenie dwa malejące. Zmiana efektu przyciskiem pozostaje cicha.

## Test po wgraniu

1. Przy włączonej lampie zbliż otwartą dłoń do około 5 cm nad środkiem czujnika. Gdy pierścień zrobi się czerwony, zatrzymaj dłoń na około 0,4 s. Odsuń ją prosto od czujnika do około 10 cm, bez ruchu w bok. Wszystkie diody powinny być białe.
2. Przesuń dłoń w lewo i zaraz ją opuść. Powinna zmienić się tylko animacja. Po sekundzie wykonaj osobny ruch w dół, żeby zgasić lampę. Po kolejnej sekundzie włącz ją gestem w górę.
3. Zakreślaj koła przeciwnie do ruchu wskazówek zegara. Jasność powinna maleć stopniowo. Zatrzymaj dłoń i sprawdź, czy zmiany ustają.

### Co widać w monitorze 115200

| Komunikat | Znaczenie |
|---|---|
| `0x43=0x20 Oddalenie dloni` | Czujnik zgłosił oddalenie. Flaga 0x20 może też wystąpić z kierunkiem, np. 0x24. |
| `dlon: 0` | W chwili odczytu czujnik już nie widzi dłoni. Samo zniknięcie nie wywołuje gestu. |
| `szybki powrot dloni` | Od zmiany koloru minęło mniej niż 300 ms. Zatrzymaj dłoń na chwilę przed ruchem powrotnym. |
| `[AKCEPTOWANY]` i `LED ON \| Bialy` | Program zmienił kolor na biały. |
| `[BEZ ZMIANY]` | Na przykład pierścień już świeci na biało lub osiągnął granicę jasności. |

Jeśli przy kilku próbach brakuje wpisu `Oddalenie dloni`, sprawdź surowe wartości z `0x43`. Zachowaj kilka linii z całej próby, łącznie ze zbliżeniem.

## Jak działa filtr

Czasy można dostroić w [filtr_gestow.h](src/filtr_gestow.h). Program sprawdza flagi co 15 ms. W trakcie oczekiwania na rozpoznanie gestu nadal odświeża LED i obsługuje przycisk.

- Pierwszy ruch w bok, górę lub dół może być początkiem zbliżenia, oddalenia lub obrotu. [Przykład Seeed](https://wiki.seeedstudio.com/Grove-Gesture_v1.0/) sprawdza kolejne zgłoszenie po 800 ms. Tutaj przy widocznej dłoni filtr czeka do 600 ms, a przy rozpoczętym łuku do 1100 ms. Przy szybkim przesunięciu wystarczy 105 ms od wykrycia kierunku i 60 ms bez dłoni.
- Po zwykłej komendzie filtr czeka co najmniej 220 ms i wymaga 105 ms bez dłoni lub 650 ms ciszy. Przejście czerwony ↔ biały jest możliwe już po 300 ms, nawet jeśli czujnik cały czas widzi dłoń.
- Przez 800 ms po akcji filtr ignoruje włączanie i wyłączanie. Inny gest w czasie rozpoznawania ruchu pionowego anuluje oczekującą zmianę zasilania.
- Po rozpoznaniu obrotu filtr mierzy kolejne łuki 180°. Gdy zawrócisz, półobrót liczy się od miejsca zawrócenia. Jeśli czujnik nie podaje użytecznej pozycji, kolejne zgłoszenie obrotu może dać krok podstawowy bez przyspieszenia.

Po pierwszej kompilacji PlatformIO możesz sprawdzić filtr i regulację jasności bez płytki poleceniem `sh tests/run.sh` w katalogu `Grove-Gesture`.
