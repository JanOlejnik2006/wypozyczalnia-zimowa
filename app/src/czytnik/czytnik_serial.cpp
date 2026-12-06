#include "czytnik/czytnik_serial.h"

CzytnikSerial::CzytnikSerial(const QString& ustawieniePortu, QObject* rodzic)
    : Czytnik(rodzic), m_ustawieniePortu(ustawieniePortu)
{
    connect(&m_polaczenie, &PolaczenieCzytnika::tagOdczytany, this, [this](const QString& uid) {
        emit tagOdczytany(normalizujUid(uid));
    });
    connect(&m_polaczenie, &PolaczenieCzytnika::gotowyDoPracy, this, [this]() {
        emit stanZmieniony("gotowy (" + m_polaczenie.nazwaPortu() + ")");
    });
    connect(&m_polaczenie, &PolaczenieCzytnika::bladCzytnika, this, [this](const QString& opis) {
        emit stanZmieniony("błąd: " + opis);
    });
    connect(&m_polaczenie, &PolaczenieCzytnika::rozlaczono, this, [this]() {
        emit stanZmieniony("rozłączony");
    });
}

QString CzytnikSerial::nazwa() const
{
    return "Czytnik NFC (USB)";
}

bool CzytnikSerial::uruchom(QString* blad)
{
    const QString port = PolaczenieCzytnika::znajdzPort(m_ustawieniePortu);
    if (port.isEmpty()) {
        QString opis = (m_ustawieniePortu.isEmpty() || m_ustawieniePortu == "auto")
                           ? "nie znaleziono czytnika (USB 303A:1001) – czy jest podłączony?"
                           : "nie ma portu " + m_ustawieniePortu + " (port_czytnika w config.txt)";
        if (blad) *blad = opis;
        emit stanZmieniony("brak czytnika");
        return false;
    }

    QString bladPortu;
    if (!m_polaczenie.polacz(port, &bladPortu)) {
        if (blad) *blad = "nie udało się otworzyć " + port + ": " + bladPortu;
        emit stanZmieniony("brak czytnika");
        return false;
    }
    // Otwarcie portu restartuje ESP – gotowy dopiero po READY (sygnał gotowyDoPracy)
    emit stanZmieniony("łączenie (" + port + ")…");
    return true;
}

void CzytnikSerial::zatrzymaj()
{
    m_polaczenie.rozlacz();
}

bool CzytnikSerial::gotowy() const
{
    return m_polaczenie.gotowy();
}
