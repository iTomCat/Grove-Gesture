#pragma once
#include <RevEng_PAJ7620.h>
#include <math.h>

// Rozpoznaj pierwszy łuk, zanim PAJ7620 zgłosi pełny gest. Sama zmiana
// kąta względem środka nie wystarcza: daje ją też prosty ruch obok środka.
class PoczatekObrotu {
    struct Punkt {
        float x, y, kat;
    };
    Punkt punkty[5] = {};
    float poprzedniX = 0, poprzedniY = 0;
    int ile = 0, znak = 0;
    unsigned long ostatniPunkt = 0;

    // O ile zakręcił tor dłoni w środkowym punkcie trójki?
    float skret(int i) const {
        const Punkt &a = punkty[i-1], &b = punkty[i], &c = punkty[i+1];
        float ux = b.x - a.x, uy = b.y - a.y;
        float vx = c.x - b.x, vy = c.y - b.y;
        return znak * atan2f(ux*vy - uy*vx, ux*vx + uy*vy) * 180 / PI;
    }

public:
    void reset() { ile = 0; }

    bool zapowiadaLuk() const {
        if (ile < 3) return false;
        float kat = skret(1);
        return kat > 14 && kat < 55;
    }

    Gesture odczyt(unsigned long teraz, int x, int y) {
        float dx = GESTURE_RANGE_MID - x, dy = y - GESTURE_RANGE_MID;
        if (x < 0 || y < 0 || x > 4095 || y > 4095 || dx*dx + dy*dy < 360.0f*360.0f) {
            reset();
            return GES_NONE;
        }
        if (teraz - ostatniPunkt > 400) reset();
        // Wygładź drgania przed oceną kształtu początkowego łuku.
        if (ile) {
            dx = (poprzedniX + dx) * 0.5f;
            dy = (poprzedniY + dy) * 0.5f;
        }
        poprzedniX = dx;
        poprzedniY = dy;
        Punkt p = {dx, dy, atan2f(dy, dx)};
        if (ile) {
            float delta = remainderf(p.kat - punkty[ile-1].kat, 2 * PI) * 180 / PI;
            if (fabsf(delta) < 28) return GES_NONE;
            int kierunek = delta > 0 ? 1 : -1;
            if (fabsf(delta) > 60) {
                reset();
            } else if (ile >= 2 && kierunek != znak) {
                punkty[0] = punkty[ile-1];
                ile = 1;
            }
            znak = kierunek;
        }
        ostatniPunkt = teraz;
        punkty[ile++] = p;
        if (ile < 5) return GES_NONE;

        // Szukamy krzywizny na obu końcach łuku. Pojedynczy zakręt
        // (np. lewo, potem dół) nie powinien uruchomić regulacji.
        float a = skret(1), b = skret(2), c = skret(3);
        if (a > 14 && c > 14 && b > 5 && a < 55 && b < 55 && c < 55 && a+b+c > 50) {
            reset();
            return znak > 0 ? GES_CLOCKWISE : GES_ANTICLOCKWISE;
        }
        // Pomiń pierwszy punkt, by ruch wejściowy nie zepsuł całego koła.
        for (int i = 1; i < 5; ++i) punkty[i-1] = punkty[i];
        ile = 4;
        return GES_NONE;
    }
};
