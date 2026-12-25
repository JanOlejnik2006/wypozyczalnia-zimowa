#include "dokumenty/dokument.h"

#include <QDesktopServices>
#include <QDir>
#include <QPageSize>
#include <QPdfWriter>
#include <QTextDocument>
#include <QUrl>

#include "gui/kwota.h"
#include "logika/strategia_ceny.h"
#include "logika/wypozyczalnia.h"

namespace {

const QString DO_WPISANIA = "……………………………………";

QString wierszTabeli(const QStringList& komorki, const QString& znacznik = "td")
{
    QString wynik = "<tr>";
    for (qsizetype i = 0; i < komorki.size(); ++i) {
        wynik += QString("<%1 align='%2'>%3</%1>").arg(znacznik, i == 0 ? "left" : "right", komorki[i]);
    }
    return wynik + "</tr>";
}

QString nazwaSprzetu(const Wypozyczalnia& wypozyczalnia, const QString& uid)
{
    const Sprzet* sztuka = wypozyczalnia.znajdzSprzet(uid);
    // Polimorfizm: opisCech() każdej klasy sprzętu
    return sztuka ? QString("%1<br><small>%2, nr %3</small>")
                        .arg(sztuka->nazwa().toHtmlEscaped(), sztuka->opisCech().toHtmlEscaped(), uid)
                  : uid;
}

const QString TABELA = "<table width='100%' border='1' cellspacing='0' cellpadding='4' style='border-collapse:collapse'>";

}  // namespace

// ------------------------------------------------------------------ wspólne

Dokument::Dokument(const Wypozyczalnia& wypozyczalnia, const Wypozyczenie& wypozyczenie, const Konfiguracja& firma)
    : m_wypozyczalnia(wypozyczalnia), m_wypozyczenie(wypozyczenie), m_firma(firma)
{
}

QString Dokument::html() const
{
    const auto zFirmy = [this](const QString& klucz) {
        const QString wartosc = m_firma.wartosc(klucz);
        return wartosc.isEmpty() ? DO_WPISANIA : wartosc.toHtmlEscaped();
    };
    const Klient* klient = m_wypozyczalnia.znajdzKlienta(m_wypozyczenie.idKlienta());
    return QString("<html><body style='font-family:Helvetica,Arial,sans-serif; font-size:10pt'>"
                   "<h2>%1</h2><p>%2, %3</p>"
                   "<table width='100%'><tr><td width='50%'><b>Wypożyczalnia</b><br>%4<br>%5<br>NIP: %6</td>"
                   "<td width='50%'><b>Klient</b><br>%7<br>tel. %8</td></tr></table>%9"
                   "<br><br><br><table width='100%'><tr><td width='50%' align='center'>%10<br><small>podpis pracownika</small></td>"
                   "<td width='50%' align='center'>%10<br><small>podpis klienta</small></td></tr></table></body></html>")
        .arg(tytul().toHtmlEscaped(), "Oddział " + m_wypozyczalnia.oddzial().toHtmlEscaped(),
             (m_wypozyczenie.otwarte() ? m_wypozyczenie.dataOd() : m_wypozyczenie.koniec()).toString("dd.MM.yyyy"), zFirmy("nazwa"), zFirmy("adres"), zFirmy("nip"),
             klient ? klient->pelneNazwisko().toHtmlEscaped()
                          + (klient->grupa() ? "<br>opiekun: " + klient->dodatki().opiekun.toHtmlEscaped() : QString())
                    : DO_WPISANIA,
             klient && !klient->telefon().isEmpty() ? klient->telefon().toHtmlEscaped() : DO_WPISANIA, tresc())
        .arg(DO_WPISANIA);
}

bool Dokument::zapiszPdf(const QString& plik, QString* blad) const
{
    QTextDocument dokument;
    dokument.setHtml(html());
    QPdfWriter pdf(plik);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));   // 2 cm marginesu dodaje sam QTextDocument::print
    pdf.setTitle(tytul());
    dokument.print(&pdf);
    if (QFileInfo(plik).size() > 0) {
        return true;
    }
    if (blad) *blad = "nie można zapisać pliku " + QDir::toNativeSeparators(plik);
    return false;
}

std::unique_ptr<Dokument> Dokument::utworz(const Wypozyczalnia& wypozyczalnia, const Wypozyczenie& wypozyczenie,
                                           const Konfiguracja& firma)
{
    if (wypozyczenie.otwarte()) {
        return std::make_unique<Umowa>(wypozyczalnia, wypozyczenie, firma);
    }
    return std::make_unique<Rozliczenie>(wypozyczalnia, wypozyczenie, firma);
}

bool Dokument::pokaz(const Wypozyczalnia& wypozyczalnia, const QString& idWypozyczenia, QString* blad)
{
    const Wypozyczenie* w = wypozyczalnia.znajdzWypozyczenie(idWypozyczenia);
    if (!w) {
        if (blad) *blad = "nieznane wypożyczenie " + idWypozyczenia;
        return false;
    }
    Konfiguracja firma;
    firma.wczytaj("dane/firma.txt");   // brak pliku = puste miejsca do wpisania
    const std::unique_ptr<Dokument> dokument = utworz(wypozyczalnia, *w, firma);
    const QString plik = QDir::temp().filePath((w->otwarte() ? "umowa_" : "rozliczenie_") + w->id() + ".pdf");
    if (!dokument->zapiszPdf(plik, blad)) {
        return false;
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(plik))) {
        if (blad) *blad = "nie ma programu do otwierania PDF; plik: " + QDir::toNativeSeparators(plik);
        return false;
    }
    return true;
}

// ------------------------------------------------------------------ umowa

QString Umowa::tytul() const
{
    return "Umowa wypożyczenia " + m_wypozyczenie.id();
}

QString Umowa::tresc() const
{
    const StrategiaCeny& taryfa = m_wypozyczalnia.strategia(m_wypozyczenie.taryfa());
    QString tabela = TABELA + wierszTabeli({"Sprzęt", "Cena", "Dzień spóźnienia", "Uszkodzenie do", "Zgubienie do"}, "th");
    for (const Wypozyczenie::Pozycja& p : m_wypozyczenie.pozycje()) {
        const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(p.uid());
        if (!sztuka || p.wymieniona()) continue;
        tabela += wierszTabeli({nazwaSprzetu(m_wypozyczalnia, p.uid()), zl(p.cena()), zl(taryfa.karaZaSpoznienie(*sztuka, 1)),
                                zl(taryfa.karaZaUszkodzenie(*sztuka)), zl(taryfa.karaZaZgubienie(*sztuka))});
    }
    const bool godziny = m_wypozyczenie.godziny() > 0;
    return QString("<h3>Sprzęt</h3>%1</table>"
                   "<p>Okres: od <b>%2</b> do <b>%3</b> (%4)<br>Cena: <b>%5</b> &nbsp; Kaucja: <b>%6</b> &nbsp; "
                   "Razem przy odbiorze: <b>%7</b></p>"
                   "<h3>Warunki</h3><ol>"
                   "<li>Klient odebrał sprzęt sprawny i dobrany do siebie. Zwraca go najpóźniej w dniu podanym wyżej, w dowolnym oddziale "
                   "(zwrot w innym oddziale: %8 za sztukę).</li>"
                   "<li>Za spóźnienie, uszkodzenie i zgubienie z winy klienta naliczamy najwyżej kwoty z tabeli. Gdy naprawa albo sprzęt "
                   "są warte mniej, klient płaci mniej. Za zwykłe zużycie nie płaci.</li>"
                   "<li>Wadliwy sprzęt wymienimy na sprawny bez dopłaty.</li>"
                   "<li>Kaucję oddajemy po zwrocie całego sprzętu, po odjęciu naliczonych opłat.</li>"
                   "</ol>")
        .arg(tabela, m_wypozyczenie.poczatek().toString(godziny ? "dd.MM.yyyy HH:mm" : "dd.MM.yyyy"), m_wypozyczenie.opisTerminu(),
             m_wypozyczenie.opisOkresu(), zl(m_wypozyczenie.sumaCen())
                 + (m_wypozyczenie.uwagi().isEmpty() ? QString() : " (" + m_wypozyczenie.uwagi().toHtmlEscaped() + ")"),
             zl(m_wypozyczenie.kaucja()),
             zl(m_wypozyczenie.sumaCen() + m_wypozyczenie.kaucja()),
             zl(m_wypozyczalnia.cennik().oplaty().zwrotWInnymOddziale));
}

// ------------------------------------------------------------------ rozliczenie

QString Rozliczenie::tytul() const
{
    return "Rozliczenie wypożyczenia " + m_wypozyczenie.id();
}

QString Rozliczenie::tresc() const
{
    QString tabela = TABELA + wierszTabeli({"Sprzęt", "Zwrot", "Cena", "Opłaty dodatkowe"}, "th");
    for (const Wypozyczenie::Pozycja& p : m_wypozyczenie.pozycje()) {
        QString oplaty = zl(p.kara());
        if (!p.uwagi().isEmpty()) oplaty += "<br><small>" + p.uwagi().toHtmlEscaped() + "</small>";
        tabela += wierszTabeli({nazwaSprzetu(m_wypozyczalnia, p.uid()), p.dataZwrotu().toString("dd.MM.yyyy"), zl(p.cena()), oplaty});
    }
    const double roznica = m_wypozyczenie.kaucja() - m_wypozyczenie.sumaKar();
    return QString("<h3>Zwrócony sprzęt</h3>%1</table>"
                   "<p>Okres: od %2 do %3 (%4)<br>Zapłacono za wypożyczenie: %5<br>Kaucja: %6<br>Opłaty dodatkowe: %7</p>"
                   "<p style='font-size:13pt'><b>%8: %9</b></p>")
        .arg(tabela, m_wypozyczenie.dataOd().toString("dd.MM.yyyy"), m_wypozyczenie.opisTerminu(), m_wypozyczenie.opisOkresu(),
             zl(m_wypozyczenie.sumaCen()), zl(m_wypozyczenie.kaucja()), zl(m_wypozyczenie.sumaKar()),
             roznica >= 0 ? "Do zwrotu klientowi" : "Dopłata klienta", zl(qAbs(roznica)));
}
