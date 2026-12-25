#include "dane/kolejka_sync.h"

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QTextStream>

#include "model/klient.h"
#include "model/sprzet.h"
#include "model/wypozyczenie.h"

KolejkaSync::KolejkaSync(const QString& plik, const QString& oddzial, QObject* rodzic)
    : QObject(rodzic)
    , m_plik(plik)
    , m_oddzial(oddzial.trimmed().toUpper())
{
}

bool KolejkaSync::wczytaj(QString* blad)
{
    std::vector<Operacja> wczytane;

    QFile wejscie(m_plik);
    if (wejscie.exists()) {
        if (!wejscie.open(QIODevice::ReadOnly | QIODevice::Text)) {
            if (blad) *blad = "nie można otworzyć " + m_plik + ": " + wejscie.errorString();
            return false;
        }
        QTextStream strumien(&wejscie);
        int numerLinii = 0;
        while (!strumien.atEnd()) {
            const QString linia = strumien.readLine().trimmed();
            ++numerLinii;
            if (linia.isEmpty() || linia.startsWith('#')) {
                continue;
            }
            // Cztery pierwsze pola do ';', reszta linii to JSON (może zawierać ';')
            const QStringList pola = linia.split(';');
            Operacja op;
            QJsonParseError bladJson;
            if (pola.size() >= 5) {
                op.id = pola[0];
                op.typ = pola[1];
                op.uid = pola[2];
                op.czas = QDateTime::fromString(pola[3], Qt::ISODate);
                QString dane = pola.mid(4).join(';');
                if (Szyfr::zaszyfrowane(dane)) {
                    const std::optional<QString> tekst = m_szyfr ? m_szyfr->odszyfruj(dane) : std::nullopt;
                    if (!tekst) {
                        if (blad) *blad = QString("%1, linia %2: nie można odszyfrować").arg(QFileInfo(m_plik).fileName()).arg(numerLinii);
                        return false;
                    }
                    dane = *tekst;
                }
                op.dane = QJsonDocument::fromJson(dane.toUtf8(), &bladJson).object();
            }
            if (pola.size() < 5 || op.id.isEmpty() || !op.czas.isValid() || bladJson.error != QJsonParseError::NoError) {
                if (blad) *blad = QString("%1, linia %2: uszkodzona operacja").arg(QFileInfo(m_plik).fileName()).arg(numerLinii);
                return false;
            }
            wczytane.push_back(op);
        }
    }

    m_operacje = std::move(wczytane);
    emit zmieniono();
    return true;
}

bool KolejkaSync::dodaj(const QString& typ, const QString& uid, const QDateTime& czas, const QJsonObject& dane,
                        QString* blad)
{
    m_operacje.push_back({noweId(), typ, uid, czas, dane});
    if (!zapisz(blad)) {
        m_operacje.pop_back();
        return false;
    }
    emit zmieniono();
    return true;
}

bool KolejkaSync::usunPierwsza(QString* blad)
{
    if (m_operacje.empty()) {
        return true;
    }
    const Operacja pierwsza = m_operacje.front();
    m_operacje.erase(m_operacje.begin());
    if (!zapisz(blad)) {
        m_operacje.insert(m_operacje.begin(), pierwsza);
        return false;
    }
    emit zmieniono();
    return true;
}

const std::vector<KolejkaSync::Operacja>& KolejkaSync::operacje() const
{
    return m_operacje;
}

bool KolejkaSync::pusta() const
{
    return m_operacje.empty();
}

int KolejkaSync::rozmiar() const
{
    return static_cast<int>(m_operacje.size());
}

QString KolejkaSync::oddzial() const
{
    return m_oddzial;
}

bool KolejkaSync::zapisz(QString* blad) const
{
    QDir().mkpath(QFileInfo(m_plik).absolutePath());
    QSaveFile wyjscie(m_plik);
    if (!wyjscie.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (blad) *blad = "nie można zapisać " + m_plik + ": " + wyjscie.errorString();
        return false;
    }
    QTextStream strumien(&wyjscie);
    strumien << "# Operacje czekające na wysłanie na serwer: id;typ;uid;czas;dane\n";
    for (const Operacja& op : m_operacje) {
        const QString dane = QString::fromUtf8(QJsonDocument(op.dane).toJson(QJsonDocument::Compact));
        strumien << op.id << ';' << op.typ << ';' << op.uid << ';' << op.czas.toString(Qt::ISODate) << ';'
                 << (m_szyfr ? m_szyfr->zaszyfruj(dane) : dane) << '\n';
    }
    strumien.flush();
    if (!wyjscie.commit()) {
        if (blad) *blad = "nie można zapisać " + m_plik + ": " + wyjscie.errorString();
        return false;
    }
    return true;
}

QString KolejkaSync::noweId()
{
    // Czas w milisekundach – unikalny także po ponownym uruchomieniu programu
    qint64 numer = QDateTime::currentMSecsSinceEpoch();
    for (const Operacja& op : m_operacje) {
        numer = std::max(numer, op.id.section('-', -1).toLongLong() + 1);
    }
    numer = std::max(numer, m_ostatniNumer + 1);
    m_ostatniNumer = numer;
    return QString("%1-OP-%2").arg(m_oddzial).arg(numer);
}

// ------------------------------------------------------------------ wiersze tabel serwera

QJsonObject KolejkaSync::cechyJson(const QString& cechyTekst)
{
    QJsonObject wynik;
    for (const QString& para : cechyTekst.split(',', Qt::SkipEmptyParts)) {
        const QString klucz = para.section('=', 0, 0).trimmed();
        const QString wartosc = para.section('=', 1).trimmed();
        if (klucz.isEmpty()) {
            continue;
        }
        bool liczba = false;
        const int calkowita = wartosc.toInt(&liczba);
        if (liczba) {
            wynik.insert(klucz, calkowita);
        } else {
            wynik.insert(klucz, wartosc);
        }
    }
    return wynik;
}

QJsonObject KolejkaSync::wierszSprzetu(const Sprzet& sprzet)
{
    return {
        {"uid", sprzet.uid()},
        {"typ", sprzet.typ()},
        {"nazwa", sprzet.nazwa()},
        {"cechy", cechyJson(sprzet.cechyTekst())},
        {"oddzial_macierzysty", sprzet.oddzial()},
        {"lokalizacja", sprzet.lokalizacja()},
        {"stan", stanNaTekst(sprzet.stan())},
    };
}

std::unique_ptr<Sprzet> KolejkaSync::sprzetZWiersza(const QJsonObject& wiersz)
{
    QStringList cechy;
    const QJsonObject cechyWiersza = wiersz["cechy"].toObject();
    for (auto c = cechyWiersza.begin(); c != cechyWiersza.end(); ++c) {
        cechy << c.key() + "=" + c.value().toVariant().toString();
    }
    StanSprzetu stan = StanSprzetu::Dostepny;
    std::unique_ptr<Sprzet> sztuka = Sprzet::utworz(wiersz["typ"].toString(), wiersz["uid"].toString(),
                                                    wiersz["nazwa"].toString());
    if (!sztuka || !sztuka->ustawCechy(cechy.join(',')) || !stanZTekstu(wiersz["stan"].toString(), stan)) {
        return nullptr;
    }
    sztuka->ustawStan(stan);
    sztuka->ustawOddzial(wiersz["oddzial_macierzysty"].toString());
    sztuka->ustawLokalizacje(wiersz["lokalizacja"].toString());
    return sztuka;
}

QJsonObject KolejkaSync::wierszWypozyczenia(const Wypozyczenie& wypozyczenie, const Klient* klient,
                                            const QString& idRezerwacji)
{
    // Na godziny z godziną i strefą czasową – serwer wymaga data_do późniejszej niż data_od
    auto chwila = [&wypozyczenie](const QDateTime& czas) {
        return wypozyczenie.godziny() > 0 ? czas.toOffsetFromUtc(czas.offsetFromUtc()).toString(Qt::ISODate)
                                          : czas.date().toString(Qt::ISODate);
    };
    QJsonObject wiersz{
        {"id", wypozyczenie.id()},
        {"oddzial", wypozyczenie.oddzial()},
        {"klient_imie", klient ? klient->imie() : QString("?")},
        {"klient_nazwisko", klient ? klient->nazwisko() : QString("?")},
        {"klient_telefon", klient ? klient->telefon() : QString("?")},
        {"data_od", chwila(wypozyczenie.poczatek())},
        {"data_do", chwila(wypozyczenie.termin())},
        {"kaucja", wypozyczenie.kaucja()},
        {"status", statusNaTekst(wypozyczenie.status())},
    };
    // Tylko gdy są – bez tego wypożyczenia działają też z bazą, która nie ma jeszcze kont
    if (klient && !klient->konto().isEmpty()) wiersz["konto"] = klient->konto();
    if (!idRezerwacji.isEmpty()) wiersz["rezerwacja"] = idRezerwacji;
    return wiersz;
}

QJsonObject KolejkaSync::wierszPozycji(const Wypozyczenie& wypozyczenie, const QString& uid,
                                       const QString& oddzialZwrotu)
{
    const Wypozyczenie::Pozycja* p = wypozyczenie.pozycja(uid);
    QJsonObject wiersz{
        {"wypozyczenie_id", wypozyczenie.id()},
        {"uid", uid},
        {"cena", p ? p->cena() : 0.0},
        {"kara", p ? p->kara() : 0.0},
        {"data_zwrotu", QJsonValue::Null},
        {"oddzial_zwrotu", QJsonValue::Null},
    };
    if (p && p->zwrocona()) {
        wiersz["data_zwrotu"] = p->dataZwrotu().toString(Qt::ISODate);
        wiersz["oddzial_zwrotu"] = oddzialZwrotu;
    }
    return wiersz;
}
