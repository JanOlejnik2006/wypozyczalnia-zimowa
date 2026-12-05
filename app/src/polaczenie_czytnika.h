// Połączenie z czytnikiem NFC (ESP32-C6 + PN532) przez USB – Qt SerialPort.
//
// Czytnik ma na każdym komputerze ten sam identyfikator USB: 303A:1001 (Espressif),
// więc port znajduje się sam (znajdzPort), bez otwierania portów.
//
// Protokół czytnika (linie tekstu): READY, TAG:<UID>, ERR:..., INFO:..., PONG.
// Uwaga: otwarcie portu restartuje ESP – czytnik zgłasza się po chwili komunikatem READY.

#pragma once

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QString>

class PolaczenieCzytnika : public QObject {
    Q_OBJECT

public:
    static const quint16 USB_VID = 0x303A;
    static const quint16 USB_PID = 0x1001;

    explicit PolaczenieCzytnika(QObject* rodzic = nullptr);

    // Porty szeregowe w systemie. Na macOS bez duplikatów „tty.” – do czytnika służą porty „cu.”.
    static QList<QSerialPortInfo> dostepnePorty();

    // Czy port to czytnik (po identyfikatorze USB)
    static bool toCzytnik(const QSerialPortInfo& port);

    // Port czytnika wg ustawienia z config.txt: "auto"/puste = wykrywanie, inna wartość = ten port.
    // Zwraca pusty tekst, gdy nie znaleziono.
    static QString znajdzPort(const QString& ustawienie = "auto");

    bool polacz(const QString& nazwaPortu, QString* blad = nullptr);
    void rozlacz();
    bool wyslij(const QString& linia);   // np. "PING"

    bool polaczony() const { return port.isOpen(); }
    bool gotowy() const { return czytnikGotowy; }
    QString nazwaPortu() const { return port.portName(); }

signals:
    void liniaOdebrana(const QString& linia);   // każda linia z czytnika (także INFO, komunikaty startowe)
    void tagOdczytany(const QString& uid);       // np. "04A1B2C3"
    void gotowyDoPracy();                         // czytnik wysłał READY
    void bladCzytnika(const QString& opis);       // ERR:... z czytnika albo utrata połączenia
    void rozlaczono();

private:
    void czytaj();
    void obsluzBlad(QSerialPort::SerialPortError blad);

    QSerialPort port;
    QByteArray bufor;
    bool czytnikGotowy = false;
};
