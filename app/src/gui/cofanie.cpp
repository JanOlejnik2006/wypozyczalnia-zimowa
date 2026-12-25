#include "gui/cofanie.h"

#include <QMessageBox>

#include "gui/kwota.h"
#include "logika/wypozyczalnia.h"

bool cofnijZPytaniem(QWidget* rodzic, Wypozyczalnia& wypozyczalnia)
{
    const QString opis = wypozyczalnia.doCofniecia();
    if (opis.isEmpty()) {
        QMessageBox::information(rodzic, "Cofnij", "Nie ma czego cofnąć. Cofa się tylko ostatnie wypożyczenie, zwrot albo przedłużenie.");
        return false;
    }
    const double pieniadze = wypozyczalnia.pieniadzeDoCofniecia();
    QString pytanie = "Cofnąć: " + opis + "?";
    if (pieniadze > 0) pytanie += "\n\nOddaj klientowi: " + zl(pieniadze);
    if (pieniadze < 0) pytanie += "\n\nWeź od klienta z powrotem: " + zl(-pieniadze);
    if (QMessageBox::question(rodzic, "Cofnij", pytanie, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return false;
    }
    QString blad;
    if (!wypozyczalnia.cofnij(&blad)) {
        QMessageBox::warning(rodzic, "Cofnij", "Nie cofnięto: " + blad);
        return false;
    }
    return true;
}
