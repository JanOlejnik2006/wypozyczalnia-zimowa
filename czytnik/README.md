# Czytnik NFC – ESP32-C6 + PN532

## Sprzęt

- ESP32-C6 Super Mini (przyklejony do tyłu PN532)
- Elechouse PN532 NFC Module V3
- Tagi 13,56 MHz (ISO14443A: MIFARE Classic, NTAG21x)
- Obudowa: modele w `obudowa/`, zdjęcia w `obudowa/zdjecia/`

## Ustawienia PN532

- Interfejs **I2C**: przełącznik DIP **1 = ON, 2 = OFF** (po zmianie odłączyć i podłączyć zasilanie)
- Adres I2C: **0x24**

## Połączenia

| PN532 | ESP32-C6 | Uwagi |
|---|---|---|
| GND | GND | |
| VCC | 3V3 | nie 5 V – linie I2C muszą być na 3,3 V |
| SDA (na spodzie: TXD) | GPIO20 | |
| SCL (na spodzie: RXD) | GPIO19 | |
| IRQ | GPIO18 | |
| RSTO | GPIO14 | wyjście PN532 – program go nie używa, można odłączyć |

GPIO4 to pin resetu PN532 w programie – na razie niepodłączony. Można do niego podłączyć tylko pad
RSTPDN z PN532 (patrz niżej), nic innego.

## Protokół (USB, 115200 baud, linie zakończone `\n`)

| Kierunek | Wiadomość | Znaczenie |
|---|---|---|
| ESP → PC | `READY` | czytnik gotowy |
| ESP → PC | `TAG:04A1B2C3` | odczytany tag, UID w HEX |
| ESP → PC | `ERR:NO_PN532` | brak komunikacji z PN532 – czytnik sam ponawia próbę co ok. 2 s, potem znowu `READY` |
| ESP → PC | `INFO:...` | informacje dodatkowe, aplikacja może pomijać |
| PC → ESP | `PING` | ESP odpowiada `PONG` (także w czasie błędu) |

Ten sam tag jest wysyłany tylko raz – dopóki leży przy czytniku i jeszcze 2,5 s po zabraniu.

## Gdy czytnik zgłasza `ERR:NO_PN532`

Czytnik sam pilnuje PN532: co 5 s sprawdza, czy odpowiada, a jeśli nie – odblokowuje magistralę I2C
i uruchamia go od nowa. Po każdym błędzie wysyła diagnostykę:

```
ERR:NO_PN532
INFO:I2C 0x24 wynik 5, SDA 1, SCL 0
INFO:PN532 zawieszony (trzyma SCL) - odlacz i podlacz czytnik
```

| Diagnostyka | Znaczenie |
|---|---|
| `wynik 0` | PN532 odpowiada na swój adres I2C |
| `wynik 2` | PN532 nie odpowiada – sprawdzić przewody i przełączniki DIP |
| `wynik 5` | przekroczony czas na magistrali |
| `SDA 0` | PN532 trzyma linię danych – czytnik odblokowuje to sam (`INFO:odblokowano I2C`) |
| `SCL 0` | PN532 zawiesił się, trzymając zegar – **pomaga tylko odłączenie i podłączenie czytnika** |

Zawieszenie z `SCL 0` może się zdarzyć, gdy ESP zrestartuje się w trakcie rozmowy z PN532.
Otwarcie portu restartuje ESP, a ryzyko jest większe, gdy na czytniku leży tag – dlatego
**przy uruchamianiu aplikacji nie trzymać tagu na czytniku**.

Trwałe rozwiązanie (wymaga lutowania): pad **RSTPDN** na płytce PN532 połączyć z **GPIO4** –
program już używa GPIO4 jako pinu resetu, więc przy każdym starcie zresetuje PN532.

## Wgrywanie (arduino-cli)

Jednorazowo:

```bash
brew install arduino-cli
arduino-cli config init
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32
arduino-cli lib install "Adafruit PN532"
```

Kompilacja i wgranie (port sprawdzić przez `arduino-cli board list`):

```bash
arduino-cli compile --fqbn esp32:esp32:esp32c6:CDCOnBoot=cdc czytnik/czytnik_nfc
arduino-cli upload  --fqbn esp32:esp32:esp32c6:CDCOnBoot=cdc -p /dev/cu.usbmodemXXXX czytnik/czytnik_nfc
arduino-cli monitor -p /dev/cu.usbmodemXXXX -c baudrate=115200
```

`CDCOnBoot=cdc` jest konieczne – bez tego `Serial` nie idzie przez USB.
W Arduino IDE to samo ustawienie to **Tools → USB CDC On Boot → Enabled**.

Jeśli wgrywanie się nie udaje: przytrzymać **BOOT**, nacisnąć i puścić **RESET**, puścić **BOOT**, wgrać ponownie.
