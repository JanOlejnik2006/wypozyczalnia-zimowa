#include "gui/okno_karty_sprzetu.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>

#include "gui/kwota.h"
#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"

OknoKartySprzetu::OknoKartySprzetu(const Wypozyczalnia& wypozyczalnia, const Sprzet& sztuka, QWidget* rodzic)
    : QDialog(rodzic)
{
    setWindowTitle("Karta sprzętu");
    resize(820, 460);

    auto* historia = nowaTabela({"Od", "Zwrot", "Klient", "Wypożyczenie", "Cena", "Kary", "Uwagi"}, 6);
    int razy = 0;
    double przychod = 0.0;
    // Najnowsze na górze
    const std::vector<Wypozyczenie>& wszystkie = wypozyczalnia.wypozyczenia();
    for (auto w = wszystkie.rbegin(); w != wszystkie.rend(); ++w) {
        const Wypozyczenie::Pozycja* p = w->pozycja(sztuka.uid());
        if (!p || w->cofniete()) continue;
        ++razy;
        przychod += p->cena() + p->kara();
        const Klient* klient = wypozyczalnia.znajdzKlienta(w->idKlienta());
        dodajWiersz(historia, {w->dataOd().toString("dd.MM.yyyy"),
                               p->zwrocona() ? p->dataZwrotu().toString("dd.MM.yyyy") : "u klienta",
                               klient ? klient->pelneNazwisko() : w->idKlienta(), w->id(), zl(p->cena()),
                               p->kara() > 0 ? zl(p->kara()) : QString(), p->uwagi()});
    }

    auto* opis = new QLabel(QString("<h3>%1</h3>%2, %3 &nbsp;·&nbsp; naklejka %4<br>Stan: <b>%5</b>, oddział %6"
                                    "<br>Wypożyczeń: <b>%7</b> &nbsp;·&nbsp; przychód: <b>%8</b>")
                                .arg(sztuka.nazwa().toHtmlEscaped(), sztuka.typ().toHtmlEscaped(), sztuka.opisCech().toHtmlEscaped(), sztuka.uid().toHtmlEscaped(),
                                     stanDoWyswietlenia(sztuka.stan()), sztuka.lokalizacja().toHtmlEscaped())
                                .arg(razy).arg(zl(przychod)));
    QStringList serwis;
    for (const Zaplecze::WpisSerwisu& w : wypozyczalnia.zaplecze().wpisy(sztuka.uid())) {
        if (serwis.size() == 5) break;   // najnowsze
        serwis << w.data.toString("dd.MM.yyyy") + "  " + w.rodzaj + (w.opis.isEmpty() ? QString() : ": " + w.opis);
    }
    auto* ksiazka = new QLabel("Serwis:\n" + serwis.join('\n'));
    ksiazka->setTextFormat(Qt::PlainText);
    ksiazka->setVisible(!serwis.isEmpty());
    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(opis);
    uklad->addWidget(historia, 1);
    uklad->addWidget(ksiazka);
    uklad->addWidget(przyciski);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
}
