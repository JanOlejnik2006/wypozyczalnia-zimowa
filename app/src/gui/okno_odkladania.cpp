#include "gui/okno_odkladania.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"
#include "logika/zaplecze.h"

OknoOdkladania::OknoOdkladania(const Wypozyczalnia& wypozyczalnia, const Rezerwacja& rezerwacja, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia), m_rezerwacja(rezerwacja)
{
    setWindowTitle("Odłożenie sprzętu: rezerwacja " + rezerwacja.id());
    resize(560, 360);
    auto* opis = new QLabel(QString("<b>%1</b>, odbiór %2. Zeskanuj sztuki, które mają czekać na klienta.")
                                .arg(rezerwacja.klient().pelneNazwisko().toHtmlEscaped(), rezerwacja.dataOd().toString("dd.MM.yyyy")));
    opis->setWordWrap(true);
    m_tabela = nowaTabela({"Zarezerwowane", "Odłożona sztuka", "Naklejka"}, 1);
    m_wynik = new QLabel;
    m_wynik->setWordWrap(true);
    auto* przyciski = new QDialogButtonBox;
    auto* zdejmij = przyciski->addButton("Zdejmij zaznaczoną", QDialogButtonBox::ActionRole);
    przyciski->addButton("Gotowe", QDialogButtonBox::AcceptRole);
    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(opis);
    uklad->addWidget(m_tabela, 1);
    uklad->addWidget(m_wynik);
    uklad->addWidget(przyciski);
    connect(przyciski, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(zdejmij, &QPushButton::clicked, this, [this] {
        const int wiersz = m_tabela->currentRow();
        const QString uid = wiersz < 0 ? QString() : m_tabela->item(wiersz, 2)->text();
        if (uid.isEmpty()) return;
        QString blad;
        const bool ok = m_wypozyczalnia.zaplecze().zdejmij({uid}, &blad);
        napisz(ok ? uid + " wraca do wolnych" : blad, !ok);
        pokaz();
    });
    pokaz();
}

std::vector<const Sprzet*> OknoOdkladania::odlozone() const
{
    std::vector<const Sprzet*> wynik;
    for (const QString& uid : m_wypozyczalnia.zaplecze().odlozone(m_rezerwacja.id())) {
        if (const Sprzet* s = m_wypozyczalnia.sprzetDoWypozyczenia(uid)) wynik.push_back(s);
    }
    return wynik;
}

bool OknoOdkladania::przyjmijSkan(const QString& uid)
{
    const QString u = uid.trimmed().toUpper();
    QString blad;
    const Sprzet* sztuka = m_wypozyczalnia.sprzetDoWypozyczenia(u, &blad);
    if (sztuka && !m_wypozyczalnia.zaplecze().odlozone(m_rezerwacja.id()).contains(u)
        && !m_rezerwacja.brakujace(odlozone()).contains(Rezerwacja::pozycjaSprzetu(*sztuka))) {
        blad = sztuka->nazwa() + " (" + sztuka->opisCech() + ") nie pasuje do tego, czego jeszcze brakuje";
        sztuka = nullptr;
    }
    const bool ok = sztuka && m_wypozyczalnia.zaplecze().odloz(u, m_rezerwacja.id(), &blad);
    napisz(ok ? "Odłożono: " + sztuka->nazwa() : blad, !ok);
    pokaz();
    return true;
}

void OknoOdkladania::pokaz()
{
    std::vector<const Sprzet*> sztuki = odlozone();
    m_tabela->setRowCount(0);
    for (const Rezerwacja::Pozycja& p : m_rezerwacja.pozycje()) {
        QStringList komorki{p.opis(), "☐ brakuje", QString()};
        for (auto s = sztuki.begin(); s != sztuki.end(); ++s) {
            if (!p.pasuje(**s)) continue;
            komorki = {p.opis(), "☑ " + (*s)->nazwa(), (*s)->uid()};
            sztuki.erase(s);
            break;
        }
        dodajWiersz(m_tabela, komorki);
    }
}

void OknoOdkladania::napisz(const QString& tekst, bool blad)
{
    m_wynik->setText(tekst);
    m_wynik->setStyleSheet(blad ? "color: #cf222e; font-weight: bold;" : "color: #1a7f37; font-weight: bold;");
}
