#include <Arduino.h>
#include <Wire.h>
#include "filtr_gestow.h"
#include "klatka_led.h"

/// Wersja 1.0.0 - Standardpwe ruchy
// Gesty z czujnika PAJ7620U2 (Grove Gesture) na NodeMCU-32S.
// Sterowanie LED

// Obslugiwane gesty:
// gora - wlacz LED, 
// dol - wylacz LED;
// lewo/prawo - poprzedni/nastepny efekt;
// zblizenie/oddalenie dloni - kolor czerwony/bialy;
// obrot zgodnie/przeciwnie do zegara - zwieksz/zmniejsz jasnosc.
// Machanie jest ignorowane.

// NodeMCU-32S, USB u góry, pierwszy rząd pinów w rzędzie 1.
// SDA = GPIO21 (A14), SCL = GPIO22 (A17), GND = A19, 3V3 = J19.
static_assert(SDA == 21 && SCL == 22, "Sprawdz piny I2C wybranej plytki");
RevEng_PAJ7620 czujnik;
FiltrGestow filtr;
bool gotowy = false;
unsigned long ostatniRaport = 0;
unsigned long licznik = 0;

const char *nazwa(Gesture gest)
{
    switch (gest)
    {
    case GES_UP:
        return "Gora";
    case GES_DOWN:
        return "Dol";
    case GES_LEFT:
        return "Lewo";
    case GES_RIGHT:
        return "Prawo";
    case GES_FORWARD:
        return "Zblizenie dloni";
    case GES_BACKWARD:
        return "Oddalenie dloni";
    case GES_CLOCKWISE:
        return "Obrot zgodnie z zegarem";
    case GES_ANTICLOCKWISE:
        return "Obrot przeciwnie do zegara";
    case GES_WAVE:
        return "Machanie";
    default:
        return "Brak gestu";
    }
}

// Jeden odczyt każdego rejestru flag. readGesture() z RevEng 1.5.0
// po wykryciu kierunku od razu czyta 0x43 ponownie i porównuje cały bajt.
bool czytajRejestr(uint8_t adres, uint8_t &wartosc) {
    Wire.beginTransmission(PAJ7620_I2C_BUS_ADDR);
    Wire.write(adres);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(int(PAJ7620_I2C_BUS_ADDR), 1) != 1) return false;
    wartosc = Wire.read();
    return true;
}

constexpr int PRZYCISK = 27; // J9, drugi styk do J6 (GND)
constexpr int BUZZER = 25; // J11 przez 330 Ω do piezo, drugi styk do GND
constexpr int KANAL_PWM = 0;
constexpr int WYPELNIENIE = 18; // Wypełnienie PWM 18/255
// Częstotliwości w Hz i czas pojedynczego tonu w ms.
struct Sygnal { int hz; unsigned long czas; int drugiHz; };
constexpr Sygnal PIK = {1500, 20, 0};
constexpr Sygnal MINIMUM_LED = {900, 180, 0};
constexpr Sygnal MAKSIMUM_LED = {2100, 180, 0};
constexpr Sygnal WLACZENIE = {1000, 70, 1800};
constexpr Sygnal WYLACZENIE = {1800, 70, 1000};
Sygnal aktywny = {};
unsigned long startDzwieku = 0;

void zagraj(Sygnal sygnal) {
    aktywny = sygnal;
    ledcChangeFrequency(KANAL_PWM, sygnal.hz, 8);
    ledcWrite(KANAL_PWM, WYPELNIENIE);
    startDzwieku = millis();
}

void aktualizujDzwiek(unsigned long teraz) {
    if (!aktywny.czas || teraz - startDzwieku < aktywny.czas) return;
    if (aktywny.drugiHz) {
        zagraj({aktywny.drugiHz, aktywny.czas, 0});
    } else {
        ledcWrite(KANAL_PWM, 0);
        aktywny = {};
    }
}
Adafruit_NeoPixel ring(LICZBA_LED, 18, NEO_GRB + NEO_KHZ800); // A11
QueueHandle_t kolejkaLED = nullptr;

// Tylko to zadanie wysyła dane do pierścienia. Odczyty I2C w loop()
// nie wydłużają pojedynczych błysków. Przy jasności 0 i >= 1 zadanie
// śpi do kolejnej klatki animacji. W pozostałych przypadkach tempo
// transmisji i przerwę między klatkami zapewnia biblioteka NeoPixel.
void odswiezajLED(void *) {
    KlatkaLED klatka;
    Dithering modulacja;
    for (;;) {
        TickType_t czekaj = klatka.wymagaOdswiezania() ? 0 : portMAX_DELAY;
        xQueueReceive(kolejkaLED, &klatka, czekaj);
        for (int i = 0; i < LICZBA_LED; ++i)
            ring.setPixelColor(i, modulacja.kolor(klatka, i));
        ring.show();
    }
}

Efekt efekt = TECZA;
enum Widok { ANIMACJA, CZERWONY, BIALY };
Widok widok = ANIMACJA;
bool wlaczony = true;
float jasnosc = ograniczJasnosc(JASNOSC_STARTOWA); // cel wyliczony z gestów
float jasnoscLED = jasnosc;
float jasnoscPoczatkowa = jasnosc;
unsigned long startZmianyJasnosci = 0;
unsigned long startEfektu = 0;

void aktualizujJasnosc(unsigned long teraz) {
    if (jasnoscLED == jasnosc) return;
    unsigned long czas = teraz - startZmianyJasnosci;
    if (czas >= CZAS_ZMIANY_JASNOSCI_MS) {
        jasnoscLED = jasnosc;
        return;
    }
    // Łagodny początek i koniec przejścia (smoothstep).
    float t = float(czas) / CZAS_ZMIANY_JASNOSCI_MS;
    float postep = t * t * (3 - 2 * t);
    jasnoscLED = jasnoscPoczatkowa + (jasnosc - jasnoscPoczatkowa) * postep;
}

void wybierz(int krok, unsigned long teraz) {
    widok = ANIMACJA;
    efekt = static_cast<Efekt>((efekt + krok + LICZBA_EFEKTOW) % LICZBA_EFEKTOW);
    startEfektu = teraz;
    Serial.printf("Efekt %d/6: %s\n", efekt + 1, nazwy[efekt]);
}

bool klik(unsigned long teraz) {
    static bool poprzedni = false, stabilny = false;
    static unsigned long zmiana = 0;
    bool stan = digitalRead(PRZYCISK) == LOW;
    if (stan != poprzedni) {
        zmiana = teraz;
        poprzedni = stan;
    }
    if (stan != stabilny && teraz - zmiana >= 30) {
        stabilny = stan;
        return stabilny;
    }
    return false;
}

void setup() {
    Serial.begin(115200);
    pinMode(PRZYCISK, INPUT_PULLUP);
    ledcSetup(KANAL_PWM, 1500, 8);
    ledcWrite(KANAL_PWM, 0);
    ledcAttachPin(BUZZER, KANAL_PWM);
    ring.begin();
    kolejkaLED = xQueueCreate(1, sizeof(KlatkaLED));
    if (!kolejkaLED || xTaskCreatePinnedToCore(odswiezajLED, "LED", 4096, nullptr, 1, nullptr, 0) != pdPASS) {
        Serial.println("Nie udalo sie uruchomic odswiezania LED.");
        if (kolejkaLED) vQueueDelete(kolejkaLED);
        kolejkaLED = nullptr;
    }
    wybierz(0, millis());
}

Gesture odczytajGest(unsigned long teraz) {
    static unsigned long ostatniaProba = 0UL - 2000UL;
    static bool magistrala = false;
    if (!gotowy) {
        if (teraz - ostatniaProba < 2000) return GES_NONE;
        ostatniaProba = teraz;
        if (!magistrala) magistrala = Wire.begin(int(SDA), int(SCL), 100000U);
        if (!magistrala || !czujnik.begin(&Wire)) {
            Serial.println("Brak PAJ7620U2. Przycisk P27 nadal dziala.");
            return GES_NONE;
        }
        filtr = FiltrGestow();
        gotowy = true;
        ostatniRaport = teraz;
        //Serial.println("OK: PAJ7620U2 (0x73). Sterowanie gestami aktywne.");
    }

    uint8_t flagi, dodatkowe, bezObiektu;
    if (!czytajRejestr(PAJ7620_ADDR_GES_RESULT_0, flagi) ||
        !czytajRejestr(PAJ7620_ADDR_GES_RESULT_1, dodatkowe) ||
        !czytajRejestr(PAJ7620_ADDR_NO_OBJECT_COUNT, bezObiektu)) {
        gotowy = false;
        ostatniaProba = teraz;
        Serial.println("Blad odczytu I2C 0x73. Ponowie polaczenie.");
        return GES_NONE;
    }
    bool widoczna = bezObiektu == 0;
    if (teraz - ostatniRaport >= 5000) {
        ostatniRaport = teraz;
        //Serial.printf("OK: 0x73 | Akcje: %lu | dlon: %d\n", licznik, widoczna);
    }

    Gesture surowy = dekodujGest(flagi, dodatkowe);
    int x = -1, y = -1;
    if (widoczna && wlaczony) {
        x = czujnik.getObjectCenterX();
        y = czujnik.getObjectCenterY();
    }
    bool czekal = !filtr.gotowy();
    Gesture gest = filtr.odczyt(teraz, surowy, widoczna, x, y, wlaczony);
    if (flagi || (dodatkowe & GES_WAVE_FLAG)) {
        Serial.printf("[%lu ms] 0x43=0x%02X %s | dlon: %d | %s\n",
                      teraz, unsigned(flagi), nazwa(surowy), widoczna, filtr.powod());
    } else if ((gest == GES_CLOCKWISE || gest == GES_ANTICLOCKWISE) && !filtr.czasPolobrotu()) {
        Serial.printf("[%lu ms] %s | %s\n", teraz, filtr.powod(), nazwa(gest));
    }
    if (czekal && filtr.gotowy()) Serial.println("[GOTOWY]");
    return gest;
}

bool zmieniaStan(Gesture gest) {
    if (!wlaczony) return gest == GES_UP;
    switch (gest) {
        case GES_UP: return false;
        case GES_CLOCKWISE: return jasnosc < MAX_JASNOSC;
        case GES_ANTICLOCKWISE: return jasnosc > MIN_JASNOSC;
        case GES_FORWARD: return widok != CZERWONY;
        case GES_BACKWARD: return widok != BIALY;
        default: return gest != GES_NONE && gest != GES_WAVE;
    }
}

void steruj(Gesture gest, unsigned long teraz) {
    if (gest == GES_DOWN) {
        wlaczony = false;
        KlatkaLED pusta;
        if (kolejkaLED) xQueueOverwrite(kolejkaLED, &pusta);
    } else if (gest == GES_UP) {
        wlaczony = true;
        jasnoscLED = jasnosc;
    } else if (!wlaczony) {
        return; // Zachowaj ostatni efekt i jasność do ponownego włączenia.
    } else if (gest == GES_LEFT || gest == GES_RIGHT) {
        wybierz(gest == GES_RIGHT ? 1 : -1, teraz);
    } else if (gest == GES_FORWARD) {
        widok = CZERWONY;
    } else if (gest == GES_BACKWARD) {
        widok = BIALY;
    } else if (gest == GES_CLOCKWISE || gest == GES_ANTICLOCKWISE) {
        unsigned long czas = filtr.czasPolobrotu();
        float poprzednia = jasnosc;
        // Kolejne kroki sumuj do celu, ale przejście zacznij od bieżącej klatki.
        jasnoscPoczatkowa = jasnoscLED;
        startZmianyJasnosci = teraz;
        jasnosc = nastepnaJasnosc(jasnosc, gest == GES_CLOCKWISE, czas);
        if (czas) Serial.printf("Polobrot %lu ms | Zmiana %+.2f\n", czas, jasnosc - poprzednia);
    }
    const char *opis = widok == CZERWONY ? "Czerwony" : widok == BIALY ? "Bialy" : nazwy[efekt];
    Serial.printf("LED %s | %s | Jasnosc %.2f/%d\n",
                  wlaczony ? "ON" : "OFF", opis, jasnosc, MAX_JASNOSC);
}

void loop() {
    static unsigned long klatka = 0, pomiar = 0;
    unsigned long teraz = millis();
    aktualizujDzwiek(teraz);
    Gesture gest = GES_NONE;
    if (teraz - pomiar >= 15) {
        pomiar = teraz;
        gest = odczytajGest(teraz);
    }
    // Przycisk pozwala też obudzić pierścień bez czujnika.
    bool przyciskiem = klik(teraz);
    if (przyciskiem) {
        filtr = FiltrGestow(); // Usuń oczekujący gest po użyciu przycisku.
        gest = wlaczony ? GES_RIGHT : GES_UP;
    } else if (gest != GES_NONE) {
        if (zmieniaStan(gest)) {
            Serial.printf("[AKCEPTOWANY] %lu: %s\n", ++licznik, nazwa(gest));
        } else {
            Serial.printf("[BEZ ZMIANY] %s\n", nazwa(gest));
            gest = GES_NONE;
        }
    }
    if (gest != GES_NONE) {
        steruj(gest, teraz);
        // Sprawdź granice dopiero po wyliczeniu nowej jasności.
        if (gest == GES_UP) zagraj(WLACZENIE);
        else if (gest == GES_DOWN) zagraj(WYLACZENIE);
        else if (gest == GES_CLOCKWISE && jasnosc == MAX_JASNOSC) zagraj(MAKSIMUM_LED);
        else if (gest == GES_ANTICLOCKWISE && jasnosc == MIN_JASNOSC) zagraj(MINIMUM_LED);
        else if (!przyciskiem) zagraj(PIK);
    }

    const unsigned long odstepKlatek = jasnoscLED != jasnosc ? 10 : 25;
    if (kolejkaLED && wlaczony && (teraz - klatka >= odstepKlatek || gest != GES_NONE)) {
        klatka = teraz;
        aktualizujJasnosc(teraz);
        KlatkaLED obraz;
        int poziom = obraz.ustawJasnosc(jasnoscLED);
        for (int i = 0; i < LICZBA_LED; ++i) {
            obraz.kolory[i] = widok == ANIMACJA
                ? piksel(efekt, i, teraz - startEfektu, poziom)
                : Adafruit_NeoPixel::Color(poziom, widok == BIALY ? poziom : 0, widok == BIALY ? poziom : 0);
        }
        xQueueOverwrite(kolejkaLED, &obraz);
    }
}
