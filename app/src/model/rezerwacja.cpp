#include "model/rezerwacja.h"

#include <QMap>
#include <QStringList>

#include "model/sprzet.h"

namespace {

// Rodzaj → nazwa jednej sztuki
const QMap<QString, QString>& nazwyRodzajow()
{
    static const QMap<QString, QString> nazwy{
        {"narty", "Narty"}, {"snowboard", "Snowboard"}, {"buty-narciarskie", "Buty narciarskie"},
        {"buty-snowboardowe", "Buty snowboardowe"}, {"kask", "Kask"}, {"kijki", "Kijki"},
    };
    return nazwy;
}

const QStringList& nazwyStatusow()
{
    static const QStringList nazwy{"nowa", "odebrana", "anulowana", "nieodebrana"};   // kolejność jak w StatusRezerwacji
    return nazwy;
}

}  // namespace

QString statusRezerwacjiNaTekst(StatusRezerwacji status)
{
    return nazwyStatusow().at(int(status));
}

bool statusRezerwacjiZTekstu(const QString& tekst, StatusRezerwacji& status)
{
    const qsizetype numer = nazwyStatusow().indexOf(tekst);
    if (numer < 0) return false;
    status = StatusRezerwacji(numer);
    return true;
}

// ------------------------------------------------------------------ pozycja

QString Rezerwacja::Pozycja::typ() const
{
    return rodzaj.section('-', 0, 0);   // "buty-narciarskie" → "buty"
}

QString Rezerwacja::Pozycja::opis() const
{
    const bool wCentymetrach = rodzaj == "narty" || rodzaj == "snowboard" || rodzaj == "kijki";
    return nazwyRodzajow().value(rodzaj, rodzaj) + ' ' + rozmiar + (wCentymetrach ? " cm" : "");
}

bool Rezerwacja::Pozycja::pasuje(const Sprzet& sztuka) const
{
    return pozycjaSprzetu(sztuka) == *this;
}

QString Rezerwacja::rodzaj(const QString& typ, const QString& nazwa)
{
    if (typ != "buty") return typ;
    return nazwa.contains("snowboard", Qt::CaseInsensitive) ? "buty-snowboardowe" : "buty-narciarskie";
}

Rezerwacja::Pozycja Rezerwacja::pozycjaSprzetu(const Sprzet& sztuka)
{
    // Cechy zapisane jak w pliku, np. "dlugosc=170,din=8" albo "rozmiar=42"
    QMap<QString, QString> cechy;
    const QStringList czesci = sztuka.cechyTekst().split(',', Qt::SkipEmptyParts);
    for (const QString& cecha : czesci) {
        cechy.insert(cecha.section('=', 0, 0).trimmed(), cecha.section('=', 1).trimmed());
    }
    return {rodzaj(sztuka.typ(), sztuka.nazwa()), cechy.value("rozmiar", cechy.value("dlugosc"))};
}

bool Rezerwacja::znanyRodzaj(const QString& rodzaj)
{
    return nazwyRodzajow().contains(rodzaj);
}

// ------------------------------------------------------------------ wiersz z bazy

QJsonArray Rezerwacja::pozycjeNaJson(const QList<Pozycja>& pozycje)
{
    QJsonArray wynik;
    for (const Pozycja& pozycja : pozycje) {
        wynik.append(QJsonObject{{"rodzaj", pozycja.rodzaj}, {"rozmiar", pozycja.rozmiar}});
    }
    return wynik;
}

bool Rezerwacja::pozycjeZJson(const QJsonValue& wartosc, QList<Pozycja>& pozycje)
{
    pozycje.clear();
    const QJsonArray lista = wartosc.toArray();
    for (const QJsonValue& element : lista) {
        const Pozycja pozycja{element["rodzaj"].toString(), element["rozmiar"].toString()};
        if (!znanyRodzaj(pozycja.rodzaj) || pozycja.rozmiar.isEmpty()) return false;
        pozycje.append(pozycja);
    }
    return !pozycje.isEmpty();
}

bool Rezerwacja::zJson(const QJsonObject& wiersz, Rezerwacja& wynik)
{
    Rezerwacja r;
    r.m_id = wiersz["id"].toString();
    r.m_oddzial = wiersz["oddzial"].toString();
    r.m_od = QDate::fromString(wiersz["data_od"].toString(), Qt::ISODate);
    r.m_do = QDate::fromString(wiersz["data_do"].toString(), Qt::ISODate);
    r.m_taryfa = wiersz["taryfa"].toString();
    r.m_cena = wiersz["cena"].toDouble();
    r.m_kaucja = wiersz["kaucja"].toDouble();
    r.m_godzina = QTime::fromString(wiersz["godzina"].toString().left(5), "HH:mm");   // w bazie "10:30:00"
    const QJsonObject konto = wiersz["konta"].toObject();
    r.m_klient = konto.isEmpty() ? Klient(QString(), wiersz["klient_imie"].toString(), wiersz["klient_nazwisko"].toString(),
                                          wiersz["klient_telefon"].toString())
                                 : Klient(QString(), konto["imie"].toString(), konto["nazwisko"].toString(), konto["telefon"].toString());
    r.m_klient.ustawKonto(wiersz["konto"].toString());
    if (r.m_id.isEmpty() || !r.m_od.isValid() || r.m_do <= r.m_od || !pozycjeZJson(wiersz["pozycje"], r.m_pozycje)
        || !statusRezerwacjiZTekstu(wiersz["status"].toString(), r.m_status)) {
        return false;
    }
    wynik = r;
    return true;
}

QList<Rezerwacja::Pozycja> Rezerwacja::brakujace(const std::vector<const Sprzet*>& sztuki) const
{
    QList<Pozycja> braki = m_pozycje;
    for (const Sprzet* sztuka : sztuki) braki.removeOne(pozycjaSprzetu(*sztuka));
    return braki;
}

QString Rezerwacja::opisSprzetu() const
{
    QStringList opisy;
    for (const Pozycja& pozycja : m_pozycje) opisy << pozycja.opis();
    return opisy.join(", ");
}
