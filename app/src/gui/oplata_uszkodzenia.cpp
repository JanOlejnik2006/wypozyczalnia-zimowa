#include "gui/oplata_uszkodzenia.h"

#include <QInputDialog>

bool zapytajOOplate(QWidget* rodzic, const QString& nazwaSprzetu, double zCennika, double& oplata)
{
    bool ok = false;
    oplata = QInputDialog::getDouble(rodzic, "Uszkodzony sprzęt",
                                     nazwaSprzetu + "\nIle zapłaci klient? Kwota z cennika jest najwyższa, wpisz mniej,\n"
                                                    "gdy naprawa kosztuje mniej. [zł]",
                                     zCennika, 0.0, zCennika, 2, &ok);
    return ok;
}
