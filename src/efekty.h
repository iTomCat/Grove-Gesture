#pragma once
#include <Adafruit_NeoPixel.h>
#include <math.h>

constexpr int LICZBA_LED = 24;

// Ustawienia jasności pierścienia. Po zmianie wgraj program ponownie.
constexpr int MAX_JASNOSC = 255;
constexpr float MIN_JASNOSC = 0.0f; // np. 0.1f, jeśli pierścień ma nigdy nie zgasnąć przy regulacji
constexpr float JASNOSC_STARTOWA = 120;
constexpr int ZMIANA_VALUE_BRIGHT = 10; // pierwszy gest i wolny półobrót
constexpr float KROK_PONIZEJ_1 = 0.1f; // stały krok między 0 a 1
constexpr int MNOZNIK_SZYBKIEGO_OBROTU = 4; // 1 wyłącza przyspieszenie
constexpr int SZYBKI_POLOBROT_MS = 300;
constexpr int WOLNY_POLOBROT_MS = 900;
constexpr int CZAS_ZMIANY_JASNOSCI_MS = 240; // 0 = bez wygładzania

static_assert(0 <= MIN_JASNOSC && MIN_JASNOSC <= MAX_JASNOSC && MAX_JASNOSC <= 255,
              "Wymagane: 0 <= MIN_JASNOSC <= MAX_JASNOSC <= 255");
static_assert(ZMIANA_VALUE_BRIGHT >= 1 && ZMIANA_VALUE_BRIGHT <= 255,
              "Krok jasnosci musi byc w zakresie 1-255");
static_assert(KROK_PONIZEJ_1 >= 0.01f && KROK_PONIZEJ_1 <= 1.0f,
              "Krok ponizej 1 musi byc w zakresie 0.01-1");
static_assert(MNOZNIK_SZYBKIEGO_OBROTU >= 1 && MNOZNIK_SZYBKIEGO_OBROTU <= 255,
              "Mnoznik musi byc w zakresie 1-255");
static_assert(SZYBKI_POLOBROT_MS > 0 && SZYBKI_POLOBROT_MS < WOLNY_POLOBROT_MS,
              "Sprawdz czasy polobrotu");
static_assert(CZAS_ZMIANY_JASNOSCI_MS >= 0, "Czas przejscia nie moze byc ujemny");

inline int krokJasnosci(unsigned long ms) {
    // Bez pomiaru czasu stosuj krok podstawowy. Kwadrat daje precyzję przy wolnym ruchu.
    if (!ms || ms >= WOLNY_POLOBROT_MS) return ZMIANA_VALUE_BRIGHT;
    float tempo = ms <= SZYBKI_POLOBROT_MS ? 1.0f :
        float(WOLNY_POLOBROT_MS - ms) / (WOLNY_POLOBROT_MS - SZYBKI_POLOBROT_MS);
    return lroundf(ZMIANA_VALUE_BRIGHT * (1 + (MNOZNIK_SZYBKIEGO_OBROTU - 1) * tempo * tempo));
}

constexpr float ograniczJasnosc(float wartosc) {
    return wartosc < MIN_JASNOSC ? MIN_JASNOSC : wartosc > MAX_JASNOSC ? MAX_JASNOSC : wartosc;
}

inline float nastepnaJasnosc(float cel, bool rozjasnij, unsigned long czas) {
    if (cel < 1 || (cel == 1 && !rozjasnij)) {
        // Licz w setnych, aby po dziesięciu krokach 0.1 osiągnąć dokładnie 1.
        int krok = lroundf(100 * KROK_PONIZEJ_1);
        int setne = lroundf(100 * cel) + (rozjasnij ? krok : -krok);
        return ograniczJasnosc(setne >= 100 ? 1.0f : setne / 100.0f);
    }
    // Nawet szybkie przyciemnienie zatrzymuje się najpierw na 1.
    int krok = krokJasnosci(czas);
    return ograniczJasnosc(rozjasnij ? cel + krok : fmaxf(1, cel - krok));
}

enum Efekt { TECZA, KOMETA, OGIEN, PORTAL, GWIAZDY, LICZBA_EFEKTOW };
const char *const nazwy[] = {"Tecza", "Kometa", "Ogien", "Portal", "Gwiazdy"};
static_assert(sizeof(nazwy) / sizeof(nazwy[0]) == LICZBA_EFEKTOW, "Brak nazwy");

inline float fala(float faza) {
    return 0.5f + 0.5f * cosf(6.2831853f * faza);
}

// Składowe RGB w zakresie 0..1. Ograniczamy także sumę kanałów.
inline uint32_t rgb(int jasnosc, float r, float g, float b) {
    float skala = jasnosc / fmaxf(1.0f, (r + g + b) / 1.5f);
    return Adafruit_NeoPixel::Color(lroundf(r * skala), lroundf(g * skala), lroundf(b * skala));
}

inline uint32_t piksel(Efekt efekt, int i, unsigned long ms, int jasnosc) {
    float x = float(i) / LICZBA_LED;
    float t = (ms % 12000UL) / 1000.0f;
    switch (efekt) {
    case TECZA: {
        float h = x - t / 6;
        return Adafruit_NeoPixel::ColorHSV(uint16_t((h - floorf(h)) * 65535), 255, jasnosc);
    }
    case KOMETA: {
        // Turkusowy ślad za pojedynczą głową, jeden obrót na 1,5 s.
        float d = t / 1.5f - x + 0.06f;
        d = d - floorf(d) - 0.06f;
        float z = d < 0 ? d * 32 : d * 5;
        float blask = expf(-z * z);
        return rgb(jasnosc, blask * blask * blask, blask, sqrtf(blask));
    }
    case OGIEN: {
        float zar = 0.45f * fala(3*x - t) + 0.35f * fala(7*x + t*2.75f)
                  + 0.20f * fala(i*0.618f - t*4.5f);
        return rgb(jasnosc, 0.18f + 0.82f * zar, 0.68f * zar * zar, 0);
    }
    case PORTAL: {
        // Dwa lustrzane łuki rozchodzą się i zbiegają po przeciwnej stronie.
        float odleglosc = fabsf(2*x - 1) - fala(t / 4);
        float luk = expf(-45 * odleglosc * odleglosc);
        return rgb(jasnosc, luk, 0, 0.16f + 0.84f * luk * luk);
    }
    case GWIAZDY: {
        float iskra = powf(fala(i*0.381966f + t*(4 + i%5)/12), 14);
        return rgb(jasnosc, iskra, iskra, 0.17f + 0.83f * iskra);
    }
    default: return 0;
    }
}
