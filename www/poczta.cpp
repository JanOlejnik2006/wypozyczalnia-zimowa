#include "poczta.h"

#include <QDateTime>
#include <QFile>
#include <QHostInfo>
#include <QPair>
#include <QSslSocket>
#include <QTimer>
#include <QUuid>
#include <memory>

// ------------------------------------------------------------------ plik

PocztaPlik::PocztaPlik(const QString& plik)
    : m_plik(plik)
{
}

bool PocztaPlik::wysyla() const
{
    return false;
}

void PocztaPlik::wyslij(const QString& adres, const QString& temat, const QString& tresc)
{
    QFile plik(m_plik);
    if (!plik.open(QIODevice::Append)) {
        qWarning("Poczta: nie można zapisać %s", qPrintable(m_plik));
        return;
    }
    plik.write(QString("=== %1 · do: %2 · %3\n\n%4\n\n")
                   .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm"), adres, temat, tresc).toUtf8());
}

// ------------------------------------------------------------------ SMTP

PocztaSmtp::PocztaSmtp(const QString& serwer, quint16 port, const QString& login, const QString& haslo,
                       const QString& nadawca, const QString& nazwa, QObject* rodzic)
    : QObject(rodzic)
    , m_serwer(serwer)
    , m_port(port)
    , m_login(login)
    , m_haslo(haslo)
    , m_nadawca(nadawca)
    , m_nazwa(nazwa)
{
}

bool PocztaSmtp::wysyla() const
{
    return true;
}

void PocztaSmtp::wyslij(const QString& adres, const QString& temat, const QString& tresc)
{
    const auto base64 = [](const QString& tekst) { return tekst.toUtf8().toBase64(); };
    // Polskie litery w nagłówkach i treści idą zakodowane; base64 wyklucza też dopisanie obcego nagłówka
    QByteArray list = "From: =?UTF-8?B?" + base64(m_nazwa) + "?= <" + m_nadawca.toUtf8() + ">\r\n"
                      + "To: <" + adres.toUtf8() + ">\r\n"
                      + "Subject: =?UTF-8?B?" + base64(temat) + "?=\r\n"
                      + "Date: " + QDateTime::currentDateTime().toString(Qt::RFC2822Date).toLatin1() + "\r\n"
                      + "Message-ID: <" + QUuid::createUuid().toByteArray(QUuid::WithoutBraces) + "@"
                      + m_nadawca.section('@', 1).toUtf8() + ">\r\n"
                      + "MIME-Version: 1.0\r\nContent-Type: text/plain; charset=utf-8\r\n"
                      + "Content-Transfer-Encoding: base64\r\n\r\n";
    const QByteArray zakodowana = base64(tresc);
    for (qsizetype i = 0; i < zakodowana.size(); i += 76) list += zakodowana.mid(i, 76) + "\r\n";

    // Rozmowa z serwerem: po oczekiwanym kodzie odpowiedzi idzie następne polecenie
    using Krok = QPair<QByteArray, QByteArray>;
    const auto kroki = std::make_shared<QList<Krok>>(QList<Krok>{
        {"220", "EHLO " + QHostInfo::localHostName().toUtf8()},
        {"250", "AUTH PLAIN " + ('\0' + m_login.toUtf8() + '\0' + m_haslo.toUtf8()).toBase64()},
        {"235", "MAIL FROM:<" + m_nadawca.toUtf8() + ">"},
        {"250", "RCPT TO:<" + adres.toUtf8() + ">"},
        {"250", "DATA"},
        {"354", list + "."},
        {"250", "QUIT"},
    });

    auto* gniazdo = new QSslSocket(this);
    connect(gniazdo, &QSslSocket::disconnected, gniazdo, &QObject::deleteLater);
    connect(gniazdo, &QSslSocket::errorOccurred, gniazdo, [gniazdo, kroki] {
        if (!kroki->isEmpty()) qWarning("Poczta: wiadomość niewysłana, %s", qPrintable(gniazdo->errorString()));
        gniazdo->deleteLater();
    });
    connect(gniazdo, &QSslSocket::readyRead, gniazdo, [gniazdo, kroki] {
        while (gniazdo->canReadLine() && !kroki->isEmpty()) {
            const QByteArray linia = gniazdo->readLine().trimmed();
            if (linia.size() > 3 && linia[3] == '-') continue;   // „250-…” – odpowiedź ma dalsze linie
            if (!linia.startsWith(kroki->first().first)) {
                // Sam kod: dalej serwer często powtarza adres klienta, a dziennik nie jest miejscem na dane
                qWarning("Poczta: wiadomość niewysłana, serwer odpowiedział %s", linia.left(3).constData());
                gniazdo->abort();
                gniazdo->deleteLater();
                return;
            }
            gniazdo->write(kroki->takeFirst().second + "\r\n");
        }
    });
    QTimer::singleShot(30000, gniazdo, [gniazdo] {
        gniazdo->abort();
        gniazdo->deleteLater();
    });
    // Bez szyfrowania tylko do serwera poczty na tym samym komputerze (np. w testach)
    if (m_serwer == "localhost" || m_serwer == "127.0.0.1") {
        gniazdo->connectToHost(m_serwer, m_port);
    } else {
        gniazdo->connectToHostEncrypted(m_serwer, m_port);
    }
}
