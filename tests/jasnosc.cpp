#include <cassert>
#include <cstdio>
#include <cstdint>

// Deklaracje używane przez nagłówek NeoPixel na komputerze.
#define PROGMEM
#define pgm_read_byte(p) (*(p))
uint32_t micros();
#include "klatka_led.h"

int main() {
    if (MIN_JASNOSC == 0 && MAX_JASNOSC >= 2 && KROK_PONIZEJ_1 == 0.1f) {
        float cel = nastepnaJasnosc(2, false, SZYBKI_POLOBROT_MS);
        assert(cel == 1);
        for (int i = 9; i >= 0; --i) {
            cel = nastepnaJasnosc(cel, false, SZYBKI_POLOBROT_MS);
            assert(cel == i / 10.0f);
        }
        assert(nastepnaJasnosc(cel, false, 0) == 0);
        for (int i = 1; i <= 10; ++i) {
            cel = nastepnaJasnosc(cel, true, 0);
            assert(cel == i / 10.0f);
        }
        assert(nastepnaJasnosc(cel, true, 0) == ograniczJasnosc(1 + ZMIANA_VALUE_BRIGHT));
    }

    Dithering modulacja;
    KlatkaLED obraz;
    for (int procent = 0; procent <= 100; ++procent) {
        int poziom = obraz.ustawJasnosc(procent / 100.0f);
        assert(poziom == (procent ? 1 : 0));
        assert(obraz.wymagaOdswiezania() == (procent > 0 && procent < 100));
        int ile[LICZBA_LED] = {};
        for (int n = 0; n < 100; ++n) {
            int zapalone = 0;
            for (int i = 0; i < LICZBA_LED; ++i) {
                obraz.kolory[i] = 0x010101;
                uint32_t kolor = modulacja.kolor(obraz, i);
                assert(kolor == 0 || kolor == 0x010101);
                if (kolor) {
                    ++ile[i];
                    ++zapalone;
                }
            }
            assert(abs(zapalone * 100 - procent * LICZBA_LED) < 100);
        }
        for (int n : ile) assert(n == procent);
    }
    for (int j = 1; j <= 255; ++j) {
        assert(obraz.ustawJasnosc(j) == j);
        assert(!obraz.wymagaOdswiezania());
        obraz.kolory[0] = Adafruit_NeoPixel::Color(j, 0, j);
        assert(modulacja.kolor(obraz, 0) == obraz.kolory[0]);
    }
    puts("OK: kroki 0.1, rozklad blyskow, kolory oraz zwykly zakres 1-255");
}
