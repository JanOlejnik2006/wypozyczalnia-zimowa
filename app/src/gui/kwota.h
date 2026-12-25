// Kwota do wyświetlenia po polsku: „1 022,50 zł”. W plikach z danymi i raportach zostaje kropka.

#pragma once

#include <QLocale>
#include <QString>

inline QString zl(double kwota)
{
    static const QLocale polski(QLocale::Polish, QLocale::Poland);
    return polski.toString(kwota, 'f', 2) + QChar(QChar::Nbsp) + "zł";
}
