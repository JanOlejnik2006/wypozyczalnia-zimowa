#include "gui/okno_pracownikow.h"

#include <algorithm>

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

#include "gui/tabela.h"
#include "logika/zaplecze.h"

OknoPracownikow::OknoPracownikow(Zaplecze& zaplecze, QWidget* rodzic)
    : QDialog(rodzic), m_zaplecze(zaplecze)
{
    setWindowTitle("Pracownicy");
    resize(520, 380);
    m_tabela = nowaTabela({"Imię i nazwisko", "Login", "Rola"}, 0);
    auto* przyciski = new QDialogButtonBox;
    auto* dodaj = przyciski->addButton("Dodaj…", QDialogButtonBox::ActionRole);
    auto* zmien = przyciski->addButton("Zmień…", QDialogButtonBox::ActionRole);
    auto* usun = przyciski->addButton("Usuń…", QDialogButtonBox::ActionRole);
    przyciski->addButton("Zamknij", QDialogButtonBox::RejectRole);
    auto* opis = new QLabel("Kierownik zmienia cennik, listę pracowników i przywraca kopie danych. Dopóki nikt nim nie jest, może to każdy.");
    opis->setWordWrap(true);
    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(m_tabela, 1);
    uklad->addWidget(opis);
    uklad->addWidget(przyciski);
    connect(dodaj, &QPushButton::clicked, this, &OknoPracownikow::dodaj);
    connect(zmien, &QPushButton::clicked, this, &OknoPracownikow::zmien);
    connect(m_tabela, &QTableWidget::cellDoubleClicked, this, &OknoPracownikow::zmien);
    connect(usun, &QPushButton::clicked, this, &OknoPracownikow::usun);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pokaz();
}

void OknoPracownikow::pokaz()
{
    m_tabela->setRowCount(0);
    for (const Pracownik& p : m_zaplecze.pracownicy()) {
        dodajWiersz(m_tabela, {p.pelneNazwisko(), p.login(), p.kierownik() ? "kierownik" : "pracownik"}, p.login());
    }
}

std::optional<Pracownik> OknoPracownikow::formularz(const Pracownik* zmieniany)
{
    QDialog okno(this);
    okno.setWindowTitle(zmieniany ? "Zmiana danych: " + zmieniany->pelneNazwisko() : QString("Nowy pracownik"));
    auto* imie = new QLineEdit(zmieniany ? zmieniany->imie() : QString());
    auto* nazwisko = new QLineEdit(zmieniany ? zmieniany->nazwisko() : QString());
    auto* login = new QLineEdit(zmieniany ? zmieniany->login() : QString());
    login->setEnabled(!zmieniany);   // skrót PIN-u i stare wypożyczenia są z tym loginem
    login->setPlaceholderText("małe litery i cyfry, np. anna");
    auto* pin = new QLineEdit;
    pin->setEchoMode(QLineEdit::Password);
    pin->setPlaceholderText(zmieniany ? "puste = bez zmian" : "co najmniej 4 cyfry");
    auto* kierownik = new QCheckBox("kierownik");
    kierownik->setChecked(zmieniany && zmieniany->kierownik());
    auto* przyciski = new QDialogButtonBox;
    przyciski->addButton("Zapisz", QDialogButtonBox::AcceptRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);
    auto* uklad = new QFormLayout(&okno);
    uklad->addRow("Imię:", imie);
    uklad->addRow("Nazwisko:", nazwisko);
    uklad->addRow("Login:", login);
    uklad->addRow("PIN:", pin);
    uklad->addRow(QString(), kierownik);
    uklad->addRow(przyciski);
    connect(przyciski, &QDialogButtonBox::rejected, &okno, &QDialog::reject);
    connect(przyciski, &QDialogButtonBox::accepted, &okno, [&] {
        static const QRegularExpression wzorLoginu("^[a-z0-9._-]{2,20}$");
        static const QRegularExpression wzorPinu("^[0-9]{4,12}$");
        const std::vector<Pracownik>& znani = m_zaplecze.pracownicy();
        QString problem;
        if (nazwisko->text().trimmed().isEmpty()) problem = "Podaj nazwisko.";
        else if (!zmieniany && !wzorLoginu.match(login->text()).hasMatch()) problem = "Login: od 2 do 20 małych liter bez polskich znaków albo cyfr.";
        else if (!zmieniany && std::any_of(znani.begin(), znani.end(), [&](const Pracownik& p) { return p.login() == login->text(); }))
            problem = "Taki login już jest.";
        else if ((!zmieniany || !pin->text().isEmpty()) && !wzorPinu.match(pin->text()).hasMatch()) problem = "PIN: od 4 do 12 cyfr.";
        if (problem.isEmpty()) okno.accept();
        else QMessageBox::information(&okno, okno.windowTitle(), problem);
    });
    if (okno.exec() != QDialog::Accepted) return std::nullopt;
    const auto czyste = [](const QLineEdit* pole) { return pole->text().replace(';', ' ').simplified(); };
    return Pracownik(login->text(), czyste(imie), czyste(nazwisko),
                     pin->text().isEmpty() ? zmieniany->skrotPin() : Pracownik::skrot(login->text(), pin->text()), kierownik->isChecked());
}

void OknoPracownikow::dodaj()
{
    const std::optional<Pracownik> nowy = formularz(nullptr);
    if (!nowy) return;
    std::vector<Pracownik> nowi = m_zaplecze.pracownicy();
    nowi.push_back(*nowy);
    zapisz(nowi);
}

void OknoPracownikow::zmien()
{
    const int wiersz = m_tabela->currentRow();
    if (wiersz < 0) return;
    std::vector<Pracownik> nowi = m_zaplecze.pracownicy();
    const std::optional<Pracownik> zmieniony = formularz(&nowi.at(std::size_t(wiersz)));
    if (!zmieniony) return;
    nowi[std::size_t(wiersz)] = *zmieniony;
    zapisz(nowi);
}

void OknoPracownikow::usun()
{
    const int wiersz = m_tabela->currentRow();
    if (wiersz < 0) return;
    std::vector<Pracownik> nowi = m_zaplecze.pracownicy();
    if (QMessageBox::question(this, windowTitle(), "Usunąć z listy: " + nowi.at(std::size_t(wiersz)).pelneNazwisko()
                                                       + "?\n\nPrzy starych wypożyczeniach zostanie sam login.") != QMessageBox::Yes) {
        return;
    }
    nowi.erase(nowi.begin() + wiersz);
    zapisz(nowi);
}

bool OknoPracownikow::zapisz(const std::vector<Pracownik>& nowi)
{
    QString blad;
    const bool ok = m_zaplecze.zmienPracownikow(nowi, &blad);
    if (!ok) QMessageBox::warning(this, windowTitle(), "Nie zapisano: " + blad);
    pokaz();
    return ok;
}
