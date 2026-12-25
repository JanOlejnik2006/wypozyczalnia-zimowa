// Pytanie przed cofnięciem ostatniej operacji, razem z tym, ile pieniędzy trzeba oddać albo przyjąć z powrotem.

#pragma once

class QWidget;
class Wypozyczalnia;

bool cofnijZPytaniem(QWidget* rodzic, Wypozyczalnia& wypozyczalnia);   // true = cofnięto
