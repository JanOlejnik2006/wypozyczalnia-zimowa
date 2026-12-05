#include "polaczenie_czytnika.h"

PolaczenieCzytnika::PolaczenieCzytnika(QObject* rodzic) : QObject(rodzic)
{
    connect(&port, &QSerialPort::readyRead, this, &PolaczenieCzytnika::czytaj);
    connect(&port, &QSerialPort::errorOccurred, this, &PolaczenieCzytnika::obsluzBlad);
}

QList<QSerialPortInfo> PolaczenieCzytnika::dostepnePorty()
{
    QList<QSerialPortInfo> porty;
    for (const QSerialPortInfo& p : QSerialPortInfo::availablePorts()) {
#ifdef Q_OS_MACOS
        if (p.portName().startsWith("tty.")) continue;
#endif
        porty.append(p);
    }
    return porty;
}

bool PolaczenieCzytnika::toCzytnik(const QSerialPortInfo& port)
{
    return port.hasVendorIdentifier() && port.hasProductIdentifier() &&
           port.vendorIdentifier() == USB_VID && port.productIdentifier() == USB_PID;
}

QString PolaczenieCzytnika::znajdzPort(const QString& ustawienie)
{
    const QList<QSerialPortInfo> porty = dostepnePorty();

    // Port podany na sztywno w config.txt
    if (!ustawienie.isEmpty() && ustawienie != "auto") {
        for (const QSerialPortInfo& p : porty) {
            if (p.portName() == ustawienie || p.systemLocation() == ustawienie) {
                return p.portName();
            }
        }
        return "";
    }

    // Wykrywanie po identyfikatorze USB
    for (const QSerialPortInfo& p : porty) {
        if (toCzytnik(p)) {
            return p.portName();
        }
    }
    return "";
}

bool PolaczenieCzytnika::polacz(const QString& nazwaPortu, QString* blad)
{
    rozlacz();
    port.setPortName(nazwaPortu);
    port.setBaudRate(QSerialPort::Baud115200);
    port.setDataBits(QSerialPort::Data8);
    port.setParity(QSerialPort::NoParity);
    port.setStopBits(QSerialPort::OneStop);
    port.setFlowControl(QSerialPort::NoFlowControl);

    if (!port.open(QIODevice::ReadWrite)) {
        if (blad) *blad = port.errorString();
        return false;
    }
    // DTR i RTS wyłączone – inaczej ESP32 może wejść w tryb wgrywania
    port.setDataTerminalReady(false);
    port.setRequestToSend(false);
    // Wyrzucamy stare dane z bufora (sprzed restartu ESP)
    port.clear();
    bufor.clear();
    return true;
}

void PolaczenieCzytnika::rozlacz()
{
    bool bylOtwarty = port.isOpen();
    if (bylOtwarty) {
        port.close();
    }
    czytnikGotowy = false;
    if (bylOtwarty) {
        emit rozlaczono();
    }
}

bool PolaczenieCzytnika::wyslij(const QString& linia)
{
    if (!port.isOpen()) {
        return false;
    }
    QByteArray dane = linia.toUtf8() + "\n";
    return port.write(dane) == dane.size();
}

void PolaczenieCzytnika::czytaj()
{
    bufor += port.readAll();
    int koniec;
    while ((koniec = bufor.indexOf('\n')) >= 0) {
        QByteArray surowa = bufor.left(koniec);
        bufor.remove(0, koniec + 1);

        // pomijamy znaki sterujące i śmieci z restartu ESP
        QByteArray czysta;
        for (char znak : surowa) {
            if ((unsigned char)znak >= 32 && znak != 127) czysta += znak;
        }
        QString linia = QString::fromUtf8(czysta).trimmed();
        if (linia.isEmpty()) {
            continue;
        }

        // najpierw stan, potem sygnały – żeby odbiorcy widzieli już aktualny gotowy()
        if (linia == "READY") {
            czytnikGotowy = true;
        } else if (linia.startsWith("ERR:")) {
            czytnikGotowy = false;
        }

        emit liniaOdebrana(linia);
        if (linia.startsWith("TAG:")) {
            emit tagOdczytany(linia.mid(4));
        } else if (linia == "READY") {
            emit gotowyDoPracy();
        } else if (linia.startsWith("ERR:")) {
            emit bladCzytnika(linia.mid(4));
        }
    }
}

void PolaczenieCzytnika::obsluzBlad(QSerialPort::SerialPortError blad)
{
    // ResourceError = urządzenie zniknęło (odłączony kabel)
    if (blad == QSerialPort::ResourceError) {
        emit bladCzytnika("utracono połączenie z portem (odłączony czytnik?)");
        rozlacz();
    }
}
