#include "gui/okno_pracownikow.h"

#include <algorithm>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "gui/okno_pinu.h"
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
    auto* opis = new QLabel("Kierownik zmienia cennik, pracowników i ich role. Administrator może wszystko, także zmieniać administratorów i przywracać kopie danych. PIN każdy ustawia sobie sam przy pierwszym logowaniu.");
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
        dodajWiersz(m_tabela, {p.pelneNazwisko(), p.login(), p.maPin() ? Pracownik::nazwaRoli(p.rola()) : QString("pracownik – jeszcze bez PIN-u")}, p.login());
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
    auto* wyczysc = new QCheckBox("wyczyść PIN – ustawi nowy przy następnym logowaniu");
    wyczysc->setEnabled(zmieniany && zmieniany->maPin());
    auto* rola = new QComboBox;
    for (const Pracownik::Rola r : {Pracownik::Rola::Pracownik, Pracownik::Rola::Kierownik, Pracownik::Rola::Administrator}) {
        if (r != Pracownik::Rola::Administrator || m_zaplecze.pelneUprawnienia()) rola->addItem(Pracownik::nazwaRoli(r), int(r));
    }
    rola->setCurrentIndex(zmieniany ? rola->findData(int(zmieniany->rola())) : 0);
    auto* przyciski = new QDialogButtonBox;
    przyciski->addButton("Zapisz", QDialogButtonBox::AcceptRole);
    przyciski->addButton("Anuluj", QDialogButtonBox::RejectRole);
    auto* uklad = new QFormLayout(&okno);
    uklad->addRow("Imię:", imie);
    uklad->addRow("Nazwisko:", nazwisko);
    uklad->addRow("Login:", login);
    if (zmieniany) uklad->addRow("PIN:", wyczysc);
    uklad->addRow("Rola:", rola);
    uklad->addRow(przyciski);
    connect(przyciski, &QDialogButtonBox::rejected, &okno, &QDialog::reject);
    connect(przyciski, &QDialogButtonBox::accepted, &okno, [&] {
        const std::vector<Pracownik>& znani = m_zaplecze.pracownicy();
        QString problem;
        if (nazwisko->text().trimmed().isEmpty()) problem = "Podaj nazwisko.";
        else if (!zmieniany && !Pracownik::loginPoprawny(login->text())) problem = "Login: od 2 do 20 małych liter bez polskich znaków albo cyfr.";
        else if (!zmieniany && std::any_of(znani.begin(), znani.end(), [&](const Pracownik& p) { return p.login() == login->text(); }))
            problem = "Taki login już jest.";
        else if (rola->currentIndex() > 0 && wyczysc->isChecked()) problem = "Kierownik i administrator zmieniają PIN sami: Plik → Zmień swój PIN. Wyczyścić go można dopiero po zabraniu tej roli.";
        if (problem.isEmpty()) okno.accept();
        else QMessageBox::information(&okno, okno.windowTitle(), problem);
    });
    if (okno.exec() != QDialog::Accepted) return std::nullopt;
    const auto czyste = [](const QLineEdit* pole) { return pole->text().replace(';', ' ').simplified(); };
    return Pracownik(login->text(), czyste(imie), czyste(nazwisko),
                     zmieniany && !wyczysc->isChecked() ? zmieniany->skrotPin() : QString(), Pracownik::Rola(rola->currentData().toInt()));
}

void OknoPracownikow::dodaj()
{
    const std::optional<Pracownik> nowy = formularz(nullptr);
    if (!nowy) return;
    std::vector<Pracownik> nowi = m_zaplecze.pracownicy();
    nowi.push_back(*nowy);
    zapiszZRola(nowi, nowi.size() - 1);
}

void OknoPracownikow::zmien()
{
    const int wiersz = m_tabela->currentRow();
    if (wiersz < 0) return;
    std::vector<Pracownik> nowi = m_zaplecze.pracownicy();
    if (nowi.at(std::size_t(wiersz)).administrator() && !m_zaplecze.pelneUprawnienia()) {
        QMessageBox::information(this, windowTitle(), "Konto administratora może zmienić tylko administrator.");
        return;
    }
    const std::optional<Pracownik> zmieniony = formularz(&nowi.at(std::size_t(wiersz)));
    if (!zmieniony) return;
    nowi[std::size_t(wiersz)] = *zmieniony;
    zapiszZRola(nowi, std::size_t(wiersz));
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

void OknoPracownikow::zapiszZRola(std::vector<Pracownik> nowi, std::size_t ktory)
{
    const Pracownik osoba = nowi.at(ktory);
    if (!osoba.kierownik() || osoba.maPin()) {
        zapisz(nowi);
        return;
    }
    // Na konto bez PIN-u wchodzi się bez hasła, więc rola dopiero po ustawieniu PIN-u przez tę osobę
    nowi[ktory] = Pracownik(osoba.login(), osoba.imie(), osoba.nazwisko(), QString());
    if (!zapisz(nowi)) return;
    if (OknoPinu(m_zaplecze, nowi[ktory], {}, this).exec() == QDialog::Accepted) {
        nowi = m_zaplecze.pracownicy();
        nowi[ktory] = Pracownik(osoba.login(), osoba.imie(), osoba.nazwisko(), nowi.at(ktory).skrotPin(), osoba.rola());
        zapisz(nowi);
    } else {
        QMessageBox::information(this, windowTitle(), osoba.pelneNazwisko() + " zostaje na razie zwykłym pracownikiem. Rolę „"
                                                          + Pracownik::nazwaRoli(osoba.rola()) + "” dostanie po ustawieniu PIN-u.");
    }
}

bool OknoPracownikow::zapisz(const std::vector<Pracownik>& nowi)
{
    QString blad;
    const bool ok = m_zaplecze.zmienPracownikow(nowi, &blad);
    if (!ok) QMessageBox::warning(this, windowTitle(), "Nie zapisano: " + blad);
    pokaz();
    return ok;
}
