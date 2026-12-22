#include "logika/obce_wypozyczenie.h"

#include <QJsonArray>

#include "dane/kolejka_sync.h"

namespace {

// Wypożyczenia na dni są na serwerze zapisane jako północ UTC – wtedy liczy się sama data
QDate dzien(const QDateTime& chwila)
{
    const QDateTime utc = chwila.toUTC();
    return utc.time() == QTime(0, 0) ? utc.date() : chwila.toLocalTime().date();
}

}  // namespace

std::unique_ptr<ObceWypozyczenie> ObceWypozyczenie::zJson(const QJsonObject& wiersz, QString* blad)
{
    const QString id = wiersz["id"].toString();
    const QDateTime od = QDateTime::fromString(wiersz["data_od"].toString(), Qt::ISODateWithMs);
    const QDateTime doChwili = QDateTime::fromString(wiersz["data_do"].toString(), Qt::ISODateWithMs);
    const QJsonArray pozycje = wiersz["pozycje_wypozyczenia"].toArray();
    if (id.isEmpty() || !od.isValid() || !doChwili.isValid() || pozycje.isEmpty()) {
        if (blad) *blad = "niepełne dane wypożyczenia z serwera";
        return nullptr;
    }

    auto wynik = std::make_unique<ObceWypozyczenie>();
    wynik->m_wypozyczenie = Wypozyczenie(id, QString(), wiersz["oddzial"].toString(), dzien(od), dzien(doChwili),
                                         wiersz["kaucja"].toDouble());
    // Taryfy serwer nie przechowuje, ale godzinową widać po godzinach (najwyżej doba, nie od północy)
    const qint64 sekund = od.secsTo(doChwili);
    if (od.toUTC().time() != QTime(0, 0) && sekund > 0 && sekund <= 24 * 3600 && sekund % 3600 == 0) {
        wynik->m_wypozyczenie.ustawTaryfe("godzinowa");
        wynik->m_wypozyczenie.ustawGodziny(od.toLocalTime().time(), static_cast<int>(sekund / 3600));
    }

    for (const QJsonValue& p : pozycje) {
        std::unique_ptr<Sprzet> sztuka = KolejkaSync::sprzetZWiersza(p["sprzet"].toObject());
        if (!sztuka) {
            if (blad) *blad = "nieznany rodzaj sprzętu " + p["uid"].toString() + " w danych z serwera";
            return nullptr;
        }
        Wypozyczenie::Pozycja pozycja(sztuka->uid(), p["cena"].toDouble());
        if (p["data_zwrotu"].isString()) {
            pozycja.zwroc(dzien(QDateTime::fromString(p["data_zwrotu"].toString(), Qt::ISODateWithMs)),
                          p["kara"].toDouble(), p["oddzial_zwrotu"].toString());
        }
        wynik->m_wypozyczenie.dodajPozycje(pozycja);
        wynik->m_sprzet.push_back(std::move(sztuka));
    }

    wynik->m_klient = (wiersz["klient_imie"].toString() + " " + wiersz["klient_nazwisko"].toString()).trimmed();
    if (!wiersz["klient_telefon"].toString().isEmpty()) {
        wynik->m_klient += ", tel. " + wiersz["klient_telefon"].toString();
    }
    wynik->m_wiersz = wiersz;
    wynik->m_wiersz.remove("pozycje_wypozyczenia");
    wynik->m_wiersz.remove("zmieniono");   // ustawia serwer
    return wynik;
}

const Wypozyczenie& ObceWypozyczenie::wypozyczenie() const
{
    return m_wypozyczenie;
}

QString ObceWypozyczenie::klient() const
{
    return m_klient;
}

const Sprzet* ObceWypozyczenie::sprzet(const QString& uid) const
{
    for (const std::unique_ptr<Sprzet>& sztuka : m_sprzet) {
        if (sztuka->uid() == uid) return sztuka.get();
    }
    return nullptr;
}

void ObceWypozyczenie::zwroc(const QString& uid, const QDate& data, double kara, const QString& pracownik)
{
    if (Wypozyczenie::Pozycja* pozycja = m_wypozyczenie.pozycja(uid)) {
        pozycja->zwroc(data, kara, pracownik);
    }
    if (m_wypozyczenie.wszystkoZwrocone()) {
        m_wypozyczenie.zamknij();
    }
}

QJsonObject ObceWypozyczenie::wierszWypozyczenia() const
{
    QJsonObject wiersz = m_wiersz;
    wiersz["status"] = statusNaTekst(m_wypozyczenie.status());
    return wiersz;
}
