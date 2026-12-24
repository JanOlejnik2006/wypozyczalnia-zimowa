// Wypozyczalnia – współpraca z innymi oddziałami: zwrot sprzętu wypożyczonego gdzie indziej,
// zamówienia i przyjęcie zmian z serwera. Sama nie łączy się z siecią – dane dostaje od SiecOddzialow,
// a swoje zmiany dopisuje do KolejkaSync.

#include "logika/wypozyczalnia.h"

#include <algorithm>

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>

#include "dane/kolejka_sync.h"
#include "dane/repozytorium.h"
#include "logika/obce_wypozyczenie.h"
#include "logika/zegar.h"

// ------------------------------------------------------------------ zwrot w innym oddziale

Wypozyczalnia::WynikZwrotu Wypozyczalnia::kosztZwrotuObcego(const ObceWypozyczenie& obce, const QString& uid,
                                                            bool uszkodzony) const
{
    const Sprzet* sztuka = obce.sprzet(uid);
    if (!sztuka) {
        return {};
    }
    WynikZwrotu wy = policzKary(obce.wypozyczenie(), *sztuka,
                                uszkodzony ? StanSprzetu::Uszkodzony : StanSprzetu::Dostepny);
    if (obce.wypozyczenie().oddzial() != m_oddzial) {
        wy.doplataOddzial = m_cennik.oplaty().zwrotWInnymOddziale;
        wy.kara += wy.doplataOddzial;
    }
    return wy;
}

bool Wypozyczalnia::zwrocObce(ObceWypozyczenie& obce, const QString& uid, bool uszkodzony, WynikZwrotu* wynik,
                              QString* blad)
{
    const QString u = uid.trimmed().toUpper();
    const Sprzet* zSerwera = obce.sprzet(u);
    const Wypozyczenie::Pozycja* pozycja = obce.wypozyczenie().pozycja(u);
    if (!m_kolejka) {
        if (blad) *blad = "zwrot z innego oddziału wymaga synchronizacji z serwerem";
        return false;
    }
    if (!zSerwera || !pozycja || pozycja->zwrocona()) {
        if (blad) *blad = "tej sztuki nie ma w wypożyczeniu " + obce.wypozyczenie().id() + " albo jest już oddana";
        return false;
    }

    WynikZwrotu wy = kosztZwrotuObcego(obce, u, uszkodzony);

    // Sztuka zostaje w tym oddziale: nowa na liście albo znana (np. nasza, wypożyczona gdzie indziej)
    Sprzet* sztuka = sprzetDoZmiany(u);
    const bool nowa = !sztuka;
    if (nowa) {
        std::unique_ptr<Sprzet> kopia = Sprzet::utworz(zSerwera->typ(), u, zSerwera->nazwa());
        if (!kopia || !kopia->ustawCechy(zSerwera->cechyTekst()) || !m_cennik.zawiera(kopia->typ())) {
            if (blad) *blad = "nie można dodać sprzętu " + u;
            return false;
        }
        kopia->ustawOddzial(zSerwera->oddzial());
        m_sprzet.push_back(std::move(kopia));
        sztuka = m_sprzet.back().get();
    }
    const StanSprzetu poprzedniStan = sztuka->stan();
    const QString poprzedniaLokalizacja = sztuka->lokalizacja();
    sztuka->ustawStan(uszkodzony ? StanSprzetu::Uszkodzony : StanSprzetu::Dostepny);
    sztuka->ustawLokalizacje(m_oddzial);
    if (!m_repozytorium.zapiszSprzet(m_sprzet, blad)) {
        if (nowa) {
            m_sprzet.pop_back();
        } else {
            sztuka->ustawStan(poprzedniStan);
            sztuka->ustawLokalizacje(poprzedniaLokalizacja);
        }
        return false;
    }

    obce.zwroc(u, m_zegar.dzis(), wy.kara, m_pracownik);
    if (!obce.wypozyczenie().otwarte()) {
        wy.wszystkoZwrocone = true;
        wy.rozliczenie = obce.wypozyczenie().kaucja() - obce.wypozyczenie().sumaKar();
    }

    QJsonObject dane;
    dane["sprzet"] = QJsonArray{KolejkaSync::wierszSprzetu(*sztuka)};
    dane["wypozyczenie"] = obce.wierszWypozyczenia();
    dane["pozycje"] = QJsonArray{KolejkaSync::wierszPozycji(obce.wypozyczenie(), u, m_oddzial)};
    zglosDane("zwrot", u, dane);
    if (wynik) *wynik = wy;
    return true;
}

// ------------------------------------------------------------------ zmiany z serwera

bool Wypozyczalnia::zastosujZSerwera(const QJsonArray& sprzet, const QJsonArray& zwroty, QStringList* opisy,
                                     QString* blad)
{
    const std::vector<Wypozyczenie> poprzednieWypozyczenia = m_wypozyczenia;
    const std::size_t poprzednioSztuk = m_sprzet.size();
    QMap<QString, std::pair<StanSprzetu, QString>> poprzednie;   // UID → stan i lokalizacja przed zmianą
    QStringList zmiany;
    std::vector<QString> doZamkniecia;   // wypożyczenia, które serwer ma jeszcze za otwarte

    // 1. Nasze wypożyczenia, z których coś oddano w innym oddziale
    for (const QJsonValue& z : zwroty) {
        const QString uid = z["uid"].toString();
        Wypozyczenie* w = const_cast<Wypozyczenie*>(znajdzWypozyczenie(z["wypozyczenie_id"].toString()));
        Wypozyczenie::Pozycja* pozycja = w ? w->pozycja(uid) : nullptr;
        const QDateTime kiedy = QDateTime::fromString(z["data_zwrotu"].toString(), Qt::ISODateWithMs);
        if (!pozycja || pozycja->zwrocona() || !kiedy.isValid()) {
            continue;
        }
        const QString gdzie = z["oddzial_zwrotu"].toString();
        pozycja->zwroc(kiedy.toUTC().date(), z["kara"].toDouble(), gdzie);
        const Sprzet* sztuka = znajdzSprzet(uid);
        zmiany << (sztuka ? sztuka->nazwa() : uid) + " – oddane w oddziale " + gdzie;
        if (w->wszystkoZwrocone()) {
            w->zamknij();
            if (z["wypozyczenia"]["status"].toString() != statusNaTekst(StatusWypozyczenia::Zamkniete)) {
                doZamkniecia.push_back(w->id());
            }
        }
    }

    // 2. Sprzęt: nowy u nas albo zmieniony przez inny oddział
    for (const QJsonValue& s : sprzet) {
        std::unique_ptr<Sprzet> zSerwera = KolejkaSync::sprzetZWiersza(s.toObject());
        if (!zSerwera || !m_cennik.zawiera(zSerwera->typ())) {
            continue;
        }
        Sprzet* nasza = sprzetDoZmiany(zSerwera->uid());
        if (!nasza) {
            zmiany << zSerwera->nazwa() + " – nowy na liście (" + stanDoWyswietlenia(zSerwera->stan()) + ")";
            m_sprzet.push_back(std::move(zSerwera));
            continue;
        }
        // Sprzęt, który jest u nas, zmieniamy tylko my; wypożyczony u nas – też
        const bool uNas = nasza->lokalizacja() == m_oddzial && zSerwera->lokalizacja() == m_oddzial;
        const bool bezZmian = nasza->lokalizacja() == zSerwera->lokalizacja() && nasza->stan() == zSerwera->stan();
        if (uNas || bezZmian || wypozyczenieSprzetu(nasza->uid())) {
            continue;
        }
        poprzednie.insert(nasza->uid(), {nasza->stan(), nasza->lokalizacja()});
        nasza->ustawStan(zSerwera->stan());
        nasza->ustawLokalizacje(zSerwera->lokalizacja());
        zmiany << nasza->nazwa() + " – " + nasza->lokalizacja() + ", " + stanDoWyswietlenia(nasza->stan());
    }

    if (zmiany.isEmpty()) {
        return true;
    }
    if (!zapiszWszystko(blad)) {
        m_wypozyczenia = poprzednieWypozyczenia;
        m_sprzet.resize(poprzednioSztuk);
        for (auto p = poprzednie.cbegin(); p != poprzednie.cend(); ++p) {
            Sprzet* sztuka = sprzetDoZmiany(p.key());
            sztuka->ustawStan(p.value().first);
            sztuka->ustawLokalizacje(p.value().second);
        }
        zapiszWszystko(nullptr);
        return false;
    }
    // Ostatnią sztukę oddano gdzie indziej równocześnie z naszym zwrotem – status domyka nasz oddział
    for (const QString& id : doZamkniecia) {
        zglos("zwrot", QString(), {}, znajdzWypozyczenie(id));
    }
    if (opisy) *opisy = zmiany;
    return true;
}

void Wypozyczalnia::ustawNumerZSerwera(int najwyzszy)
{
    m_numerZSerwera = std::max(m_numerZSerwera, najwyzszy);
}

// ------------------------------------------------------------------ zamówienia między oddziałami

bool Wypozyczalnia::zamow(const Sprzet& sztuka, QString* idNowego, QString* blad)
{
    if (!m_kolejka) {
        if (blad) *blad = "zamawianie wymaga synchronizacji z serwerem";
        return false;
    }
    if (sztuka.lokalizacja() == m_oddzial) {
        if (blad) *blad = sztuka.nazwa() + " jest już w tym oddziale";
        return false;
    }
    if (!sztuka.dostepny()) {
        if (blad) *blad = sztuka.nazwa() + ": " + stanDoWyswietlenia(sztuka.stan());
        return false;
    }
    // Czas w milisekundach – unikalny bez pytania serwera
    const QString id = QString("%1-Z-%2").arg(m_oddzial).arg(QDateTime::currentMSecsSinceEpoch());
    const Zamowienie nowe(id, sztuka.uid(), sztuka.lokalizacja(), m_oddzial, m_cennik.oplaty().zamowienie);
    // Sprzęt jest już na serwerze i zmienia go tylko oddział, w którym leży
    zglosDane("zamowienie", sztuka.uid(), {{"zamowienie", nowe.wiersz()}});
    if (idNowego) *idNowego = id;
    return true;
}

bool Wypozyczalnia::anulujZamowienie(Zamowienie zamowienie, QString* blad)
{
    if (!m_kolejka || zamowienie.status() != StatusZamowienia::Nowe) {
        if (blad) *blad = "anulować można tylko nowe zamówienie";
        return false;
    }
    zamowienie.ustawStatus(StatusZamowienia::Anulowane);
    zglosDane("zamowienie", zamowienie.uid(), {{"zamowienie", zamowienie.wiersz()}});
    return true;
}

bool Wypozyczalnia::wyslijZamowienie(Zamowienie zamowienie, QString* blad)
{
    if (!m_kolejka || zamowienie.status() != StatusZamowienia::Nowe || zamowienie.zOddzialu() != m_oddzial) {
        if (blad) *blad = "wysłać można tylko nowe zamówienie na sprzęt z tego oddziału";
        return false;
    }
    if (!sprzetDoWypozyczenia(zamowienie.uid(), blad)) {   // w międzyczasie wypożyczony, uszkodzony…
        return false;
    }
    if (!przeniesSprzet(zamowienie.uid(), StanSprzetu::WTransporcie, zamowienie.doOddzialu(), blad)) {
        return false;
    }
    zamowienie.ustawStatus(StatusZamowienia::Wyslane);
    zglosDane("wyslanie", zamowienie.uid(),
              {{"sprzet", QJsonArray{KolejkaSync::wierszSprzetu(*znajdzSprzet(zamowienie.uid()))}},
               {"zamowienie", zamowienie.wiersz()}});
    return true;
}

bool Wypozyczalnia::przyjmijDostawe(Zamowienie zamowienie, QString* blad)
{
    if (!m_kolejka || zamowienie.status() != StatusZamowienia::Wyslane || zamowienie.doOddzialu() != m_oddzial) {
        if (blad) *blad = "przyjąć można tylko wysłane zamówienie do tego oddziału";
        return false;
    }
    const Sprzet* nasza = znajdzSprzet(zamowienie.uid());
    if (!nasza) {
        // Zmiany z serwera jeszcze nie przyszły – sprzęt z zamówienia
        std::unique_ptr<Sprzet> zSerwera = KolejkaSync::sprzetZWiersza(zamowienie.sprzet());
        if (!zSerwera || !m_cennik.zawiera(zSerwera->typ())) {
            if (blad) *blad = "nieznany sprzęt " + zamowienie.uid();
            return false;
        }
        m_sprzet.push_back(std::move(zSerwera));
        if (!przeniesSprzet(zamowienie.uid(), StanSprzetu::Dostepny, m_oddzial, blad)) {
            m_sprzet.pop_back();
            return false;
        }
    } else if (nasza->lokalizacja() != m_oddzial || nasza->stan() == StanSprzetu::WTransporcie) {
        if (!przeniesSprzet(zamowienie.uid(), StanSprzetu::Dostepny, m_oddzial, blad)) {
            return false;
        }
    }   // inaczej ktoś już ręcznie zmienił stan sztuki po dostawie – zostaje, zamyka się tylko zamówienie

    zamowienie.ustawStatus(StatusZamowienia::Dostarczone);
    zglosDane("dostawa", zamowienie.uid(),
              {{"sprzet", QJsonArray{KolejkaSync::wierszSprzetu(*znajdzSprzet(zamowienie.uid()))}},
               {"zamowienie", zamowienie.wiersz()}});
    return true;
}

bool Wypozyczalnia::przeniesSprzet(const QString& uid, StanSprzetu stan, const QString& lokalizacja, QString* blad)
{
    Sprzet* sztuka = sprzetDoZmiany(uid);
    const StanSprzetu poprzedniStan = sztuka->stan();
    const QString poprzedniaLokalizacja = sztuka->lokalizacja();
    sztuka->ustawStan(stan);
    sztuka->ustawLokalizacje(lokalizacja);
    if (!m_repozytorium.zapiszSprzet(m_sprzet, blad)) {
        sztuka->ustawStan(poprzedniStan);
        sztuka->ustawLokalizacje(poprzedniaLokalizacja);
        return false;
    }
    return true;
}
