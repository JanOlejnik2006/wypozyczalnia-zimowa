#include "gui/okno_kierownika.h"

#include <algorithm>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include "logika/zaplecze.h"

OknoKierownika::OknoKierownika(Zaplecze& zaplecze, const QString& login, QWidget* rodzic)
    : QDialog(rodzic), m_zaplecze(zaplecze)
{
    setWindowTitle(login.isEmpty() ? "Ustaw kierownika" : "Zmień PIN kierownika");
    setMinimumWidth(440);
    auto* opis = new QLabel(login.isEmpty()
        ? "Na liście pracowników nie ma kierownika. Tylko on zmienia cennik i pracowników, przywraca kopie i widzi kod zapasowy do danych. "
          "Powinna go ustawić osoba, która odpowiada za wypożyczalnię."
        : "Ten PIN jest łatwy do odgadnięcia, a kierownik ma dostęp do wszystkiego. Ustaw własny.");
    opis->setWordWrap(true);
    m_kto = new QComboBox;
    for (const Pracownik& p : m_zaplecze.pracownicy()) {
        if (login.isEmpty() || p.login() == login) m_kto->addItem(p.pelneNazwisko() + " (" + p.login() + ")", p.login());
    }
    if (login.isEmpty()) m_kto->addItem("Nowa osoba…", QString());
    m_imie = new QLineEdit;
    m_nazwisko = new QLineEdit;
    m_login = new QLineEdit;
    m_login->setPlaceholderText("małe litery i cyfry, np. anna");
    m_pin = new QLineEdit;
    m_pin->setPlaceholderText("od 4 do 12 cyfr");
    m_powtorz = new QLineEdit;
    for (QLineEdit* pole : {m_pin, m_powtorz}) pole->setEchoMode(QLineEdit::Password);
    m_blad = new QLabel;
    m_blad->setWordWrap(true);
    m_blad->setStyleSheet("color: #cf222e;");
    auto* przyciski = new QDialogButtonBox;
    przyciski->addButton("Zapisz", QDialogButtonBox::AcceptRole)->setDefault(true);
    przyciski->addButton("Zamknij program", QDialogButtonBox::RejectRole);

    auto* uklad = new QFormLayout(this);
    uklad->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    uklad->addRow(opis);
    uklad->addRow("Kierownik:", m_kto);
    uklad->addRow("Imię:", m_imie);
    uklad->addRow("Nazwisko:", m_nazwisko);
    uklad->addRow("Login:", m_login);
    uklad->addRow("Nowy PIN:", m_pin);
    uklad->addRow("Powtórz PIN:", m_powtorz);
    uklad->addRow(m_blad);
    uklad->addRow(przyciski);
    const auto pokazPola = [this, uklad] {
        const bool nowa = m_kto->currentData().toString().isEmpty();
        for (QLineEdit* pole : {m_imie, m_nazwisko, m_login}) uklad->setRowVisible(pole, nowa);
        adjustSize();
    };
    connect(m_kto, &QComboBox::currentIndexChanged, this, pokazPola);
    connect(przyciski, &QDialogButtonBox::accepted, this, &OknoKierownika::zapisz);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    pokazPola();
}

void OknoKierownika::zapisz()
{
    std::vector<Pracownik> lista = m_zaplecze.pracownicy();
    const bool nowa = m_kto->currentData().toString().isEmpty();
    const QString login = nowa ? m_login->text() : m_kto->currentData().toString();
    const auto znany = std::find_if(lista.begin(), lista.end(), [&](const Pracownik& p) { return p.login() == login; });
    const auto czyste = [](const QLineEdit* pole) { return pole->text().replace(';', ' ').simplified(); };
    QString problem;
    if (nowa && czyste(m_nazwisko).isEmpty()) problem = "Podaj nazwisko.";
    else if (nowa && !Pracownik::loginPoprawny(login)) problem = "Login: od 2 do 20 małych liter bez polskich znaków albo cyfr.";
    else if (nowa && znany != lista.end()) problem = "Taki login już jest.";
    else problem = Pracownik::problemPinu(m_pin->text(), true);
    if (problem.isEmpty() && m_pin->text() != m_powtorz->text()) problem = "PIN-y się różnią.";
    if (problem.isEmpty()) {
        const QString skrot = Pracownik::skrot(login, m_pin->text());
        if (nowa) lista.emplace_back(login, czyste(m_imie), czyste(m_nazwisko), skrot, true);
        else *znany = Pracownik(login, znany->imie(), znany->nazwisko(), skrot, true);
        QString blad;
        if (m_zaplecze.zmienPracownikow(lista, &blad)) {
            accept();
            return;
        }
        problem = "Nie zapisano: " + blad;
    }
    m_blad->setText(problem);
}
