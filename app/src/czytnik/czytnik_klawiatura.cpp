#include "czytnik/czytnik_klawiatura.h"

CzytnikKlawiatura::CzytnikKlawiatura(QObject* rodzic) : Czytnik(rodzic) {}

QString CzytnikKlawiatura::nazwa() const
{
    return "Klawiatura";
}

bool CzytnikKlawiatura::uruchom(QString* /*blad*/)
{
    m_uruchomiony = true;
    emit stanZmieniony("gotowy (UID wpisywany ręcznie)");
    return true;
}

void CzytnikKlawiatura::zatrzymaj()
{
    if (!m_uruchomiony) {
        return;
    }
    m_uruchomiony = false;
    emit stanZmieniony("zatrzymany");
}

bool CzytnikKlawiatura::gotowy() const
{
    return m_uruchomiony;
}

bool CzytnikKlawiatura::wprowadz(const QString& tekst)
{
    if (!m_uruchomiony) {
        emit stanZmieniony("czytnik nie jest uruchomiony");
        return false;
    }
    QString uid = normalizujUid(tekst);
    if (!poprawnyUid(uid)) {
        emit stanZmieniony("niepoprawny UID: „" + tekst.trimmed() + "” (8–20 znaków 0–9, A–F)");
        return false;
    }
    emit tagOdczytany(uid);
    return true;
}
