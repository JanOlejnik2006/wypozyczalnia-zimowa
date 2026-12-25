#include "gui/okno_wplat.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>

#include "gui/kwota.h"
#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"

OknoWplat::OknoWplat(const Wypozyczalnia& wypozyczalnia, const QString& idKlienta, QWidget* rodzic) : QDialog(rodzic)
{
    const Klient* klient = wypozyczalnia.znajdzKlienta(idKlienta);
    setWindowTitle("Wpłaty i kary: " + (klient ? klient->pelneNazwisko() : idKlienta));
    resize(760, 520);

    auto* wplaty = nowaTabela({"Kiedy", "Wypożyczenie", "Za co", "Forma", "Kwota"}, 2);
    auto* kary = nowaTabela({"Zwrot", "Wypożyczenie", "Sprzęt", "Kara", "Uwagi"}, 2);
    double ceny = 0.0;
    double sumaKar = 0.0;
    const std::vector<Platnosc>& platnosci = wypozyczalnia.platnosci();
    for (auto p = platnosci.rbegin(); p != platnosci.rend(); ++p) {   // najnowsze na górze
        const Wypozyczenie* w = wypozyczalnia.znajdzWypozyczenie(p->wypozyczenie);
        if (!w || w->idKlienta() != idKlienta) continue;
        dodajWiersz(wplaty, {p->czas.toString("dd.MM.yyyy HH:mm"), p->wypozyczenie, p->opis, formaDoWyswietlenia(p->forma), zl(p->kwota)});
    }
    const std::vector<Wypozyczenie>& wypozyczenia = wypozyczalnia.wypozyczenia();
    for (auto w = wypozyczenia.rbegin(); w != wypozyczenia.rend(); ++w) {
        if (w->idKlienta() != idKlienta || w->cofniete()) continue;
        ceny += w->sumaCen();
        sumaKar += w->sumaKar();
        for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
            if (p.kara() <= 0) continue;
            const Sprzet* s = wypozyczalnia.znajdzSprzet(p.uid());
            dodajWiersz(kary, {p.dataZwrotu().toString("dd.MM.yyyy"), w->id(), s ? s->nazwa() : p.uid(), zl(p.kara()), p.uwagi()});
        }
    }

    auto* przyciski = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(new QLabel(QString("Za wypożyczenia: <b>%1</b> &nbsp;·&nbsp; kary: <b>%2</b> &nbsp;·&nbsp; razem: <b>%3</b>")
                                    .arg(zl(ceny), zl(sumaKar), zl(ceny + sumaKar))));
    uklad->addWidget(new QLabel("Wpłaty i zwroty kaucji (kwota z minusem = oddane klientowi):"));
    uklad->addWidget(wplaty, 2);
    uklad->addWidget(new QLabel("Kary:"));
    uklad->addWidget(kary, 1);
    uklad->addWidget(przyciski);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
}
