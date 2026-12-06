#include "czytnik/czytnik_serial.h"

#include <QDateTime>

namespace {

const int CO_ILE_KONTROLA_MS = 2000;
const qint64 CZAS_NA_READY_MS = 8000;
const qint64 CO_ILE_PING_MS = 5000;
const qint64 BRAK_ODPOWIEDZI_MS = 12000;
const qint64 OKNO_ROZLACZEN_MS = 60000;
const int LIMIT_ROZLACZEN = 3;
const qint64 PRZERWA_PO_ODLACZENIU_MS = 1500;
const qint64 PRZERWA_PO_BLEDZIE_MS = 10000;

qint64 teraz()
{
    return QDateTime::currentMSecsSinceEpoch();
}

}  // namespace

CzytnikSerial::CzytnikSerial(const QString& ustawieniePortu, QObject* rodzic)
    : Czytnik(rodzic), m_ustawieniePortu(ustawieniePortu.isEmpty() ? "auto" : ustawieniePortu)
{
    m_zegarKontroli.setInterval(CO_ILE_KONTROLA_MS);
    connect(&m_zegarKontroli, &QTimer::timeout, this, &CzytnikSerial::kontrola);

    connect(&m_polaczenie, &PolaczenieCzytnika::tagOdczytany, this, [this](const QString& uid) {
        emit tagOdczytany(normalizujUid(uid));
    });
    connect(&m_polaczenie, &PolaczenieCzytnika::liniaOdebrana, this, [this](const QString& linia) {
        m_ostatniaLinia = teraz();
        if (linia.startsWith("ERR:")) {
            m_bladModulu = true;
            m_ostatniBlad = linia.mid(4);
            ocenStan();
        }
    });
    connect(&m_polaczenie, &PolaczenieCzytnika::gotowyDoPracy, this, [this]() {
        m_bladModulu = false;
        m_ostatniPing = teraz();
        ocenStan();
    });
    connect(&m_polaczenie, &PolaczenieCzytnika::rozlaczono, this, [this]() {
        if (!m_uruchomiony) {
            return;   // zatrzymaj() – planowane
        }
        m_rozlaczenia.append(teraz());
        m_nastepnaProba = teraz() + PRZERWA_PO_ODLACZENIU_MS;
        ocenStan();
    });
}

QString CzytnikSerial::nazwa() const
{
    return "Czytnik NFC";
}

bool CzytnikSerial::uruchom(QString* blad)
{
    m_uruchomiony = true;
    m_rozlaczenia.clear();
    m_nastepnaProba = 0;
    m_zegarKontroli.start();

    if (m_polaczenie.polaczony()) {
        return true;
    }
    return sprobujPolaczyc(blad);
}

void CzytnikSerial::zatrzymaj()
{
    m_uruchomiony = false;
    m_zegarKontroli.stop();
    m_polaczenie.rozlacz();
    ustawStan(Stan::Zatrzymany, "zatrzymany");
}

void CzytnikSerial::polaczPonownie()
{
    zatrzymaj();
    uruchom();
}

void CzytnikSerial::kontrola()
{
    if (!m_uruchomiony) {
        return;
    }

    if (m_polaczenie.polaczony()) {
        // Urządzenie zniknęło z systemu, a port nie zgłosił błędu – traktujemy jak odłączenie
        if (PolaczenieCzytnika::znajdzPort(m_ustawieniePortu).isEmpty()) {
            m_polaczenie.rozlacz();
            return;
        }
        if (m_polaczenie.gotowy() && teraz() - m_ostatniPing >= CO_ILE_PING_MS) {
            m_polaczenie.wyslij("PING");
            m_ostatniPing = teraz();
        }
    } else if (teraz() >= m_nastepnaProba) {
        sprobujPolaczyc(nullptr);
        return;
    }
    ocenStan();
}

bool CzytnikSerial::sprobujPolaczyc(QString* blad)
{
    const QString port = PolaczenieCzytnika::znajdzPort(m_ustawieniePortu);
    if (port.isEmpty()) {
        m_bladOtwarcia = false;
        if (blad) *blad = opisBraku();
        ocenStan();
        return false;
    }

    QString bladPortu;
    if (!m_polaczenie.polacz(port, &bladPortu)) {
        m_ostatniBlad = "nie można otworzyć portu " + port + " (" + bladPortu +
                        ") – czy nie jest otwarty w innym programie?";
        m_nastepnaProba = teraz() + PRZERWA_PO_BLEDZIE_MS;
        m_bladOtwarcia = true;
        if (blad) *blad = m_ostatniBlad;
        ustawStan(Stan::Problem, m_ostatniBlad);
        return false;
    }

    m_czasPolaczenia = teraz();
    m_ostatniaLinia = m_czasPolaczenia;
    m_bladModulu = false;
    m_bladOtwarcia = false;
    m_ostatniBlad.clear();
    ocenStan();
    return true;
}

void CzytnikSerial::ocenStan()
{
    if (!m_uruchomiony) {
        ustawStan(Stan::Zatrzymany, "zatrzymany");
        return;
    }

    const int rozlaczenia = rozlaczeniaWOstatniejMinucie();
    const QString niestabilny =
        QString("czytnik ciągle się rozłącza (%1× w minutę) – sprawdź kabel i gniazdo USB").arg(rozlaczenia);

    if (!m_polaczenie.polaczony()) {
        if (rozlaczenia >= LIMIT_ROZLACZEN) {
            ustawStan(Stan::Problem, niestabilny);
        } else if (m_bladOtwarcia) {
            ustawStan(Stan::Problem, m_ostatniBlad);   // czekamy na kolejną próbę
        } else {
            ustawStan(Stan::Brak, opisBraku());
        }
        return;
    }

    const QString port = m_polaczenie.nazwaPortu();
    if (m_bladModulu) {
        ustawStan(Stan::Problem, "czytnik zgłasza błąd (" + m_ostatniBlad +
                                     ") – odłącz i podłącz USB");
    } else if (!m_polaczenie.gotowy()) {
        if (teraz() - m_czasPolaczenia > CZAS_NA_READY_MS) {
            ustawStan(Stan::Problem, "czytnik nie zgłosił gotowości – odłącz i podłącz USB "
                                     "(bez tagu na czytniku)");
        } else {
            ustawStan(Stan::Laczenie, "łączenie (" + port + ")…");
        }
    } else if (teraz() - m_ostatniaLinia > BRAK_ODPOWIEDZI_MS) {
        ustawStan(Stan::Problem, "czytnik nie odpowiada – odłącz i podłącz USB");
    } else if (rozlaczenia >= LIMIT_ROZLACZEN) {
        ustawStan(Stan::Problem, niestabilny);
    } else {
        ustawStan(Stan::Gotowy, "gotowy (" + port + ")");
    }
}

int CzytnikSerial::rozlaczeniaWOstatniejMinucie()
{
    const qint64 granica = teraz() - OKNO_ROZLACZEN_MS;
    while (!m_rozlaczenia.isEmpty() && m_rozlaczenia.first() < granica) {
        m_rozlaczenia.removeFirst();
    }
    return int(m_rozlaczenia.size());
}

QString CzytnikSerial::opisBraku() const
{
    if (m_ustawieniePortu != "auto") {
        return "nie ma portu " + m_ustawieniePortu + " (port_czytnika w config.txt)";
    }
    return "nie podłączony – podłącz czytnik do USB";
}
