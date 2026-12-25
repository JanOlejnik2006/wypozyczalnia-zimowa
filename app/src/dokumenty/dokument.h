// Dokumenty dla klienta w PDF: umowa przy wydaniu sprzętu i rozliczenie przy zwrocie.
//
// Wymagania prowadzącego:
//   - KLASA ABSTRAKCYJNA – Dokument (tytul(), tresc() czysto wirtualne);
//   - DZIEDZICZENIE      – Umowa : Dokument, Rozliczenie : Dokument;
//   - POLIMORFIZM        – html() i zapiszPdf() działają na każdym dokumencie.
//
// PDF powstaje w folderze tymczasowym systemu: są w nim dane klienta, a program w każdej chwili utworzy go
// ponownie z zapisanego wypożyczenia. Dane firmy: dane/firma.txt; czego brakuje, zostaje do wpisania ręcznie.

#pragma once

#include <QString>
#include <memory>

#include "konfiguracja.h"

class Wypozyczalnia;
class Wypozyczenie;

class Dokument {
public:
    Dokument(const Wypozyczalnia& wypozyczalnia, const Wypozyczenie& wypozyczenie, const Konfiguracja& firma);
    virtual ~Dokument() = default;

    virtual QString tytul() const = 0;    // "Umowa wypożyczenia ZAKOPANE-000004"
    virtual QString tresc() const = 0;    // część między danymi stron a podpisami, HTML

    QString html() const;
    bool zapiszPdf(const QString& plik, QString* blad = nullptr) const;

    // Otwarte wypożyczenie → Umowa, zamknięte → Rozliczenie
    static std::unique_ptr<Dokument> utworz(const Wypozyczalnia& wypozyczalnia, const Wypozyczenie& wypozyczenie,
                                            const Konfiguracja& firma);
    // Tworzy PDF i otwiera go w domyślnym programie (stamtąd drukowanie)
    static bool pokaz(const Wypozyczalnia& wypozyczalnia, const QString& idWypozyczenia, QString* blad = nullptr);

protected:
    const Wypozyczalnia& m_wypozyczalnia;
    const Wypozyczenie& m_wypozyczenie;
    const Konfiguracja& m_firma;
};

class Umowa : public Dokument {
public:
    using Dokument::Dokument;
    QString tytul() const override;
    QString tresc() const override;
};

class Rozliczenie : public Dokument {
public:
    using Dokument::Dokument;
    QString tytul() const override;
    QString tresc() const override;
};
