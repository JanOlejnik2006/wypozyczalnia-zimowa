#include "gui/kierunek_skanu.h"

#include "logika/wypozyczalnia.h"

OknoGlowne::Ekran ekranDlaSkanu(const Wypozyczalnia& wypozyczalnia, const QString& uid,
                                OknoGlowne::Ekran otwarty, bool pusty)
{
    using Ekran = OknoGlowne::Ekran;
    const Sprzet* sztuka = wypozyczalnia.znajdzSprzet(uid);
    const bool wypozyczony = wypozyczalnia.wypozyczenieSprzetu(uid) != nullptr;
    const bool wolny = sztuka && wypozyczalnia.sprzetDoWypozyczenia(uid);

    switch (otwarty) {
    case Ekran::Sprzet:
    case Ekran::Oddzialy:
        return otwarty;
    case Ekran::Wypozyczenie:
        return pusty && wypozyczony ? Ekran::Zwrot : otwarty;
    case Ekran::Zwrot:
        return pusty && wolny ? Ekran::Wypozyczenie : otwarty;
    default:
        break;
    }
    if (wypozyczony || !sztuka) return Ekran::Zwrot;
    return wolny ? Ekran::Wypozyczenie : Ekran::Sprzet;
}
