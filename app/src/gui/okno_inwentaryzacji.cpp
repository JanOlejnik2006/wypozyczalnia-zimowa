#include "gui/okno_inwentaryzacji.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QTime>
#include <QVBoxLayout>

#include "gui/tabela.h"
#include "logika/wypozyczalnia.h"
#include "logika/zegar.h"

OknoInwentaryzacji::OknoInwentaryzacji(Wypozyczalnia& wypozyczalnia, QSet<QString>& spisane, QWidget* rodzic)
    : QDialog(rodzic), m_wypozyczalnia(wypozyczalnia), m_spisane(spisane)
{
    setWindowTitle("Inwentaryzacja");
    resize(760, 600);
    m_licznik = new QLabel;
    m_licznik->setStyleSheet("font-size: 18px; font-weight: bold;");
    m_ostatni = new QLabel("Skanuj po kolei wszystko, co stoi na miejscu. Możesz zamknąć to okienko i wrócić później.");
    m_ostatni->setWordWrap(true);
    m_braki = nowaTabela({"Naklejka", "Sprzęt", "Cechy", "Stan"}, 1);
    m_niezgodne = nowaTabela({"Naklejka", "Co się nie zgadza"}, 1);
    auto* przyciski = new QDialogButtonBox;
    auto* odNowa = przyciski->addButton("Zacznij od nowa", QDialogButtonBox::ResetRole);
    auto* zgubione = przyciski->addButton("Oznacz brakujące jako zgubione…", QDialogButtonBox::ActionRole);
    auto* zapisz = przyciski->addButton("Zapisz wynik", QDialogButtonBox::ActionRole);
    przyciski->addButton("Zamknij", QDialogButtonBox::RejectRole);

    auto* uklad = new QVBoxLayout(this);
    uklad->addWidget(m_licznik);
    uklad->addWidget(m_ostatni);
    uklad->addWidget(new QLabel("Jeszcze niezeskanowane:"));
    uklad->addWidget(m_braki, 3);
    uklad->addWidget(new QLabel("Zeskanowane, ale coś się nie zgadza:"));
    uklad->addWidget(m_niezgodne, 1);
    uklad->addWidget(przyciski);
    connect(przyciski, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(zapisz, &QPushButton::clicked, this, &OknoInwentaryzacji::zapisz);
    connect(zgubione, &QPushButton::clicked, this, &OknoInwentaryzacji::oznaczZgubione);
    connect(odNowa, &QPushButton::clicked, this, [this] {
        if (m_spisane.isEmpty() || QMessageBox::question(this, windowTitle(), "Zapomnieć zeskanowane sztuki i zacząć od nowa?") != QMessageBox::Yes) return;
        m_spisane.clear();
        pokaz();
    });
    pokaz();
}

bool OknoInwentaryzacji::powinnaByc(const Sprzet& sztuka) const
{
    return !sztuka.staraNaklejka() && sztuka.lokalizacja() == m_wypozyczalnia.oddzial() && sztuka.stan() != StanSprzetu::Wypozyczony
        && sztuka.stan() != StanSprzetu::WTransporcie && sztuka.stan() != StanSprzetu::Zgubiony;
}

QString OknoInwentaryzacji::niezgodnosc(const QString& uid) const
{
    const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(uid);
    if (!sztuka) return "nieznana naklejka, tej sztuki nie ma w programie";
    if (powinnaByc(*sztuka)) return {};
    if (sztuka->lokalizacja() != m_wypozyczalnia.oddzial()) return sztuka->nazwa() + ": według programu jest w oddziale " + sztuka->lokalizacja();
    return sztuka->nazwa() + ": stoi tutaj, a w programie ma stan „" + stanDoWyswietlenia(sztuka->stan()) + "”";
}

bool OknoInwentaryzacji::przyjmijSkan(const QString& uid)
{
    const QString u = uid.trimmed().toUpper();
    const bool drugiRaz = m_spisane.contains(u);
    m_spisane.insert(u);
    const QString problem = niezgodnosc(u);
    const Sprzet* sztuka = m_wypozyczalnia.znajdzSprzet(u);
    m_ostatni->setText(!problem.isEmpty() ? problem : (drugiRaz ? "Już było: " : "Jest: ") + sztuka->nazwa() + " (" + sztuka->opisCech() + ")");
    m_ostatni->setStyleSheet(QString("color: %1; font-weight: bold;").arg(problem.isEmpty() ? "#1a7f37" : "#cf222e"));
    pokaz();
    return true;
}

QStringList OknoInwentaryzacji::brakujace() const
{
    QStringList wynik;
    for (const auto& s : m_wypozyczalnia.sprzet()) {
        if (powinnaByc(*s) && !m_spisane.contains(s->uid())) wynik << s->uid();
    }
    return wynik;
}

void OknoInwentaryzacji::pokaz()
{
    const QStringList braki = brakujace();
    m_braki->setRowCount(0);
    for (const QString& uid : braki) {
        const Sprzet* s = m_wypozyczalnia.znajdzSprzet(uid);
        dodajWiersz(m_braki, {uid, s->nazwa(), s->opisCech(), stanDoWyswietlenia(s->stan())});
    }
    m_niezgodne->setRowCount(0);
    for (const QString& uid : std::as_const(m_spisane)) {
        const QString problem = niezgodnosc(uid);
        if (!problem.isEmpty()) dodajWiersz(m_niezgodne, {uid, problem});
    }
    const qsizetype znalezione = m_spisane.size() - m_niezgodne->rowCount();
    m_licznik->setText(QString("Zeskanowane: %1 z %2").arg(znalezione).arg(znalezione + braki.size()));
}

QString OknoInwentaryzacji::raport() const
{
    const QStringList braki = brakujace();
    QStringList linie{"INWENTARYZACJA", "Oddział: " + m_wypozyczalnia.oddzial(),
                      "Data: " + m_wypozyczalnia.zegar().dzis().toString("dd.MM.yyyy"), "", m_licznik->text(), "",
                      QString("BRAKUJE (%1):").arg(braki.size())};
    for (const QString& uid : braki) {
        const Sprzet* s = m_wypozyczalnia.znajdzSprzet(uid);
        linie << QString("  %1  %2, %3").arg(uid, s->nazwa(), s->opisCech());
    }
    linie << "" << QString("NIE ZGADZA SIĘ (%1):").arg(m_niezgodne->rowCount());
    for (int i = 0; i < m_niezgodne->rowCount(); ++i) linie << "  " + m_niezgodne->item(i, 0)->text() + "  " + m_niezgodne->item(i, 1)->text();
    return linie.join('\n') + '\n';
}

void OknoInwentaryzacji::zapisz()
{
    QDir().mkpath("raporty");
    const QString plik = QString("raporty/inwentaryzacja_%1_%2.txt")
                             .arg(m_wypozyczalnia.zegar().dzis().toString("yyyy-MM-dd"), QTime::currentTime().toString("HHmmss"));
    QSaveFile cel(plik);
    const bool ok = cel.open(QIODevice::WriteOnly | QIODevice::Text) && cel.write(raport().toUtf8()) >= 0 && cel.commit();
    m_ostatni->setStyleSheet(QString("color: %1;").arg(ok ? "#1a7f37" : "#cf222e"));
    m_ostatni->setText((ok ? "Zapisano: " : "Nie można zapisać pliku ") + QDir::toNativeSeparators(QDir().absoluteFilePath(plik)));
}

void OknoInwentaryzacji::oznaczZgubione()
{
    const QStringList braki = brakujace();
    if (braki.isEmpty()) return;
    if (m_spisane.isEmpty()) {
        QMessageBox::information(this, windowTitle(), "Najpierw zeskanuj sprzęt, który jest na miejscu.");
        return;
    }
    if (QMessageBox::question(this, windowTitle(),
                              QString("Oznaczyć %1 niezeskanowanych sztuk jako zgubione?\n\nNie da się ich wtedy wypożyczyć. "
                                      "Gdy się znajdą, przywrócisz je przyciskiem „Zmień stan…”.").arg(braki.size())) != QMessageBox::Yes) {
        return;
    }
    QString blad;
    for (const QString& uid : braki) {
        if (!m_wypozyczalnia.zmienStan(uid, StanSprzetu::Zgubiony, &blad)) {
            QMessageBox::warning(this, windowTitle(), uid + ": " + blad);
            break;
        }
    }
    pokaz();
}
