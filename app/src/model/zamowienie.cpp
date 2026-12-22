#include "model/zamowienie.h"

QString statusNaTekst(StatusZamowienia status)
{
    switch (status) {
    case StatusZamowienia::Nowe:        return "nowe";
    case StatusZamowienia::Wyslane:     return "wyslane";
    case StatusZamowienia::Dostarczone: return "dostarczone";
    case StatusZamowienia::Anulowane:   return "anulowane";
    }
    return QString();
}

QString statusDoWyswietlenia(StatusZamowienia status)
{
    return status == StatusZamowienia::Wyslane ? QString("wysłane") : statusNaTekst(status);
}

bool statusZTekstu(const QString& tekst, StatusZamowienia& status)
{
    for (StatusZamowienia s : {StatusZamowienia::Nowe, StatusZamowienia::Wyslane, StatusZamowienia::Dostarczone,
                               StatusZamowienia::Anulowane}) {
        if (statusNaTekst(s) == tekst) {
            status = s;
            return true;
        }
    }
    return false;
}

Zamowienie::Zamowienie(const QString& id, const QString& uid, const QString& zOddzialu, const QString& doOddzialu,
                       double doplata)
    : m_id(id)
    , m_uid(uid)
    , m_zOddzialu(zOddzialu)
    , m_doOddzialu(doOddzialu)
    , m_doplata(doplata)
{
}

bool Zamowienie::zJson(const QJsonObject& wiersz, Zamowienie& wynik)
{
    Zamowienie z(wiersz["id"].toString(), wiersz["uid"].toString(), wiersz["z_oddzialu"].toString(),
                 wiersz["do_oddzialu"].toString(), wiersz["doplata"].toDouble());
    z.m_sprzet = wiersz["sprzet"].toObject();
    if (z.m_id.isEmpty() || z.m_uid.isEmpty() || z.m_zOddzialu.isEmpty() || z.m_doOddzialu.isEmpty()
        || !statusZTekstu(wiersz["status"].toString(), z.m_status)) {
        return false;
    }
    wynik = z;
    return true;
}

QJsonObject Zamowienie::wiersz() const
{
    return {
        {"id", m_id},
        {"uid", m_uid},
        {"z_oddzialu", m_zOddzialu},
        {"do_oddzialu", m_doOddzialu},
        {"status", statusNaTekst(m_status)},
        {"doplata", m_doplata},
    };
}

QString Zamowienie::id() const
{
    return m_id;
}

QString Zamowienie::uid() const
{
    return m_uid;
}

QString Zamowienie::zOddzialu() const
{
    return m_zOddzialu;
}

QString Zamowienie::doOddzialu() const
{
    return m_doOddzialu;
}

double Zamowienie::doplata() const
{
    return m_doplata;
}

StatusZamowienia Zamowienie::status() const
{
    return m_status;
}

QJsonObject Zamowienie::sprzet() const
{
    return m_sprzet;
}

void Zamowienie::ustawStatus(StatusZamowienia status)
{
    m_status = status;
}
