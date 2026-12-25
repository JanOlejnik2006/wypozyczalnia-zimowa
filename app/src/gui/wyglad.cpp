#include "gui/wyglad.h"

#include <QApplication>
#include <QFont>
#include <QGuiApplication>
#include <QHeaderView>
#include <QSettings>
#include <QStyleHints>
#include <QTableWidget>

QSettings& Wyglad::ustawienia()
{
    static QSettings plik("dane/okno.ini", QSettings::IniFormat);
    return plik;
}

void Wyglad::zastosuj()
{
    static const QFont domyslna = QApplication::font();
    QFont czcionka = domyslna;
    if (czcionka.pointSizeF() > 0) czcionka.setPointSizeF(domyslna.pointSizeF() * powiekszenie() / 100.0);
    QApplication::setFont(czcionka);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    const Qt::ColorScheme schematy[] = {Qt::ColorScheme::Unknown, Qt::ColorScheme::Light, Qt::ColorScheme::Dark};   // jak w Motyw
    QGuiApplication::styleHints()->setColorScheme(schematy[int(motyw())]);
#endif
}

int Wyglad::powiekszenie()
{
    const int procent = ustawienia().value("litery", 100).toInt();
    return procent >= 100 && procent <= 200 ? procent : 100;
}

void Wyglad::ustawPowiekszenie(int procent)
{
    ustawienia().setValue("litery", procent);
    zastosuj();
}

Wyglad::Motyw Wyglad::motyw()
{
    const QString nazwa = ustawienia().value("motyw").toString();
    return nazwa == "ciemny" ? Motyw::Ciemny : nazwa == "jasny" ? Motyw::Jasny : Motyw::Systemowy;
}

void Wyglad::ustawMotyw(Motyw motyw)
{
    ustawienia().setValue("motyw", motyw == Motyw::Ciemny ? "ciemny" : motyw == Motyw::Jasny ? "jasny" : "systemowy");
    zastosuj();
}

void Wyglad::dopasujKolumny(QTableWidget* tabela, const QString& nazwa, int rozciagana)
{
    QHeaderView* naglowek = tabela->horizontalHeader();
    const QString klucz = "kolumny/" + nazwa;
    if (!tabela->property("pamietaKolumny").toBool()) {
        tabela->setProperty("pamietaKolumny", true);
        QObject::connect(naglowek, &QHeaderView::sectionResized, tabela, [tabela, klucz] {
            if (!(QApplication::mouseButtons() & Qt::LeftButton)) return;   // tylko przeciągnięcie myszą, nie dopasowanie przez program
            QVariantList szerokosci;
            for (int k = 0; k < tabela->columnCount(); ++k) szerokosci << tabela->columnWidth(k);
            ustawienia().setValue(klucz, szerokosci);
        });
    }
    naglowek->setSectionResizeMode(QHeaderView::Interactive);
    const QVariantList zapisane = ustawienia().value(klucz).toList();
    if (zapisane.size() == tabela->columnCount()) {
        for (int k = 0; k < tabela->columnCount(); ++k) tabela->setColumnWidth(k, zapisane[k].toInt());
    } else {
        tabela->resizeColumnsToContents();
    }
    naglowek->setSectionResizeMode(rozciagana, QHeaderView::Stretch);
}

void Wyglad::zapomnijKolumny()
{
    ustawienia().remove("kolumny");
}
