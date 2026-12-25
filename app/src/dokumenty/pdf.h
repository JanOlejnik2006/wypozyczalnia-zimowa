// Zapis strony HTML do pliku PDF (A4) i otwarcie go w domyślnym programie – stamtąd można drukować.

#pragma once

#include <QString>

bool zapiszHtmlJakoPdf(const QString& html, const QString& tytul, const QString& plik, QString* blad = nullptr);
bool otworzPdf(const QString& plik, QString* blad = nullptr);
