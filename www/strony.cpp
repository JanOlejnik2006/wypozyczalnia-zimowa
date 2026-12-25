#include "strony.h"

#include <QCryptographicHash>
#include <QFile>
#include <QMap>
#include <QRegularExpression>

#include "konfiguracja.h"
#include "stany.h"

namespace {

struct Strona {
    QByteArray sciezka;
    QString plik;
    QString tytul;
    bool dalsze = false;   // także adresy pod spodem, np. /stany/narty/170
};

const QList<Strona>& strony()
{
    static const QList<Strona> lista{
        {"/", "start.html", ""},
        {"/stany", "aplikacja.html", "Stany magazynowe", true},
        {"/cennik", "aplikacja.html", "Cennik"},
        {"/rezerwacja", "aplikacja.html", "Rezerwacja"},
        {"/konto", "aplikacja.html", "Konto", true},
        {"/regulamin", "regulamin.html", "Regulamin"},
        {"/prywatnosc", "prywatnosc.html", "Polityka prywatności"},
        {"/cookies", "cookies.html", "Pliki cookies"},
        {"/reklamacje", "reklamacje.html", "Reklamacje i rezygnacja"},
        {"/dostepnosc", "dostepnosc.html", "Dostępność strony"},
        {"/pytania", "pytania.html", "Pytania i odpowiedzi"},
        {"/kontakt", "kontakt.html", "Kontakt i dane firmy"},
    };
    return lista;
}

// Dane firmy i liczby, które muszą się zgadzać z programem; druga wartość – co wpisać, gdy brakuje
QMap<QString, QPair<QString, QString>> pola(const Konfiguracja& firma)
{
    QMap<QString, QPair<QString, QString>> wynik{
        {"nazwa", {{}, "nazwa firmy"}}, {"adres", {{}, "adres siedziby"}}, {"nip", {{}, "NIP"}}, {"regon", {{}, "REGON"}},
        {"rejestr", {{}, "wpis do CEIDG albo KRS"}}, {"email", {{}, "e-mail"}}, {"telefon", {{}, "telefon"}},
        {"obowiazuje_od", {{}, "data"}}, {"hosting", {{}, "firma, która prowadzi serwer strony"}},
        {"poczta", {{}, "dostawca poczty"}}, {"region_bazy", {{}, "region bazy z ustawień Supabase"}},
    };
    for (auto pole = wynik.begin(); pole != wynik.end(); ++pole) pole->first = firma.wartosc(pole.key());
    wynik["maks_dni"].first = QString::number(Stany::MAKS_DNI);
    wynik["maks_naprzod"].first = QString::number(Stany::MAKS_NAPRZOD);
    wynik["maks_rzeczy"].first = QString::number(Stany::MAKS_RZECZY);
    wynik["maks_rezerwacji"].first = QString::number(Stany::MAKS_REZERWACJI);
    return wynik;
}

}  // namespace

Strony::Strony(const QString& folder, const QString& plikFirmy)
    : m_folder(folder)
    , m_plikFirmy(plikFirmy)
{
}

QByteArray Strony::plik(const QString& nazwa) const
{
    QFile plik(m_folder + '/' + nazwa);
    return plik.open(QIODevice::ReadOnly) ? plik.readAll() : QByteArray();
}

bool Strony::obsluz(const Zapytanie& zapytanie, const Odpowiadanie& odpowiedz)
{
    if (zapytanie.metoda != "GET" || zapytanie.sciezka.startsWith("/api/")) {
        return false;
    }
    Odpowiedz o;

    // Style, skrypty, rysunki – przeglądarka pamięta je i tylko pyta, czy się zmieniły
    static const QRegularExpression wzorPliku("^/([a-z]+\\.(css|js|svg))$");
    const QRegularExpressionMatch nazwa = wzorPliku.match(QString::fromLatin1(zapytanie.sciezka));
    if (nazwa.hasMatch() && QFile::exists(m_folder + '/' + nazwa.captured(1))) {
        static const QHash<QString, QByteArray> typy{{"css", "text/css; charset=utf-8"},
                                                     {"js", "text/javascript; charset=utf-8"}, {"svg", "image/svg+xml"}};
        o.typ = typy.value(nazwa.captured(2));
        o.tresc = plik(nazwa.captured(1));
        const QByteArray wersja = '"' + QCryptographicHash::hash(o.tresc, QCryptographicHash::Sha1).toHex() + '"';
        o.naglowki = {{"Cache-Control", "no-cache"}, {"ETag", wersja}};
        if (zapytanie.naglowki.value("if-none-match") == wersja) {
            o.kod = 304;
            o.tresc.clear();
        }
        odpowiedz(o);
        return true;
    }

    o.typ = "text/html; charset=utf-8";
    for (const Strona& strona : strony()) {
        if (zapytanie.sciezka == strona.sciezka || (strona.dalsze && zapytanie.sciezka.startsWith(strona.sciezka + '/'))) {
            o.tresc = zloz(strona.sciezka, strona.tytul, plik(strona.plik));
            odpowiedz(o);
            return true;
        }
    }
    o.kod = 404;
    o.tresc = zloz({}, "Nie ma takiej strony", "<div class=\"tekst\"><h1>Nie ma takiej strony</h1>"
                                               "<p><a href=\"/\">Wróć na stronę główną</a></p></div>");
    odpowiedz(o);
    return true;
}

QByteArray Strony::zloz(const QByteArray& sekcja, const QString& tytul, const QByteArray& tresc) const
{
    Konfiguracja firma;   // czytana za każdym razem – zmiana w pliku od razu jest na stronie
    firma.wczytaj(m_plikFirmy);
    const auto dane = pola(firma);
    bool pelne = true;
    for (const char* pole : {"nazwa", "adres", "nip", "email", "telefon"}) {
        pelne = pelne && !dane[pole].first.isEmpty();
    }

    QByteArray html = plik("szablon.html");
    html.replace("{{tytul}}", (tytul.isEmpty() ? QString() : tytul + " – ").toUtf8());
    html.replace("{{pasek}}", pelne ? "" : "<p class=\"pokaz\">Wersja pokazowa: projekt studencki, wypożyczalnia jeszcze nie działa.</p>");
    html.replace("{{tresc}}", tresc);
    if (!sekcja.isEmpty()) {   // zaznaczenie w menu, gdzie jesteśmy
        html.replace("<a href=\"" + sekcja + "\">", "<a href=\"" + sekcja + "\" aria-current=\"page\">");
    }

    static const QRegularExpression wzorPola("\\{\\{(\\w+)\\}\\}");
    const QString calosc = QString::fromUtf8(html);
    QString wynik;
    qsizetype dotad = 0;
    for (auto i = wzorPola.globalMatch(calosc); i.hasNext();) {
        const QRegularExpressionMatch pole = i.next();
        const auto& [wartosc, brak] = dane.value(pole.captured(1));
        wynik += calosc.mid(dotad, pole.capturedStart() - dotad);
        wynik += wartosc.isEmpty() ? "<mark>[uzupełnij: " + brak + "]</mark>" : wartosc.toHtmlEscaped();
        dotad = pole.capturedEnd();
    }
    return (wynik + calosc.mid(dotad)).toUtf8();
}
