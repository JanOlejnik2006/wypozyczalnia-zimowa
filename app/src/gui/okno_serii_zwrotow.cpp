#include "gui/okno_serii_zwrotow.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QMap>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "gui/kwota.h"
#include "gui/pasek_platnosci.h"
#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"

OknoSeriiZwrotow::OknoSeriiZwrotow(Wypozyczalnia& wypozyczalnia, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    setWindowTitle("Seria zwrotów");
    resize(820, 520);
    auto* opis = new QLabel("Skanuj po kolei wszystko, co wróciło, nawet od różnych klientów. Uszkodzony sprzęt przyjmij osobno na ekranie Zwrot.");
    opis->setWordWrap(true);
    m_tabela = nowaTabela({"Klient", "Sprzęt", "Wypożyczenie", "Kara", "Czego jeszcze brakuje"}, 4);
    m_podsumowanie = new QLabel;
    m_podsumowanie->setWordWrap(true);
    m_platnosc = new PasekPlatnosci;
    m_usun = new QPushButton("Usuń z listy");
    auto* przyciski = new QDialogButtonBox;
    m_przyjmij = przyciski->addButton("Przyjmij wszystkie", QDialogButtonBox::AcceptRole);
    przyciski->addButton(m_usun, QDialogButtonBox::ActionRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);

    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(opis);
    uklad->addWidget(m_tabela, 1);
    uklad->addWidget(m_podsumowanie);
    uklad->addWidget(m_platnosc);
    uklad->addWidget(przyciski);

    connect(m_usun, &QPushButton::clicked, this, [this] {
        if (m_tabela->currentRow() < 0) return;
        m_uidy.removeAll(m_tabela->item(m_tabela->currentRow(), 0)->data(Qt::UserRole).toString());
        odswiez();
    });
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoSeriiZwrotow::przyjmij);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    odswiez();
}

int OknoSeriiZwrotow::przyjete() const
{
    return m_przyjete;
}

bool OknoSeriiZwrotow::przyjmijSkan(const QString& uid)
{
    const QString u = uid.trimmed().toUpper();
    if (!m_wypozyczalnia.wypozyczenieSprzetu(u)) return false;
    if (!m_uidy.contains(u)) m_uidy << u;
    odswiez();
    m_tabela->scrollToBottom();
    return true;
}

void OknoSeriiZwrotow::odswiez()
{
    m_tabela->setRowCount(0);
    QMap<QString, double> kary;    // wypożyczenie → suma kar w tej serii
    for (const QString& uid : std::as_const(m_uidy)) {
        const Wypozyczenie* w = m_wypozyczalnia.wypozyczenieSprzetu(uid);
        if (!w) continue;   // zwrot przyszedł w międzyczasie z serwera
        const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());
        const double kara = m_wypozyczalnia.kosztZwrotu(uid, StanSprzetu::Dostepny).kara;
        kary[w->id()] += kara;
        QStringList brakuje;
        for (const Wypozyczenie::Pozycja& p : w->pozycje()) {
            const Sprzet* s = m_wypozyczalnia.znajdzSprzet(p.uid());
            if (!p.zwrocona() && !m_uidy.contains(p.uid())) brakuje << (s ? s->nazwa() : p.uid());
        }
        dodajWiersz(m_tabela, {klient ? klient->pelneNazwisko() : w->idKlienta(), m_wypozyczalnia.znajdzSprzet(uid)->nazwa(), w->id(),
                               zl(kara), brakuje.isEmpty() ? "komplet" : brakuje.join(", ")}, uid);
        m_tabela->item(m_tabela->rowCount() - 1, 4)->setForeground(QColor(brakuje.isEmpty() ? "#1a7f37" : "#bc4c00"));
    }

    QStringList linie;
    for (auto k = kary.cbegin(); k != kary.cend(); ++k) {
        const Wypozyczenie* w = m_wypozyczalnia.znajdzWypozyczenie(k.key());
        int wSerii = 0;
        for (const Wypozyczenie::Pozycja& p : w->pozycje()) wSerii += !p.zwrocona() && m_uidy.contains(p.uid()) ? 1 : 0;
        if (wSerii < w->liczbaNiezwroconych()) continue;   // kaucja przy ostatniej sztuce
        const double rozliczenie = w->kaucja() - w->sumaKar() - k.value();
        const Klient* klient = m_wypozyczalnia.znajdzKlienta(w->idKlienta());
        linie << QString("%1: <b>%2 %3</b>").arg(klient ? klient->pelneNazwisko().toHtmlEscaped() : w->id(),
                                                 rozliczenie >= 0 ? "oddaj" : "dopłaci", zl(qAbs(rozliczenie)));
    }
    m_podsumowanie->setText(QString("Sztuk: <b>%1</b>").arg(m_tabela->rowCount())
                            + (linie.isEmpty() ? QString() : ". Rozliczenia: " + linie.join(" &nbsp;·&nbsp; ")));
    m_platnosc->setVisible(!linie.isEmpty());
    m_przyjmij->setEnabled(m_tabela->rowCount() > 0);
}

void OknoSeriiZwrotow::przyjmij()
{
    const Wypozyczalnia::Operacja operacja(m_wypozyczalnia, QString("seria zwrotów, %1 szt.").arg(m_uidy.size()));
    for (const QString& uid : std::as_const(m_uidy)) {
        if (!m_wypozyczalnia.wypozyczenieSprzetu(uid)) continue;
        Wypozyczalnia::WynikZwrotu wynik;
        QString blad;
        if (!m_wypozyczalnia.zwroc(uid, false, &wynik, &blad)
            || (wynik.wszystkoZwrocone && !m_wypozyczalnia.dodajPlatnosc(wynik.idWypozyczenia, -wynik.rozliczenie, m_platnosc->forma(),
                                                                         "rozliczenie kaucji", &blad))) {
            QMessageBox::warning(this, windowTitle(), "Przyjęto " + QString::number(m_przyjete) + " szt., potem błąd:\n" + blad);
            break;
        }
        ++m_przyjete;
    }
    accept();
}
