// Czytnik NFC dla wypożyczalni sprzętu zimowego
// Sprzęt: ESP32-C6 Super Mini + Elechouse PN532 NFC Module V3 (I2C, adres 0x24)
//
// Czytnik tylko odczytuje UID tagu i wysyła go do komputera przez USB.
// Cała logika (wypożyczenie / zwrot) jest w aplikacji na PC.
//
// Protokół (115200 baud, jedna wiadomość = jedna linia zakończona '\n'):
//   ESP -> PC:  READY             czytnik gotowy
//               TAG:04A1B2C3      odczytany tag (UID w HEX, wielkie litery)
//               ERR:NO_PN532      brak komunikacji z PN532 (czytnik sam próbuje dalej)
//               INFO:...          informacje dodatkowe (aplikacja może je pomijać)
//   PC -> ESP:  PING              ESP odpowiada PONG (sprawdzenie, czy to nasz czytnik)
//
// Dioda RGB WS2812B na GPIO8 (ta na płytce Super Mini; zewnętrzną można podłączyć równolegle –
// DIN do GPIO8, zasilanie z 3V3, nie z 5 V):
//   żółta  – uruchamianie PN532
//   zielona (słaba) – czytnik gotowy
//   3 niebieskie mignięcia – odczytano nowy tag
//   czerwona – brak komunikacji z PN532
//
// Buzzer aktywny na GPIO5 (+ do GPIO5, – do GND):
//   krótki pisk – odczytano nowy tag
//   długi pisk  – PN532 przestał odpowiadać (raz, nie przy każdej próbie)

#include <Wire.h>
#include <Adafruit_PN532.h>

// Piny I2C
const int PIN_SDA = 20;   // na PN532 opisany jako SDA / TXD
const int PIN_SCL = 19;   // na PN532 opisany jako SCL / RXD
const int PIN_IRQ = 18;

// RSTO z PN532 (podłączony do GPIO14) to WYJŚCIE układu, nie wejście resetu,
// więc go nie używamy. Biblioteka wymaga pinu resetu i ustawia go jako wyjście –
// dajemy GPIO4. Jeśli połączyć z nim pad RSTPDN płytki PN532, biblioteka
// będzie resetować PN532 przy każdym starcie (wyjście z każdego zawieszenia).
const int PIN_RESET_NIEUZYWANY = 4;

// Dioda WS2812B i jasność kolorów (0–255; mała, żeby nie oślepiała i nie brała dużo prądu)
const int PIN_DIODY = 8;
const int PIN_BUZZERA = 5;
const unsigned long PISK_TAG_MS = 200;
const unsigned long PISK_BLAD_MS = 400;
// Buzzer włączany i wyłączany PWM-em zamiast stałego napięcia – niższy i cichszy dźwięk
// niż fabryczny pisk aktywnego buzzera (efekt zależy od egzemplarza)
const uint32_t PWM_BUZZERA_HZ = 600;
const uint8_t PWM_ROZDZIELCZOSC = 8;           // wypełnienie 0–255
const uint32_t PWM_WYPELNIENIE = 128;          // 50%
const uint8_t JASNOSC = 24;
const unsigned long MIGNIECIE_MS = 200;   // jedno niebieskie mignięcie po odczycie tagu
const unsigned long PRZERWA_MS = 200;     // przerwa między mignięciami
const int LICZBA_MIGNIEC = 3;

// Ten sam tag jest ignorowany, dopóki leży przy czytniku
// i jeszcze przez tyle milisekund po zabraniu go.
const unsigned long BLOKADA_MS = 2500;

// Jak długo jeden odczyt czeka na tag (ms). Krótko, żeby pętla reagowała na PING.
const uint16_t CZAS_ODCZYTU_MS = 100;

// Co ile ms (gdy nie ma tagu) sprawdzamy, czy PN532 nadal odpowiada
const unsigned long CO_ILE_SPRAWDZAC_MS = 5000;

// Co ile ms ponawiamy uruchomienie PN532, gdy nie odpowiada
const unsigned long PONOW_PO_MS = 2000;

Adafruit_PN532 nfc(PIN_IRQ, PIN_RESET_NIEUZYWANY, &Wire);

String ostatniUid = "";
unsigned long ostatnioWidziany = 0;
unsigned long ostatnieSprawdzenie = 0;
String polecenie = "";
int poziomSDA = 1;   // stan linii I2C zmierzony przy ostatnim odblokowaniu
int poziomSCL = 1;

// --- Dioda ---
enum Kolor { WYLACZONA, ZOLTY, ZIELONY, NIEBIESKI, CZERWONY };
Kolor kolorDiody = WYLACZONA;
Kolor kolorStanu = WYLACZONA;   // kolor, do którego dioda wraca po mignięciach
bool miga = false;
unsigned long poczatekMigania = 0;

void ustawDiode(Kolor kolor)
{
    if (kolor == kolorDiody) {
        return;   // zapis do diody tylko przy zmianie
    }
    kolorDiody = kolor;
    switch (kolor) {
    case ZOLTY:     rgbLedWrite(PIN_DIODY, JASNOSC, JASNOSC / 2, 0); break;
    case ZIELONY:   rgbLedWrite(PIN_DIODY, 0, JASNOSC / 3, 0); break;   // stan spoczynku – słabiej
    case NIEBIESKI: rgbLedWrite(PIN_DIODY, 0, 0, JASNOSC * 4); break;   // mignięcie – wyraźnie
    case CZERWONY:  rgbLedWrite(PIN_DIODY, JASNOSC, 0, 0); break;
    default:        rgbLedWrite(PIN_DIODY, 0, 0, 0); break;
    }
}

// --- Buzzer (aktywny, sterowany PWM) ---
bool piszczy = false;
unsigned long koniecPisku = 0;

void piszcz(unsigned long ms)
{
    ledcWrite(PIN_BUZZERA, PWM_WYPELNIENIE);
    piszczy = true;
    koniecPisku = millis() + ms;
}

// Wyłączenie buzzera po czasie, bez blokowania pętli
void odswiezBuzzer()
{
    if (piszczy && (long)(millis() - koniecPisku) >= 0) {
        ledcWrite(PIN_BUZZERA, 0);
        piszczy = false;
    }
}

// Stan czytnika – dioda świeci tym kolorem, gdy nie miga
void ustawStan(Kolor kolor)
{
    if (kolor == CZERWONY && kolorStanu != CZERWONY) {
        piszcz(PISK_BLAD_MS);   // tylko przy przejściu w błąd
    }
    kolorStanu = kolor;
    if (!miga) {
        ustawDiode(kolor);
    }
}

void mignij()
{
    miga = true;
    poczatekMigania = millis();
    ustawDiode(NIEBIESKI);
}

// Mignięcia (niebieski / zgaszona) bez blokowania pętli, potem powrót do koloru stanu
void odswiezDiode()
{
    if (!miga) {
        return;
    }
    const unsigned long okres = MIGNIECIE_MS + PRZERWA_MS;
    const unsigned long minelo = millis() - poczatekMigania;
    if (minelo >= LICZBA_MIGNIEC * okres - PRZERWA_MS) {
        miga = false;
        ustawDiode(kolorStanu);
        return;
    }
    ustawDiode(minelo % okres < MIGNIECIE_MS ? NIEBIESKI : WYLACZONA);
}

String uidNaTekst(uint8_t* uid, uint8_t dlugosc)
{
    String tekst = "";
    for (uint8_t i = 0; i < dlugosc; i++) {
        if (uid[i] < 0x10) {
            tekst += "0";
        }
        tekst += String(uid[i], HEX);
    }
    tekst.toUpperCase();
    return tekst;
}

void obsluzPolecenia()
{
    while (Serial.available() > 0) {
        char znak = Serial.read();
        if (znak == '\n' || znak == '\r') {
            if (polecenie == "PING") {
                Serial.println("PONG");
            }
            polecenie = "";
        } else if (polecenie.length() < 32) {
            polecenie += znak;
        }
    }
}

// Czekanie, w trakcie którego ESP dalej odpowiada na PING
void czekaj(unsigned long ms)
{
    unsigned long start = millis();
    while (millis() - start < ms) {
        obsluzPolecenia();
        odswiezDiode();
        odswiezBuzzer();
        delay(10);
    }
}

// Odblokowanie magistrali I2C.
// Gdy ESP zrestartuje się w trakcie rozmowy z PN532, układ potrafi zostać
// z linią SDA trzymaną w stanie niskim i nie odpowiada na nic. Podajemy wtedy
// do 9 impulsów zegara, aż puści linię, i kończymy transmisję warunkiem STOP.
void odblokujI2C()
{
    Wire.end();

    // Stan linii, gdy ESP ich nie steruje: 0 = linię trzyma PN532
    pinMode(PIN_SDA, INPUT_PULLUP);
    pinMode(PIN_SCL, INPUT_PULLUP);
    delayMicroseconds(50);
    poziomSDA = digitalRead(PIN_SDA);
    poziomSCL = digitalRead(PIN_SCL);

    pinMode(PIN_SCL, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_SCL, HIGH);
    delayMicroseconds(10);

    int impulsy = 0;
    while (digitalRead(PIN_SDA) == LOW && impulsy < 9) {
        digitalWrite(PIN_SCL, LOW);
        delayMicroseconds(10);
        digitalWrite(PIN_SCL, HIGH);
        delayMicroseconds(10);
        impulsy++;
    }

    // Warunek STOP: SDA z niskiego na wysoki przy wysokim SCL
    digitalWrite(PIN_SCL, LOW);
    pinMode(PIN_SDA, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_SDA, LOW);
    delayMicroseconds(10);
    digitalWrite(PIN_SCL, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_SDA, HIGH);
    delayMicroseconds(10);

    pinMode(PIN_SDA, INPUT);
    pinMode(PIN_SCL, INPUT);

    if (impulsy > 0) {
        Serial.print("INFO:odblokowano I2C, impulsy: ");
        Serial.println(impulsy);
    }

    Wire.setPins(PIN_SDA, PIN_SCL);
}

// Wyprowadzenie PN532 z niedokończonego polecenia (np. po restarcie ESP w trakcie odczytu).
// Ramka ACK wysłana przez ESP przerywa bieżące polecenie PN532 (dokumentacja PN532),
// a odczyt opróżnia odpowiedź, która mogła na nas czekać.
// Zwraca wynik sprawdzenia adresu: 0 = PN532 odpowiada na I2C.
int przywrocPN532()
{
    const uint8_t ADRES = 0x24;
    const uint8_t RAMKA_ACK[6] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00};

    Wire.begin();

    // PN532 w uśpieniu budzi się na swój adres – pierwsza próba może nie zostać potwierdzona
    int adres = -1;
    for (int i = 0; i < 3; i++) {
        Wire.beginTransmission(ADRES);
        adres = Wire.endTransmission();
        if (adres == 0) {
            break;
        }
        delay(5);
    }

    Wire.beginTransmission(ADRES);
    Wire.write(RAMKA_ACK, sizeof(RAMKA_ACK));
    Wire.endTransmission();
    delay(5);

    Wire.requestFrom(ADRES, (uint8_t)32);
    while (Wire.available() > 0) {
        Wire.read();
    }
    delay(5);
    return adres;
}

// Uruchamia PN532; jeśli nie odpowiada – próbuje do skutku
void uruchomPN532()
{
    ustawStan(ZOLTY);
    while (true) {
        odblokujI2C();
        int adres = przywrocPN532();
        nfc.begin();
        uint32_t wersja = nfc.getFirmwareVersion();
        if (wersja != 0) {
            Serial.print("INFO:PN532 firmware ");
            Serial.print((wersja >> 16) & 0xFF);
            Serial.print(".");
            Serial.println((wersja >> 8) & 0xFF);
            break;
        }
        Serial.println("ERR:NO_PN532");
        ustawStan(CZERWONY);
        // 0 = PN532 potwierdza adres, 2 = brak odpowiedzi na adres, inne = błąd magistrali
        Serial.print("INFO:I2C 0x24 wynik ");
        Serial.print(adres);
        Serial.print(", SDA ");
        Serial.print(poziomSDA);
        Serial.print(", SCL ");
        Serial.println(poziomSCL);
        if (poziomSCL == 0) {
            // PN532 zawiesił się, trzymając zegar – pomaga tylko odcięcie zasilania
            Serial.println("INFO:PN532 zawieszony (trzyma SCL) - odlacz i podlacz czytnik");
        }
        czekaj(PONOW_PO_MS);
    }

    nfc.SAMConfig();   // normalny tryb odczytu tagów
    ostatnieSprawdzenie = millis();
    ustawStan(ZIELONY);
    Serial.println("READY");
}

// Czy PN532 odpowiada. Dwie próby, bo pierwsza może trafić
// na niedokończone wcześniejsze polecenie odczytu.
bool pn532Odpowiada()
{
    if (nfc.getFirmwareVersion() != 0) {
        return true;
    }
    return nfc.getFirmwareVersion() != 0;
}

void setup()
{
    ledcAttach(PIN_BUZZERA, PWM_BUZZERA_HZ, PWM_ROZDZIELCZOSC);
    ledcWrite(PIN_BUZZERA, 0);
    Serial.begin(115200);

    // Czekamy chwilę na otwarcie portu po stronie PC (max 2 s)
    unsigned long start = millis();
    while (!Serial && millis() - start < 2000) {
        delay(10);
    }

    Wire.setPins(PIN_SDA, PIN_SCL);
    uruchomPN532();
}

void loop()
{
    obsluzPolecenia();
    odswiezDiode();
    odswiezBuzzer();

    uint8_t uid[10];
    uint8_t dlugosc = 0;
    bool jestTag = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &dlugosc, CZAS_ODCZYTU_MS);

    if (!jestTag) {
        // Co jakiś czas sprawdzamy, czy PN532 się nie zawiesił
        if (millis() - ostatnieSprawdzenie > CO_ILE_SPRAWDZAC_MS) {
            ostatnieSprawdzenie = millis();
            if (!pn532Odpowiada()) {
                Serial.println("ERR:NO_PN532");
                ustawStan(CZERWONY);
                uruchomPN532();
            }
        }
        return;
    }

    String tekst = uidNaTekst(uid, dlugosc);
    unsigned long teraz = millis();
    ostatnieSprawdzenie = teraz;   // tag odczytany = PN532 działa

    // Ten sam tag wciąż przy czytniku albo przyłożony ponownie zaraz po zabraniu
    if (tekst == ostatniUid && teraz - ostatnioWidziany < BLOKADA_MS) {
        ostatnioWidziany = teraz;
        return;
    }

    ostatniUid = tekst;
    ostatnioWidziany = teraz;

    Serial.print("TAG:");
    Serial.println(tekst);
    mignij();
    piszcz(PISK_TAG_MS);
}
