// Wymiana jednej wypożyczonej sztuki na inną tego samego rodzaju, np. za małe buty.
// Nową wybiera się z listy wolnych albo skanuje.
//
// Wymagania prowadzącego:
//   - DZIEDZICZENIE i POLIMORFIZM – okienko jest też OdbiorcaSkanu: skan trafia do niego z okna głównego.

#pragma once

#include <QDialog>
#include <QString>

#include "gui/odbiorca_skanu.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class Wypozyczalnia;

class OknoWymiany : public QDialog, public OdbiorcaSkanu {
    Q_OBJECT

public:
    OknoWymiany(const Wypozyczalnia& wypozyczalnia, const QString& uidStarej, QWidget* rodzic = nullptr);

    QString uidNowej() const;    // pusty = nic nie wybrano
    bool niesprawna() const;     // oddawana sztuka idzie do serwisu

    bool przyjmijSkan(const QString& uid) override;

private:
    void pokazWolne();

    const Wypozyczalnia& m_wypozyczalnia;
    QString m_typ;
    QLineEdit* m_szukaj = nullptr;
    QListWidget* m_wolne = nullptr;
    QCheckBox* m_niesprawna = nullptr;
    QPushButton* m_wymien = nullptr;
};
