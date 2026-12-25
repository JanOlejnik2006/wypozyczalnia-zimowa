// Zwykła tabela do czytania: bez edycji, zaznacza się cały wiersz, jedna kolumna zajmuje wolne miejsce.

#pragma once

#include <QHeaderView>
#include <QStringList>
#include <QTableWidget>

inline QTableWidget* nowaTabela(const QStringList& naglowki, int rozciagana)
{
    auto* tabela = new QTableWidget(0, static_cast<int>(naglowki.size()));
    tabela->setHorizontalHeaderLabels(naglowki);
    tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tabela->horizontalHeader()->setSectionResizeMode(rozciagana, QHeaderView::Stretch);
    tabela->verticalHeader()->hide();
    tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tabela->setSelectionBehavior(QAbstractItemView::SelectRows);
    tabela->setSelectionMode(QAbstractItemView::SingleSelection);
    return tabela;
}

// id – czego dotyczy wiersz; do odczytania z pierwszej komórki (Qt::UserRole)
inline void dodajWiersz(QTableWidget* tabela, const QStringList& komorki, const QString& id = {})
{
    const int wiersz = tabela->rowCount();
    tabela->insertRow(wiersz);
    for (int kolumna = 0; kolumna < komorki.size(); ++kolumna) {
        tabela->setItem(wiersz, kolumna, new QTableWidgetItem(komorki[kolumna]));
    }
    tabela->item(wiersz, 0)->setData(Qt::UserRole, id);
}
