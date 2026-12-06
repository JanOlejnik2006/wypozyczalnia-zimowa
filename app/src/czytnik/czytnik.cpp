#include "czytnik/czytnik.h"

Czytnik::Czytnik(QObject* rodzic) : QObject(rodzic) {}

QString Czytnik::normalizujUid(const QString& tekst)
{
    QString uid;
    for (QChar znak : tekst) {
        if (!znak.isSpace() && znak != ':' && znak != '-') {
            uid += znak.toUpper();
        }
    }
    return uid;
}

bool Czytnik::poprawnyUid(const QString& uid)
{
    if (uid.size() < 8 || uid.size() > 20 || uid.size() % 2 != 0) {
        return false;
    }
    for (QChar znak : uid) {
        bool cyfra = znak >= '0' && znak <= '9';
        bool litera = znak >= 'A' && znak <= 'F';
        if (!cyfra && !litera) {
            return false;
        }
    }
    return true;
}
