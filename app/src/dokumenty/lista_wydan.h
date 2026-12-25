// Lista sprzętu do przygotowania na wybrany dzień, do wydrukowania i odhaczania przy regałach.
// W PDF-ie są nazwiska klientów, więc jak umowa powstaje w folderze tymczasowym.

#pragma once

#include <QDate>
#include <QString>

class Wypozyczalnia;

namespace ListaWydan {

QString html(const Wypozyczalnia& wypozyczalnia, const QDate& dzien);
bool pokaz(const Wypozyczalnia& wypozyczalnia, const QDate& dzien, QString* blad = nullptr);   // PDF w domyślnym programie

}  // namespace ListaWydan
