#include <QApplication>
#include <QLabel>
#include <QMainWindow>

int main(int argc, char* argv[])
{
    QApplication aplikacja(argc, argv);

    QMainWindow okno;
    okno.setWindowTitle("Sieć wypożyczalni sprzętu zimowego");
    okno.resize(1100, 700);
    okno.setCentralWidget(new QLabel("Sieć wypożyczalni sprzętu zimowego", &okno));
    okno.show();

    return aplikacja.exec();
}
