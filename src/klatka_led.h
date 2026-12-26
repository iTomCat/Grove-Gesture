#pragma once
#include "efekty.h"

// Obraz efektu jest liczony raz. Poniżej 1 wyświetlamy go wielokrotnie,
// zmieniając tylko to, które diody świecą w danej chwili.
struct KlatkaLED {
    uint32_t kolory[LICZBA_LED] = {};
    int procent = 0;

    int ustawJasnosc(float wartosc) {
        procent = wartosc >= 1 ? 100 : lroundf(wartosc * 100);
        if (procent == 0) return 0;
        return wartosc < 1 ? 1 : lroundf(wartosc);
    }

    bool wymagaOdswiezania() const { return procent > 0 && procent < 100; }
};

class Dithering {
    int faza[LICZBA_LED];

public:
    Dithering() {
        // Rozsuń w czasie błyski sąsiednich diod na pierścieniu 24 LED.
        for (int i = 0; i < LICZBA_LED; ++i)
            faza[i] = (i * 7 % LICZBA_LED) * 100 / LICZBA_LED;
    }

    uint32_t kolor(const KlatkaLED &klatka, int i) {
        if (klatka.procent == 100) return klatka.kolory[i];
        if (klatka.procent == 0) return 0;
        // Jedna decyzja dla całego RGB, aby np. biały zachował barwę.
        faza[i] += klatka.procent;
        if (faza[i] < 100) return 0;
        faza[i] -= 100;
        return klatka.kolory[i];
    }
};
