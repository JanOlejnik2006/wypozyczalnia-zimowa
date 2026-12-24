// Mapa przez nasz serwer: biblioteka Leaflet i kafelki OpenStreetMap. Przeglądarka klienta łączy się tylko
// z naszą stroną, więc jego adres IP nie trafia do innych firm.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE – Mapa : Obsluga.
//
// Adresy: /mapa/leaflet.js, /mapa/leaflet.css, /mapa/<zoom>/<x>/<y>.png
//
// Zasady OpenStreetMap (operations.osmfoundation.org/policies/tiles): własny podpis programu, kafelki pamiętane
// na dysku tak długo, jak pozwala ich serwer, podpis autorów na mapie. Serwer podaje tylko okolice Polski.

#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

#include "zapytanie.h"

class QNetworkAccessManager;
class QUrl;

class Mapa : public QObject, public Obsluga {
    Q_OBJECT

public:
    // adresStrony – publiczny adres strony; OpenStreetMap widzi go jako kontakt
    Mapa(const QString& adresStrony, const QString& folderPamieci, QObject* rodzic = nullptr);

    bool obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz) override;

    static bool wPolsce(int zoom, int x, int y);   // czy kafelek jest w okolicach Polski

private:
    // suma – SHA-256 pliku, gdy musi być dokładnie ten; pusta = dowolny
    void przekaz(const QUrl& skad, const QByteArray& typ, const QByteArray& suma, const Odpowiadanie& odpowiedz);

    QString m_adresStrony;
    QNetworkAccessManager* m_siec = nullptr;
};
