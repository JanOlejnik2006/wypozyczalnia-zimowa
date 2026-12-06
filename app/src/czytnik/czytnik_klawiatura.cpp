#include "czytnik/czytnik_klawiatura.h"

CzytnikKlawiatura::CzytnikKlawiatura(QObject* rodzic) : Czytnik(rodzic) {}

QString CzytnikKlawiatura::nazwa() const
{
    return "Wpisywanie UID";
}

bool CzytnikKlawiatura::uruchom(QString* /*blad*/)
{
    ustawStan(Stan::Gotowy, "gotowy");
    return true;
}

void CzytnikKlawiatura::zatrzymaj()
{
    ustawStan(Stan::Zatrzymany, "zatrzymany");
}

bool CzytnikKlawiatura::wprowadz(const QString& tekst, QString* blad)
{
    if (!gotowy()) {
        if (blad) *blad = "wpisywanie UID nie jest włączone";
        return false;
    }
    const QString uid = normalizujUid(tekst);
    if (!poprawnyUid(uid)) {
        if (blad) *blad = "niepoprawny UID „" + tekst.trimmed() + "” – 8–20 znaków 0–9, A–F";
        return false;
    }
    emit tagOdczytany(uid);
    return true;
}
