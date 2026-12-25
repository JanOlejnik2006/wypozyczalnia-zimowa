#include "gui/polskie_przyciski.h"

#include <QHash>

bool PolskiePrzyciski::isEmpty() const
{
    return false;
}

QString PolskiePrzyciski::translate(const char* kontekst, const char* tekst, const char*, int) const
{
    static const QHash<QString, QString> SLOWA{
        {"OK", "OK"}, {"Cancel", "Anuluj"}, {"Yes", "Tak"}, {"No", "Nie"}, {"Close", "Zamknij"}, {"Save", "Zapisz"},
    };
    const QByteArray skad(kontekst);
    if (skad != "QPlatformTheme" && skad != "QDialogButtonBox" && skad != "QGnomeTheme") return QString();
    return SLOWA.value(QString(tekst).remove('&'));   // pusty = napis bez zmian
}
