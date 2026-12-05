# Baza danych na serwerze (Supabase)

Serwer to wspólny stan całej sieci: gdzie jest który sprzęt, otwarte wypożyczenia (żeby zwrot mógł
przyjąć inny oddział), zamówienia między oddziałami i log operacji. Każdy oddział pracuje lokalnie
na plikach i wysyła tu operacje z kolejki, gdy ma internet.

| Plik | Co robi |
|---|---|
| `schema.sql` | tworzy tabele, widoki, trigger i zabezpieczenia |
| `dane_przykladowe.sql` | 3 oddziały, 20 sztuk sprzętu, wypożyczenia (w tym jedno po terminie), zamówienie |
| `reset.sql` | usuwa wszystko – do postawienia bazy od nowa |

W danych przykładowych sprzęt w **ZAKOPANEM** ma UID prawdziwych naklejek z testu czytnika,
więc można go od razu skanować.

## Tabele

| Tabela | Zawartość |
|---|---|
| `oddzialy` | ID (`ZAKOPANE`), nazwa, adres |
| `sprzet` | UID naklejki, typ, nazwa, cechy (JSON: długość, rozmiar, DIN), oddział macierzysty, aktualna lokalizacja, stan |
| `wypozyczenia` | ID, oddział, klient (imię, nazwisko, telefon), od – do, kaucja, status |
| `pozycje_wypozyczenia` | sztuki w wypożyczeniu: UID, cena, data i oddział zwrotu, kara |
| `zamowienia` | sprzęt zamówiony z innego oddziału: skąd, dokąd, status, dopłata |
| `operacje` | log wszystkich operacji wysłanych z kolejki |

| Widok | Zawartość |
|---|---|
| `dostepnosc` | ile sztuk danego typu i rozmiaru jest dostępnych w każdym oddziale |
| `przeterminowane` | otwarte wypożyczenia po terminie, z liczbą dni spóźnienia |

Dozwolone wartości:

- typ sprzętu: `narty`, `snowboard`, `buty`, `kask`, `kijki`
- stan sprzętu: `dostepny`, `wypozyczony`, `w_transporcie`, `w_serwisie`, `uszkodzony`, `zgubiony`
- status wypożyczenia: `otwarte`, `zamkniete`
- status zamówienia: `nowe`, `wyslane`, `dostarczone`, `anulowane`
- typ operacji: `wypozyczenie`, `zwrot`, `przedluzenie`, `nowy_sprzet`, `zmiana_stanu`, `zamowienie`, `wyslanie`, `dostawa`

Pilnuje tego sama baza:

- UID to wielkie litery HEX (tak jak wysyła czytnik)
- ta sama sztuka nie może być w dwóch niezwróconych wypożyczeniach naraz
- `zmieniono` ustawia się samo przy każdej zmianie

**ID nadaje aplikacja**, nie baza (np. `ZAKOPANE-000123`, `ZAKOPANE-OP-000456`). Dzięki temu
operacja zapisana offline ma ID od razu, a ponowne wysłanie jej z kolejki nie tworzy duplikatu.

## Zakładanie bazy

1. **supabase.com** → zaloguj się (np. przez GitHuba) → **New project**.
   Nazwa np. `wypozyczalnia`, region **Central EU (Frankfurt)**, plan **Free**. Hasło do bazy zapisz.
2. **SQL Editor** → **New query** → wklej całe `schema.sql` → **Run**.
3. Nowe zapytanie → wklej `dane_przykladowe.sql` → **Run**.
4. **Table Editor** – powinny być tabele z danymi.
5. **Project Settings → API Keys** – skopiuj:
   - **Project URL** → do `app/config.txt` jako `serwer_url`
   - **klucz publiczny** (`Publishable key`, albo `anon` w starszym widoku) → do `app/secrets.txt` jako `supabase_klucz`

   Klucza `secret` / `service_role` nie używamy w aplikacji.

Darmowy projekt **usypia się po 7 dniach bez użycia** – odwiesza się go w panelu jednym
kliknięciem. Zrobić to dzień przed prezentacją.

Postawienie bazy od nowa: `reset.sql`, potem `schema.sql` i `dane_przykladowe.sql`.

## Test z terminala

Podstawić swój adres i klucz:

```bash
curl "https://TWOJ-PROJEKT.supabase.co/rest/v1/dostepnosc?select=*" -H "apikey: TWOJ_KLUCZ"
```

Powinna przyjść lista dostępnego sprzętu w JSON.

## Zapytania dla aplikacji (REST)

Każde zapytanie ma nagłówek `apikey: <klucz>`, a zapytania z treścią także
`Content-Type: application/json`.

| Co | Metoda | Adres |
|---|---|---|
| Sztuka po UID | GET | `/rest/v1/sprzet?uid=eq.04A1B2C3` |
| Sprzęt w oddziale | GET | `/rest/v1/sprzet?lokalizacja=eq.ZAKOPANE` |
| Dostępność w sieci | GET | `/rest/v1/dostepnosc?typ=eq.buty&rozmiar=eq.42` |
| Przeterminowane | GET | `/rest/v1/przeterminowane` |
| Otwarte wypożyczenie sztuki | GET | `/rest/v1/pozycje_wypozyczenia?uid=eq.04A1B2C3&data_zwrotu=is.null&select=*,wypozyczenia(*)` |
| Zmiana stanu / lokalizacji | PATCH | `/rest/v1/sprzet?uid=eq.04A1B2C3` z `{"stan":"dostepny","lokalizacja":"SZCZYRK"}` |
| Nowy sprzęt / wypożyczenie | POST | `/rest/v1/sprzet`, `/rest/v1/wypozyczenia`, `/rest/v1/pozycje_wypozyczenia` |
| Wysłanie operacji z kolejki | POST | `/rest/v1/operacje` z nagłówkiem `Prefer: resolution=ignore-duplicates` |

Dzięki `Prefer: resolution=ignore-duplicates` operację z kolejki można wysłać kilka razy
(np. gdy zerwie się połączenie) – zapisze się tylko raz.
