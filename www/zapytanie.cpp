#include "zapytanie.h"

#include <QJsonDocument>

QJsonObject Zapytanie::json() const
{
    return QJsonDocument::fromJson(tresc).object();
}

QByteArray Zapytanie::ciastko(const QByteArray& nazwa) const
{
    const QList<QByteArray> ciastka = naglowki.value("cookie").split(';');
    for (const QByteArray& para : ciastka) {
        const qsizetype rownosc = para.indexOf('=');
        if (rownosc > 0 && para.left(rownosc).trimmed() == nazwa) return para.mid(rownosc + 1).trimmed();
    }
    return {};
}

Odpowiedz Odpowiedz::json(const QJsonObject& dane)
{
    Odpowiedz odpowiedz;
    odpowiedz.tresc = QJsonDocument(dane).toJson(QJsonDocument::Compact);
    return odpowiedz;
}

Odpowiedz Odpowiedz::blad(int kod, const QString& opis)
{
    Odpowiedz odpowiedz = json({{"blad", opis}});
    odpowiedz.kod = kod;
    return odpowiedz;
}
