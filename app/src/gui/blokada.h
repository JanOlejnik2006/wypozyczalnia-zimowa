// Pilnuje bezczynności: po kilku minutach bez myszy, klawiatury i skanów prosi o zablokowanie programu, żeby nikt nie
// zajrzał do danych klientów, gdy obsługa odejdzie od lady. Ile minut – w cenniku, zakładka Zasady (0 = wyłączone).

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <functional>

class Blokada : public QObject {
    Q_OBJECT

public:
    // czas – po ilu milisekundach bez ruchu; 0 = nigdy
    explicit Blokada(const std::function<qint64()>& czas, QObject* rodzic = nullptr);

    void ruch();       // np. skan – nie jest zdarzeniem myszy ani klawiatury
    void sprawdz();    // woła zegar co kilka sekund

    bool eventFilter(QObject* obiekt, QEvent* zdarzenie) override;

signals:
    void bezczynnosc();

private:
    std::function<qint64()> m_czas;
    QElapsedTimer m_odRuchu;
};
