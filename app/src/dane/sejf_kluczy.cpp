#include "dane/sejf_kluczy.h"

#include <QtGlobal>

#if defined(Q_OS_MACOS)
#include <QProcess>
#elif defined(Q_OS_WIN)
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <windows.h>
#include <wincrypt.h>
#else
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QEventLoop>
#include <QTimer>
#endif

#if defined(Q_OS_MACOS)

// ------------------------------------------------------------------ macOS: Pęk kluczy
// Przez systemowe polecenie „security”: program po każdym zbudowaniu jest dla Pęku kluczy inną aplikacją i pytałby o hasło od nowa.

namespace {

class SejfMaca : public SejfKluczy {
public:
    explicit SejfMaca(const QString& nazwa) : m_nazwa(nazwa) {}

    Wynik odczytaj(QString& tajne, QString* blad) override
    {
        QProcess proces;
        proces.start("/usr/bin/security", {"find-generic-password", "-a", KONTO, "-s", m_nazwa, "-w"});
        if (!proces.waitForFinished(60'000) || proces.exitStatus() != QProcess::NormalExit) {
            if (blad) *blad = "Pęk kluczy nie odpowiada";
            return Wynik::Blad;
        }
        if (proces.exitCode() == 44) return Wynik::Brak;   // errSecItemNotFound
        if (proces.exitCode() != 0) {
            if (blad) *blad = "Pęk kluczy: " + QString::fromUtf8(proces.readAllStandardError()).trimmed();
            return Wynik::Blad;
        }
        tajne = QString::fromUtf8(proces.readAllStandardOutput()).trimmed();
        return Wynik::Jest;
    }

    bool zapisz(const QString& tajne, QString* blad) override
    {
        // Polecenie idzie wejściem (-i), żeby klucza nie było widać na liście uruchomionych programów
        QProcess proces;
        proces.start("/usr/bin/security", {"-i"});
        proces.write(QString("add-generic-password -U -a %1 -s \"%2\" -w \"%3\"\n").arg(KONTO, m_nazwa, tajne).toUtf8());
        proces.closeWriteChannel();
        QString zapisane;
        if (proces.waitForFinished(60'000) && odczytaj(zapisane, blad) == Wynik::Jest && zapisane == tajne) return true;
        if (blad) *blad = "Pęk kluczy nie zapisał klucza " + QString::fromUtf8(proces.readAllStandardError()).trimmed();
        return false;
    }

private:
    static inline const QString KONTO = "dane-klientow";
    QString m_nazwa;
};

using SejfSystemu = SejfMaca;

}  // namespace

#elif defined(Q_OS_WIN)

// ------------------------------------------------------------------ Windows: DPAPI
// System szyfruje klucz tak, że odczyta go tylko to konto Windows; wynik leży w pliku w folderze użytkownika.

namespace {

class SejfWindows : public SejfKluczy {
public:
    explicit SejfWindows(const QString& nazwa)
        : m_plik(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/" + nazwa + "/klucz.bin")
    {
    }

    Wynik odczytaj(QString& tajne, QString* blad) override
    {
        QFile plik(m_plik);
        if (!plik.exists()) return Wynik::Brak;
        QByteArray dane;
        if (plik.open(QIODevice::ReadOnly)) dane = plik.readAll();
        DATA_BLOB wejscie{DWORD(dane.size()), reinterpret_cast<BYTE*>(dane.data())};
        DATA_BLOB wyjscie{};
        if (dane.isEmpty() || !CryptUnprotectData(&wejscie, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &wyjscie)) {
            if (blad) *blad = "Windows nie odczytał klucza z pliku " + QDir::toNativeSeparators(m_plik);
            return Wynik::Blad;
        }
        tajne = QString::fromUtf8(reinterpret_cast<const char*>(wyjscie.pbData), qsizetype(wyjscie.cbData));
        SecureZeroMemory(wyjscie.pbData, wyjscie.cbData);
        LocalFree(wyjscie.pbData);
        return Wynik::Jest;
    }

    bool zapisz(const QString& tajne, QString* blad) override
    {
        QByteArray dane = tajne.toUtf8();
        DATA_BLOB wejscie{DWORD(dane.size()), reinterpret_cast<BYTE*>(dane.data())};
        DATA_BLOB wyjscie{};
        bool ok = CryptProtectData(&wejscie, L"wypozyczalnia", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &wyjscie);
        if (ok) {
            QDir().mkpath(QFileInfo(m_plik).absolutePath());
            QSaveFile plik(m_plik);
            ok = plik.open(QIODevice::WriteOnly) && plik.write(reinterpret_cast<const char*>(wyjscie.pbData), wyjscie.cbData) == qint64(wyjscie.cbData)
                 && plik.commit();
            LocalFree(wyjscie.pbData);
        }
        QString zapisane;
        if (ok && odczytaj(zapisane, blad) == Wynik::Jest && zapisane == tajne) return true;
        if (blad) *blad = "Windows nie zapisał klucza w pliku " + QDir::toNativeSeparators(m_plik);
        return false;
    }

private:
    QString m_plik;
};

using SejfSystemu = SejfWindows;

}  // namespace

#else

// ------------------------------------------------------------------ Linux: Secret Service (GNOME Keyring, KWallet, KeePassXC)

// Tajna wartość tak, jak przesyła ją Secret Service
struct TajneDBus {
    QDBusObjectPath sesja;
    QByteArray parametry;
    QByteArray wartosc;
    QString typ;
};
Q_DECLARE_METATYPE(TajneDBus)
using CechyDBus = QMap<QString, QString>;
Q_DECLARE_METATYPE(CechyDBus)

QDBusArgument& operator<<(QDBusArgument& a, const TajneDBus& t)
{
    a.beginStructure();
    a << t.sesja << t.parametry << t.wartosc << t.typ;
    a.endStructure();
    return a;
}

const QDBusArgument& operator>>(const QDBusArgument& a, TajneDBus& t)
{
    a.beginStructure();
    a >> t.sesja >> t.parametry >> t.wartosc >> t.typ;
    a.endStructure();
    return a;
}

// Czeka na okienko systemu z prośbą o hasło do sejfu
class CzekanieNaZgode : public QObject {
    Q_OBJECT

public:
    bool czekaj(const QString& okienko)
    {
        if (okienko == "/") return true;   // sejf nie musi o nic pytać
        QDBusConnection szyna = QDBusConnection::sessionBus();
        szyna.connect("org.freedesktop.secrets", okienko, "org.freedesktop.Secret.Prompt", "Completed", this,
                      SLOT(koniec(bool, QDBusVariant)));
        QDBusInterface prosba("org.freedesktop.secrets", okienko, "org.freedesktop.Secret.Prompt", szyna);
        prosba.call("Prompt", QString());
        QTimer::singleShot(120'000, &m_petla, &QEventLoop::quit);
        m_petla.exec();
        return m_zgoda;
    }

public slots:
    void koniec(bool odmowa, const QDBusVariant&)
    {
        m_zgoda = !odmowa;
        m_petla.quit();
    }

private:
    QEventLoop m_petla;
    bool m_zgoda = false;
};

namespace {

class SejfLinuksa : public SejfKluczy {
public:
    explicit SejfLinuksa(const QString& nazwa) : m_cechy{{"program", nazwa}, {"rodzaj", "dane-klientow"}}
    {
        qDBusRegisterMetaType<TajneDBus>();
        qDBusRegisterMetaType<CechyDBus>();
    }

    Wynik odczytaj(QString& tajne, QString* blad) override
    {
        if (!otworz(blad)) return Wynik::Blad;
        const QDBusMessage znalezione = m_usluga->call("SearchItems", QVariant::fromValue(m_cechy));
        if (znalezione.type() != QDBusMessage::ReplyMessage || znalezione.arguments().size() < 2) return niepowodzenie(znalezione, blad);
        QList<QDBusObjectPath> otwarte = qdbus_cast<QList<QDBusObjectPath>>(znalezione.arguments().at(0));
        const auto zamkniete = qdbus_cast<QList<QDBusObjectPath>>(znalezione.arguments().at(1));
        if (otwarte.isEmpty() && zamkniete.isEmpty()) return Wynik::Brak;
        if (otwarte.isEmpty()) {
            if (!odblokuj(zamkniete, blad)) return Wynik::Blad;
            otwarte = zamkniete;
        }
        QDBusInterface wpis(USLUGA, otwarte.first().path(), "org.freedesktop.Secret.Item", QDBusConnection::sessionBus());
        const QDBusMessage odpowiedz = wpis.call("GetSecret", QVariant::fromValue(m_sesja));
        if (odpowiedz.type() != QDBusMessage::ReplyMessage || odpowiedz.arguments().isEmpty()) return niepowodzenie(odpowiedz, blad);
        tajne = QString::fromUtf8(qdbus_cast<TajneDBus>(odpowiedz.arguments().first()).wartosc);
        return Wynik::Jest;
    }

    bool zapisz(const QString& tajne, QString* blad) override
    {
        const QDBusObjectPath domyslny("/org/freedesktop/secrets/aliases/default");
        if (!otworz(blad) || !odblokuj({domyslny}, blad)) return false;
        QDBusInterface sejf(USLUGA, domyslny.path(), "org.freedesktop.Secret.Collection", QDBusConnection::sessionBus());
        const QVariantMap opis{{"org.freedesktop.Secret.Item.Label", "Wypożyczalnia zimowa – klucz do danych klientów"},
                               {"org.freedesktop.Secret.Item.Attributes", QVariant::fromValue(m_cechy)}};
        const QDBusMessage odpowiedz = sejf.call("CreateItem", opis, QVariant::fromValue(TajneDBus{m_sesja, {}, tajne.toUtf8(), "text/plain"}), true);
        if (odpowiedz.type() != QDBusMessage::ReplyMessage || odpowiedz.arguments().size() < 2) {
            niepowodzenie(odpowiedz, blad);
            return false;
        }
        CzekanieNaZgode zgoda;
        QString zapisane;
        if (zgoda.czekaj(qdbus_cast<QDBusObjectPath>(odpowiedz.arguments().at(1)).path()) && odczytaj(zapisane, blad) == Wynik::Jest
            && zapisane == tajne) {
            return true;
        }
        if (blad) *blad = "sejf systemu nie zapisał klucza";
        return false;
    }

private:
    bool otworz(QString* blad)
    {
        if (m_usluga) return true;
        auto usluga = std::make_unique<QDBusInterface>(USLUGA, "/org/freedesktop/secrets", "org.freedesktop.Secret.Service",
                                                       QDBusConnection::sessionBus());
        // „plain”: wartość idzie szyną D-Bus tego użytkownika, bez dodatkowego szyfrowania
        const QDBusMessage odpowiedz = usluga->call("OpenSession", "plain", QVariant::fromValue(QDBusVariant(QString())));
        if (odpowiedz.type() != QDBusMessage::ReplyMessage || odpowiedz.arguments().size() < 2) {
            niepowodzenie(odpowiedz, blad);
            return false;
        }
        m_sesja = qdbus_cast<QDBusObjectPath>(odpowiedz.arguments().at(1));
        m_usluga = std::move(usluga);
        return true;
    }

    bool odblokuj(const QList<QDBusObjectPath>& co, QString* blad)
    {
        const QDBusMessage odpowiedz = m_usluga->call("Unlock", QVariant::fromValue(co));
        CzekanieNaZgode zgoda;
        if (odpowiedz.type() == QDBusMessage::ReplyMessage && odpowiedz.arguments().size() >= 2
            && zgoda.czekaj(qdbus_cast<QDBusObjectPath>(odpowiedz.arguments().at(1)).path())) {
            return true;
        }
        if (blad) *blad = "sejf systemu jest zamknięty";
        return false;
    }

    static Wynik niepowodzenie(const QDBusMessage& odpowiedz, QString* blad)
    {
        if (blad) *blad = "sejf systemu (Secret Service, np. GNOME Keyring) nie działa: " + odpowiedz.errorMessage();
        return Wynik::Blad;
    }

    static inline const QString USLUGA = "org.freedesktop.secrets";
    CechyDBus m_cechy;
    QDBusObjectPath m_sesja;
    std::unique_ptr<QDBusInterface> m_usluga;
};

using SejfSystemu = SejfLinuksa;

}  // namespace

#include "sejf_kluczy.moc"

#endif

std::unique_ptr<SejfKluczy> SejfKluczy::systemowy(const QString& nazwa)
{
    return std::make_unique<SejfSystemu>(nazwa);
}
