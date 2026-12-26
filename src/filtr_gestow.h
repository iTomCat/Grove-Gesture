#pragma once
#include "poczatek_obrotu.h"

// Rejestr 0x43 jest maską bitową. Ruch w głąb może wystąpić razem
// z kierunkiem wejścia dłoni. Sprzecznych flag nie rozstrzygamy na siłę.
inline Gesture dekodujGest(uint8_t flagi, uint8_t dodatkowe) {
    const uint8_t osZ = flagi & (GES_FORWARD_FLAG | GES_BACKWARD_FLAG);
    if (osZ == GES_BACKWARD_FLAG) return GES_BACKWARD;
    if (osZ == GES_FORWARD_FLAG) return GES_FORWARD;
    if (osZ) return GES_NONE;

    const uint8_t obrot = flagi & (GES_CLOCKWISE_FLAG | GES_ANTI_CLOCKWISE_FLAG);
    if (obrot == GES_CLOCKWISE_FLAG) return GES_CLOCKWISE;
    if (obrot == GES_ANTI_CLOCKWISE_FLAG) return GES_ANTICLOCKWISE;
    switch (flagi) {
        case GES_UP_FLAG: return GES_UP;
        case GES_DOWN_FLAG: return GES_DOWN;
        case GES_LEFT_FLAG: return GES_LEFT;
        case GES_RIGHT_FLAG: return GES_RIGHT;
        case 0: return (dodatkowe & GES_WAVE_FLAG) ? GES_WAVE : GES_NONE;
        default: return GES_NONE;
    }
}

class FiltrGestow {
    // Wszystkie czasy w ms. Krótsza ścieżka dla ruchu przez całe pole widzenia.
    static constexpr unsigned long SZYBKI_RUCH = 105;
    static constexpr unsigned long KONIEC_RUCHU = 60;
    static constexpr unsigned long CZAS_NA_GLEBIE = 600;
    static constexpr unsigned long PRZERWA = 220;
    static constexpr unsigned long ZMIANA_GLEBI = 300;
    static constexpr unsigned long CISZA = 650;
    static constexpr unsigned long OCHRONA_ZASILANIA = 800;
    static constexpr unsigned long PRZERWA_BEZ_KATA = 300;

    enum Stan { GOTOWY, OCZEKIWANIE, BLOKADA, OBROT };
    Stan stan = GOTOWY;
    PoczatekObrotu poczatekObrotu;
    Gesture oczekujacy = GES_NONE, ostatni = GES_NONE;
    unsigned long poczatek = 0, ostatniKrok = 0, poczatekBraku = 0, ostatniRuch = 0;
    bool brakDloni = false, mamyKat = false;
    float kat = 0, luk = 0, ostatniLuk = 0;
    float minimumLuku = 0, maksimumLuku = 0;
    unsigned long czasMinimum = 0, czasMaksimum = 0, czasLuku = 0;
    const char *decyzja = "-";

    static bool obrot(Gesture g) {
        return g == GES_CLOCKWISE || g == GES_ANTICLOCKWISE;
    }

    static bool zasilanie(Gesture g) {
        return g == GES_UP || g == GES_DOWN;
    }

    Gesture wybierz(Gesture g, unsigned long teraz) {
        poczatekObrotu.reset();
        stan = obrot(g) ? OBROT : BLOKADA;
        ostatniKrok = ostatniRuch = teraz;
        ostatni = g;
        mamyKat = false;
        luk = ostatniLuk = 0;
        czasLuku = 0;
        minimumLuku = maksimumLuku = 0;
        czasMinimum = czasMaksimum = teraz;
        decyzja = "wybrano";
        return g;
    }

    // X maleje w prawo, Y rośnie w dół (układ współrzędnych PAJ7620).
    Gesture sledz(unsigned long teraz, int x, int y) {
        float dx = GESTURE_RANGE_MID - x, dy = y - GESTURE_RANGE_MID;
        if (x < 0 || y < 0 || x > 4095 || y > 4095 ||
            dx*dx + dy*dy < 360.0f * 360.0f) {
            mamyKat = false;
            return GES_NONE;
        }
        float nowy = atan2f(dy, dx);
        float zmiana = mamyKat ? remainderf(nowy - kat, 2 * PI) : 0;
        if (!mamyKat && luk == 0) czasMinimum = czasMaksimum = teraz;
        kat = nowy;
        mamyKat = true;
        if (fabsf(zmiana) >= PI / 2) return GES_NONE;
        luk += zmiana;
        // Małe zmiany sumujemy również przy bardzo wolnym kręceniu.
        if (fabsf(luk - ostatniLuk) >= 0.14f) {
            ostatniLuk = luk;
            ostatniRuch = teraz;
        }
        // Po zmianie kierunku licz 180° od punktu zawrócenia.
        if (luk < minimumLuku) {
            minimumLuku = luk;
            czasMinimum = teraz;
        }
        if (luk > maksimumLuku) {
            maksimumLuku = luk;
            czasMaksimum = teraz;
        }
        if (maksimumLuku - minimumLuku < PI - 0.001f) return GES_NONE;
        bool zgodnie = luk == maksimumLuku;
        Gesture kierunek = zgodnie ? GES_CLOCKWISE : GES_ANTICLOCKWISE;
        czasLuku = teraz - (zgodnie ? czasMinimum : czasMaksimum);
        // Zachowaj nadwyżkę kąta i ostatnią pozycję na kolejny półobrót.
        luk -= zgodnie ? minimumLuku + PI : maksimumLuku - PI;
        ostatniLuk = luk;
        minimumLuku = fminf(0, luk);
        maksimumLuku = fmaxf(0, luk);
        czasMinimum = czasMaksimum = ostatniRuch = ostatniKrok = teraz;
        ostatni = kierunek;
        decyzja = "polobrot";
        return kierunek;
    }

public:
    unsigned long czasPolobrotu() const { return czasLuku; }
    bool gotowy() const { return stan == GOTOWY; }
    const char *powod() const { return decyzja; }

    Gesture odczyt(unsigned long teraz, Gesture g, bool widoczna, int x, int y, bool wlaczony) {
        // Najpierw uwzględnij przerwę PRZED bieżącą próbką. Nowy gest
        // nie może cofać osiągniętej już gotowości.
        const unsigned long odAkcji = teraz - ostatniKrok;
        const bool wycofana = brakDloni && teraz - poczatekBraku >= SZYBKI_RUCH;
        const unsigned long przerwa = stan == OBROT ? PRZERWA_BEZ_KATA : PRZERWA;
        if ((stan == BLOKADA || stan == OBROT) && odAkcji >= przerwa &&
            (wycofana || teraz - ostatniRuch >= CISZA)) {
            stan = GOTOWY;
        }
        if (!widoczna && !brakDloni) poczatekBraku = teraz;
        brakDloni = !widoczna;
        const bool glebia = g == GES_FORWARD || g == GES_BACKWARD;

        // Bezpośrednie oddalenie po świadomym zbliżeniu jest dozwolone,
        // także gdy dłoń ani na chwilę nie zniknęła z pola widzenia.
        if (glebia && ((g == GES_BACKWARD && ostatni == GES_FORWARD) ||
                       (g == GES_FORWARD && ostatni == GES_BACKWARD))) {
            if (odAkcji < ZMIANA_GLEBI) {
                decyzja = "szybki powrot dloni";
                return GES_NONE;
            }
            if (wlaczony) return wybierz(g, teraz);
        }

        if (stan == OBROT) {
            Gesture ruch = sledz(teraz, x, y);
            if (ruch != GES_NONE) return ruch;
            // Flagi z czujnika nie dublują kroków liczonych z pozycji dłoni.
            if (obrot(g) && !mamyKat && odAkcji >= PRZERWA_BEZ_KATA &&
                teraz - ostatniRuch >= PRZERWA_BEZ_KATA) return wybierz(g, teraz);
            decyzja = "trwa obrot";
            return GES_NONE;
        }
        // Flaga sprzętowa lub tor dłoni mogą rozpocząć regulację. Nie
        // przedłużaj blokady obrotu kolejnymi flagami kierunkowymi.
        if (wlaczony && !glebia) {
            Gesture lukDloni = poczatekObrotu.odczyt(teraz, widoczna ? x : -1, y);
            if ((stan != BLOKADA || odAkcji >= PRZERWA) && (obrot(g) || obrot(lukDloni))) {
                Gesture kierunek = obrot(g) ? g : lukDloni;
                wybierz(kierunek, teraz);
                sledz(teraz, x, y);
                decyzja = obrot(g) ? "start z czujnika" : "start z luku";
                return kierunek;
            }
        } else {
            poczatekObrotu.reset();
        }
        if (stan == BLOKADA) {
            if (g != GES_NONE) ostatniRuch = teraz;
            decyzja = "koniec poprzedniego ruchu";
            return GES_NONE;
        }

        // Zasilanie zmienia tylko jednoznaczny gest pionowy. Jeżeli po nim
        // pojawi się inny gest, anuluj włączanie lub wyłączanie lampy.
        if (stan == OCZEKIWANIE && zasilanie(oczekujacy) && g != GES_NONE && g != oczekujacy) {
            stan = GOTOWY;
        }
        if (g == GES_WAVE) g = GES_NONE;

        // Po przesunięciu ręki w bok jej opuszczenie nie gasi lampy.
        if (zasilanie(g) && ostatni != GES_NONE && odAkcji < OCHRONA_ZASILANIA) {
            decyzja = "ochrona zasilania";
        } else if ((!wlaczony && g != GES_UP) || (wlaczony && g == GES_UP)) {
            decyzja = "bez zmiany zasilania";
        } else if (glebia) {
            return wybierz(g, teraz);
        } else if (g != GES_NONE && stan == GOTOWY) {
            oczekujacy = g;
            poczatek = teraz;
            stan = OCZEKIWANIE;
            decyzja = "czekam na koniec ruchu";
        } else {
            decyzja = "pomijam";
        }

        if (stan == OCZEKIWANIE) {
            unsigned long czas = teraz - poczatek;
            // Daj dłoni czas na dokończenie wolnego łuku.
            unsigned long limit = poczatekObrotu.zapowiadaLuk() ? 1100 : CZAS_NA_GLEBIE;
            if (czas >= limit ||
                (czas >= SZYBKI_RUCH && brakDloni && teraz - poczatekBraku >= KONIEC_RUCHU)) {
                Gesture wynik = wybierz(oczekujacy, teraz);
                if (g != GES_NONE && g != wynik) decyzja = "zachowano pierwszy kierunek";
                return wynik;
            }
        }
        return GES_NONE;
    }
};
