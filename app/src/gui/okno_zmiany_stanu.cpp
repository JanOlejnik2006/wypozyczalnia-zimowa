#include "gui/okno_zmiany_stanu.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"

OknoZmianyStanu::OknoZmianyStanu(Wypozyczalnia& wypozyczalnia, const std::vector<StanSprzetu>& stany, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia)
{
    setWindowTitle("Zmiana stanu wielu sztuk");
    resize(560, 420);
    m_stan = new QComboBox;
    for (StanSprzetu stan : stany) m_stan->addItem(stanDoWyswietlenia(stan), static_cast<int>(stan));
    m_tabela = nowaTabela({"Naklejka", "Sprzęt", "Teraz"}, 1);
    m_wynik = new QLabel("Zeskanuj sztuki, które mają dostać ten stan.");
    m_wynik->setWordWrap(true);
    auto* przyciski = new QDialogButtonBox;
    auto* usun = przyciski->addButton("Usuń zaznaczoną z listy", QDialogButtonBox::ActionRole);
    m_zmien = przyciski->addButton("Zmień stan", QDialogButtonBox::AcceptRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);
    auto* uklad = new QVBoxLayout(this);
    auto* pole = new QFormLayout;
    pole->addRow("Nowy stan:", m_stan);
    uklad->addLayout(pole);
    uklad->addWidget(m_tabela, 1);
    uklad->addWidget(m_wynik);
    uklad->addWidget(przyciski);
    connect(usun, &QPushButton::clicked, this, [this] {
        if (m_tabela->currentRow() < 0) return;
        m_uidy.removeAt(m_tabela->currentRow());
        pokaz();
    });
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoZmianyStanu::zmien);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pokaz();
}

int OknoZmianyStanu::zmienione() const
{
    return m_zmienione;
}

bool OknoZmianyStanu::przyjmijSkan(const QString& uid)
{
    const QString u = uid.trimmed().toUpper();
    const Sprzet* s = m_wypozyczalnia.znajdzSprzet(u);
    QString problem;
    if (!s) problem = "Nieznana naklejka " + u;
    else if (s->stan() == StanSprzetu::Wypozyczony) problem = s->nazwa() + " jest wypożyczony, najpierw zrób zwrot";
    else if (m_uidy.contains(u)) problem = s->nazwa() + " jest już na liście";
    m_wynik->setText(problem.isEmpty() ? "Dodano: " + s->nazwa() : problem);
    m_wynik->setStyleSheet(QString("color: %1; font-weight: bold;").arg(problem.isEmpty() ? "#1a7f37" : "#cf222e"));
    if (problem.isEmpty()) m_uidy << u;
    pokaz();
    return true;
}

void OknoZmianyStanu::pokaz()
{
    m_tabela->setRowCount(0);
    for (const QString& uid : std::as_const(m_uidy)) {
        const Sprzet* s = m_wypozyczalnia.znajdzSprzet(uid);
        dodajWiersz(m_tabela, {uid, s->nazwa(), stanDoWyswietlenia(s->stan())});
    }
    m_zmien->setText(m_uidy.isEmpty() ? "Zmień stan" : QString("Zmień stan (%1 szt.)").arg(m_uidy.size()));
    m_zmien->setEnabled(!m_uidy.isEmpty());
}

void OknoZmianyStanu::zmien()
{
    const auto nowy = static_cast<StanSprzetu>(m_stan->currentData().toInt());
    for (const QString& uid : std::as_const(m_uidy)) {
        QString blad;
        const Sprzet* s = m_wypozyczalnia.znajdzSprzet(uid);
        if (s->stan() == nowy) continue;
        if (!m_wypozyczalnia.zmienStan(uid, nowy, &blad)) {
            QMessageBox::warning(this, windowTitle(), QString("Zmieniono %1 szt., potem błąd przy %2:\n%3").arg(m_zmienione).arg(uid, blad));
            break;
        }
        ++m_zmienione;
    }
    accept();
}
