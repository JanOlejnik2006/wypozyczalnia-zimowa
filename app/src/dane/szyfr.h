// Szyfrowanie danych klientów w plikach. Pole zaszyfrowane wygląda tak: enc1:<jednorazowy numer, treść i podpis w base64>.
//
// Jak to działa (same gotowe elementy z Qt: HMAC-SHA256 i systemowy generator liczb losowych):
//   - z klucza powstają dwa podklucze: do szyfrowania i do podpisu;
//   - HMAC(podklucz, numer + licznik) daje ciąg losowo wyglądających bajtów, które łączy się z treścią przez XOR (tryb licznikowy);
//     numer jest za każdym razem inny, więc dwa takie same nazwiska wyglądają w pliku różnie;
//   - podpis obejmuje numer i zaszyfrowaną treść: zły klucz albo zmieniony plik kończy się błędem, a nie krzakami w programie.
//
// Klucz trzyma system (dane/sejf_kluczy.h). Kod zapasowy to ten sam klucz zapisany tak, żeby dało się go przepisać z kartki.

#pragma once

#include <QByteArray>
#include <QString>
#include <optional>

class Szyfr {
public:
    static constexpr int BAJTY_KLUCZA = 16;   // 128 bitów

    explicit Szyfr(const QByteArray& klucz);
    static Szyfr losowy();
    static std::optional<Szyfr> zKodu(const QString& kod);   // puste = literówka; wielkość liter i kreski bez znaczenia

    QString zaszyfruj(const QString& tekst) const;                       // pusty zostaje pusty
    std::optional<QString> odszyfruj(const QString& pole) const;         // tekst niezaszyfrowany oddaje bez zmian
    static bool zaszyfrowane(const QString& pole);

    QString kod() const;       // np. "7K2M-XQ4T-…" – 7 grup po 4 znaki, na końcu suma kontrolna
    QString odcisk() const;    // rozpoznaje klucz, ale go nie zdradza

private:
    QByteArray szyfruj(const QByteArray& numer, const QByteArray& dane) const;   // to samo w obie strony
    QByteArray podpis(const QByteArray& numer, const QByteArray& dane) const;

    QByteArray m_klucz;
    QByteArray m_doSzyfrowania;
    QByteArray m_doPodpisu;
};
