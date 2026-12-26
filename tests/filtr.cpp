#include <initializer_list>
#include "filtr_gestow.h"
#include <cassert>
#include <cstdio>
#include <climits>

// Kolejne próbki co 15 ms, jak w loop(). Wszystkie zwrócone gesty są sprawdzane.
struct Proba {
    FiltrGestow filtr;
    unsigned long t = 15000;
    bool zasilanie = true;

    void krok(Gesture g, bool widoczna, Gesture oczekiwany, int x = -1, int y = -1) {
        Gesture wynik = filtr.odczyt(t, g, widoczna, x, y, zasilanie);
        if (wynik != oczekiwany)
            fprintf(stderr, "%lu ms: oczekiwano %d, otrzymano %d\n", t, oczekiwany, wynik);
        assert(wynik == oczekiwany);
        if (wynik == GES_DOWN) zasilanie = false;
        if (wynik == GES_UP) zasilanie = true;
        t += 15;
    }
    void cisza(int ms, bool widoczna) {
        for (int i = 0; i < ms; i += 15) krok(GES_NONE, widoczna, GES_NONE);
    }
    void szybko(Gesture g) {
        krok(g, false, GES_NONE);
        cisza(90, false);
        krok(GES_NONE, false, g);
    }
};

int main() {
    assert(dekodujGest(0x20, 0) == GES_BACKWARD);
    assert(dekodujGest(0x20 | GES_UP_FLAG, 0) == GES_BACKWARD);
    assert(dekodujGest(0x10 | GES_LEFT_FLAG, 0) == GES_FORWARD);
    assert(dekodujGest(0x30, 0) == GES_NONE);
    assert(dekodujGest(0xff, 0xff) == GES_NONE);
    assert(dekodujGest(GES_LEFT_FLAG | GES_DOWN_FLAG, 0) == GES_NONE);
    assert(dekodujGest(0, GES_WAVE_FLAG) == GES_WAVE);

    // Pierwszym gestem po uruchomieniu też może być oddalenie.
    Proba start;
    start.krok(GES_BACKWARD, false, GES_BACKWARD);
    start.cisza(300, false);
    start.krok(GES_RIGHT, true, GES_NONE);
    start.cisza(90, true);
    start.krok(GES_FORWARD, true, GES_FORWARD);
    start.cisza(435, true);
    start.krok(dekodujGest(0x24, 0), false, GES_BACKWARD);

    // Dłoń nie musi wyjść z pola widzenia między czerwonym i białym.
    Proba kolor;
    kolor.krok(GES_FORWARD, true, GES_FORWARD);
    kolor.cisza(150, true);
    kolor.krok(GES_BACKWARD, true, GES_NONE);
    kolor.cisza(225, true);
    kolor.krok(GES_BACKWARD, false, GES_BACKWARD);
    kolor.cisza(330, false);
    kolor.krok(GES_FORWARD, true, GES_FORWARD);

    // Ruch wejściowy nie może zabrać oddalenia, nawet gdy dłoń znika w ostatniej próbce.
    for (Gesture g : {GES_LEFT, GES_RIGHT, GES_DOWN, GES_UP}) {
        Proba wejscie;
        wejscie.krok(g, true, GES_NONE);
        wejscie.cisza(435, true);
        wejscie.krok(GES_BACKWARD, false, GES_BACKWARD);
    }

    // Szybkie przesunięcie i odruchowe opuszczenie ręki.
    Proba bok;
    bok.szybko(GES_LEFT);
    bok.cisza(540, false);
    bok.krok(GES_DOWN, true, GES_NONE);
    bok.cisza(750, false);
    assert(bok.zasilanie);
    bok.szybko(GES_DOWN);
    bok.cisza(900, false);
    bok.krok(GES_FORWARD, true, GES_NONE);
    bok.krok(GES_RIGHT, false, GES_NONE);
    bok.szybko(GES_UP);

    // Włączanie i wyłączanie wymaga jednoznacznego ruchu.
    Proba przypadek;
    przypadek.krok(GES_DOWN, true, GES_NONE);
    przypadek.krok(GES_WAVE, true, GES_NONE);
    przypadek.cisza(900, false);
    assert(przypadek.zasilanie);
    przypadek.szybko(GES_DOWN);
    przypadek.cisza(900, false);
    przypadek.krok(GES_UP, true, GES_NONE);
    przypadek.krok(GES_BACKWARD, false, GES_NONE);
    przypadek.cisza(900, false);
    assert(!przypadek.zasilanie);
    przypadek.szybko(GES_UP);

    // Dłoń ciągle widoczna, ale po okresie ciszy wolno sterować ponownie.
    Proba widok;
    widok.krok(GES_LEFT, true, GES_NONE);
    widok.cisza(585, true);
    widok.krok(GES_NONE, true, GES_LEFT);
    widok.cisza(660, true);
    assert(widok.filtr.gotowy());
    widok.krok(GES_BACKWARD, true, GES_BACKWARD);

    // Pierwszy krok po ok. 120° bez sprzętowego zgłoszenia obrotu.
    // Start blisko granicy -PI/PI, ruch kierunkowy na wejściu i późna flaga.
    for (int znak : {-1, 1}) {
        Gesture kierunek = znak > 0 ? GES_CLOCKWISE : GES_ANTICLOCKWISE;
        for (int n : {2, 5, 15}) {
            Proba startLuku;
            int pierwszy = 0;
            for (int i = 0; i <= (pierwszy ? pierwszy + 6*n : 5*n); ++i) {
                double a = znak * (150 + 30.0*i/n) * PI/180;
                Gesture g = i == 0 ? GES_LEFT : pierwszy && i == pierwszy+n ? kierunek : GES_NONE;
                Gesture wynik = startLuku.filtr.odczyt(15UL*i, g, true,
                    GESTURE_RANGE_MID - lround(1000*cos(a)), GESTURE_RANGE_MID + lround(1000*sin(a)), true);
                if (!pierwszy && wynik != GES_NONE) {
                    assert(wynik == kierunek && i >= 3*n && i <= 5*n);
                    assert(startLuku.filtr.czasPolobrotu() == 0);
                    pierwszy = i;
                } else {
                    assert(wynik == (pierwszy && i == pierwszy + 6*n ? kierunek : GES_NONE));
                }
            }
            assert(pierwszy);
            assert(startLuku.filtr.czasPolobrotu() == 90UL*n);
        }
    }

    // Ruch w linii prostej obok środka może zmienić kąt nawet o ponad 120°.
    // Ani on, ani opuszczenie dłoni po ruchu w lewo nie są kołem.
    for (int trasa : {0, 1, 2}) {
        Proba prosta;
        for (int i = 0; i <= 36; ++i) {
            int x = trasa == 2 ? 900 - 100*(i < 18 ? i : 18) : 1800 - 100*i;
            int y = trasa == 2 ? -900 + 100*(i > 18 ? i-18 : 0) : 450*trasa;
            prosta.krok(i == 0 ? GES_LEFT : GES_NONE, true, GES_NONE,
                        GESTURE_RANGE_MID - x, GESTURE_RANGE_MID + y);
        }
        prosta.cisza(45, true);
        prosta.krok(GES_NONE, true, GES_LEFT);
    }

    Proba poEfekcie;
    poEfekcie.szybko(GES_RIGHT);
    poEfekcie.cisza(90, true);
    poEfekcie.krok(GES_DOWN, true, GES_NONE);
    poEfekcie.cisza(120, true);
    poEfekcie.krok(GES_ANTICLOCKWISE, true, GES_ANTICLOCKWISE);

    Proba wylaczona;
    wylaczona.zasilanie = false;
    for (int i = 0; i <= 36; ++i) {
        double a = i * PI/18;
        wylaczona.krok(GES_NONE, true, GES_NONE, GESTURE_RANGE_MID - lround(1000*cos(a)),
                       GESTURE_RANGE_MID + lround(1000*sin(a)));
    }

    Proba obrot;
    obrot.krok(GES_CLOCKWISE, true, GES_CLOCKWISE);
    for (int i = 0; i <= 24; ++i) {
        double a = i * PI / 24;
        obrot.krok(GES_NONE, true, i == 24 ? GES_CLOCKWISE : GES_NONE,
            GESTURE_RANGE_MID - lround(1000*cos(a)), GESTURE_RANGE_MID + lround(1000*sin(a)));
    }
    obrot.cisza(800, true);
    obrot.krok(GES_ANTICLOCKWISE, true, GES_ANTICLOCKWISE);
    obrot.cisza(300, false);
    obrot.krok(GES_WAVE, false, GES_NONE);
    obrot.krok(GES_BACKWARD, false, GES_BACKWARD);

    // Kolejne półobroty w obu kierunkach. Flagi w trakcie nie dublują kroków.
    for (int znak : {-1, 1}) {
        Proba seria;
        Gesture kierunek = znak > 0 ? GES_CLOCKWISE : GES_ANTICLOCKWISE;
        seria.krok(kierunek, true, kierunek, GESTURE_RANGE_MID - 1000, GESTURE_RANGE_MID);
        assert(seria.filtr.czasPolobrotu() == 0);
        int numer = 0;
        for (int n : {80, 40, 20, 12}) {
            for (int i = 1; i <= n; ++i) {
                double a = znak * PI * (numer + double(i)/n);
                seria.krok(i == n/2 || i == n ? kierunek : GES_NONE, true,
                           i == n ? kierunek : GES_NONE,
                           GESTURE_RANGE_MID - lround(1000*cos(a)),
                           GESTURE_RANGE_MID + lround(1000*sin(a)));
            }
            assert(seria.filtr.czasPolobrotu() == 15UL*n);
            ++numer;
        }
        for (int i = 0; i < 50; ++i)
            seria.krok(GES_NONE, true, GES_NONE, GESTURE_RANGE_MID - 1000, GESTURE_RANGE_MID);
        assert(seria.filtr.gotowy());
    }

    // Po 90° w prawo zawróć i zrób półobrót w lewo.
    Proba zwrot;
    zwrot.krok(GES_CLOCKWISE, true, GES_CLOCKWISE, GESTURE_RANGE_MID - 1000, GESTURE_RANGE_MID);
    for (int i = 1; i <= 30; ++i) {
        double a = PI * (i <= 10 ? i : 20-i) / 20;
        zwrot.krok(GES_NONE, true, i == 30 ? GES_ANTICLOCKWISE : GES_NONE,
                   GESTURE_RANGE_MID - lround(1000*cos(a)), GESTURE_RANGE_MID + lround(1000*sin(a)));
    }
    assert(zwrot.filtr.czasPolobrotu() == 300);

    // Nawet chwilowy brak dłoni nie powinien przyspieszać regulacji.
    Proba kolo;
    kolo.krok(GES_CLOCKWISE, false, GES_CLOCKWISE);
    kolo.cisza(225, false);
    kolo.krok(GES_CLOCKWISE, false, GES_NONE);
    kolo.cisza(45, false);
    kolo.krok(GES_CLOCKWISE, false, GES_CLOCKWISE);

    Proba zawijanie;
    zawijanie.t = ULONG_MAX - 45;
    zawijanie.szybko(GES_RIGHT);
    zawijanie.cisza(240, false);
    zawijanie.szybko(GES_LEFT);
    puts("OK: flagi, kolory, wejscie, opuszczenie dloni, zasilanie, obroty i zegar");
}
