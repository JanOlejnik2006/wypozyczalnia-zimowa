#include "dokumenty/lista_wydan.h"

#include <algorithm>

#include <QDir>
#include <QLocale>
#include <QMap>

#include "dokumenty/pdf.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"

QString ListaWydan::html(const Wypozyczalnia& wypozyczalnia, const QDate& dzien)
{
    std::vector<const Rezerwacja*> lista;
    for (const Rezerwacja& r : wypozyczalnia.rezerwacje()) {
        if (r.dataOd() == dzien) lista.push_back(&r);
    }
    // Najpierw umówieni na godzinę, po kolei; reszta na końcu
    std::stable_sort(lista.begin(), lista.end(), [](const Rezerwacja* a, const Rezerwacja* b) {
        return a->godzina().isValid() && (!b->godzina().isValid() || a->godzina() < b->godzina());
    });

    QMap<QString, int> razem;
    QString wiersze;
    for (const Rezerwacja* r : lista) {
        std::vector<const Sprzet*> odlozone;
        QStringList naklejki;
        for (const QString& uid : wypozyczalnia.zaplecze().odlozone(r->id())) {
            if (const Sprzet* s = wypozyczalnia.znajdzSprzet(uid)) {
                odlozone.push_back(s);
                naklejki << s->uid();
            }
        }
        QList<Rezerwacja::Pozycja> braki = r->brakujace(odlozone);
        QStringList rzeczy;
        for (const Rezerwacja::Pozycja& p : r->pozycje()) {
            const bool brakuje = braki.removeOne(p);
            rzeczy << QString(brakuje ? "☐ " : "☑ ") + p.opis().toHtmlEscaped();
            if (brakuje) ++razem[p.opis()];
        }
        wiersze += QString("<tr><td>%1</td><td><b>%2</b><br>%3<br><small>%4</small></td><td>%5%6</td></tr>")
                       .arg(r->godzina().isValid() ? r->godzina().toString("HH:mm") : "–", r->klient().pelneNazwisko().toHtmlEscaped(),
                            r->klient().telefon().toHtmlEscaped(), r->id(), rzeczy.join("<br>"),
                            naklejki.isEmpty() ? QString() : "<br><small>odłożone: " + naklejki.join(", ") + "</small>");
    }
    QStringList zRegalow;
    for (auto p = razem.cbegin(); p != razem.cend(); ++p) zRegalow << QString("%1 × %2").arg(p.value()).arg(p.key().toHtmlEscaped());
    return QString("<html><body style='font-family:Helvetica,Arial,sans-serif; font-size:11pt'><h2>Do przygotowania: %1</h2>"
                   "<p>Oddział %2, rezerwacji: %3</p>%4</body></html>")
        .arg(QLocale(QLocale::Polish).toString(dzien, "dddd, d MMMM yyyy"), wypozyczalnia.oddzial().toHtmlEscaped())
        .arg(lista.size())
        .arg(lista.empty() ? QString("<p>Nikt nie zarezerwował sprzętu na ten dzień.</p>")
                           : "<table width='100%' border='1' cellspacing='0' cellpadding='6' style='border-collapse:collapse'>"
                             "<tr><th align='left'>Godzina</th><th align='left'>Klient</th><th align='left'>Sprzęt</th></tr>" + wiersze
                                 + "</table>" + (zRegalow.isEmpty() ? QString() : "<h3>Razem z regałów</h3><p>" + zRegalow.join("<br>") + "</p>"));
}

bool ListaWydan::pokaz(const Wypozyczalnia& wypozyczalnia, const QDate& dzien, QString* blad)
{
    const QString plik = QDir::temp().filePath("do_przygotowania_" + dzien.toString(Qt::ISODate) + ".pdf");
    return zapiszHtmlJakoPdf(html(wypozyczalnia, dzien), "Do przygotowania", plik, blad) && otworzPdf(plik, blad);
}
