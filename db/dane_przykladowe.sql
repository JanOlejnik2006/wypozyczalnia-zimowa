-- =====================================================================
--  Przykładowe dane do testów i prezentacji
--  Uruchamiać PO schema.sql.  Wszystkie osoby i telefony są fikcyjne.
--
--  Sprzęt w ZAKOPANEM ma UID prawdziwych naklejek z testu czytnika,
--  więc można go od razu skanować. Sprzęt w innych oddziałach ma
--  fikcyjne UID zaczynające się od F0.
--  Daty liczone względem "teraz", więc dane są zawsze aktualne.
-- =====================================================================

insert into oddzialy (id, nazwa, adres) values
    ('ZAKOPANE', 'Zakopane – Krupówki', 'ul. Krupówki 1, Zakopane'),
    ('SZCZYRK',  'Szczyrk – Centrum',   'ul. Beskidzka 10, Szczyrk'),
    ('KARPACZ',  'Karpacz – Wang',      'ul. Konstytucji 3 Maja 5, Karpacz');


-- ---------------------------------------------------------------------
-- Sprzęt z prawdziwymi naklejkami (ZAKOPANE)
-- ---------------------------------------------------------------------
insert into sprzet (uid, typ, nazwa, cechy, oddzial_macierzysty, lokalizacja, stan) values
    ('6CB3DC42', 'narty',     'Narty allmountain 170',   '{"dlugosc": 170, "din": 8}',  'ZAKOPANE', 'ZAKOPANE', 'wypozyczony'),
    ('F2F0D56A', 'narty',     'Narty slalom 160',        '{"dlugosc": 160, "din": 6}',  'ZAKOPANE', 'ZAKOPANE', 'dostepny'),
    ('62DFBD6A', 'snowboard', 'Snowboard freeride 155',  '{"dlugosc": 155}',            'ZAKOPANE', 'ZAKOPANE', 'dostepny'),
    ('829BE36A', 'snowboard', 'Snowboard park 150',      '{"dlugosc": 150}',            'ZAKOPANE', 'ZAKOPANE', 'dostepny'),
    ('A214986A', 'buty',      'Buty narciarskie 42',     '{"rozmiar": 42}',             'ZAKOPANE', 'ZAKOPANE', 'wypozyczony'),
    ('22EED56A', 'buty',      'Buty narciarskie 44',     '{"rozmiar": 44}',             'ZAKOPANE', 'ZAKOPANE', 'dostepny'),
    ('9234E26A', 'buty',      'Buty snowboardowe 40',    '{"rozmiar": 40}',             'ZAKOPANE', 'ZAKOPANE', 'dostepny'),
    ('D0AC75E7', 'kask',      'Kask M',                  '{"rozmiar": "M"}',            'ZAKOPANE', 'ZAKOPANE', 'dostepny'),
    ('3239C16A', 'kask',      'Kask L',                  '{"rozmiar": "L"}',            'ZAKOPANE', 'ZAKOPANE', 'w_serwisie'),
    ('9265786A', 'kijki',     'Kijki 120',               '{"dlugosc": 120}',            'ZAKOPANE', 'ZAKOPANE', 'dostepny'),
    ('0CC3B042', 'kijki',     'Kijki 130',               '{"dlugosc": 130}',            'ZAKOPANE', 'ZAKOPANE', 'dostepny');


-- ---------------------------------------------------------------------
-- Sprzęt w innych oddziałach (fikcyjne UID)
-- ---------------------------------------------------------------------
insert into sprzet (uid, typ, nazwa, cechy, oddzial_macierzysty, lokalizacja, stan) values
    ('F0000001', 'narty',     'Narty allmountain 165',   '{"dlugosc": 165, "din": 7}',  'SZCZYRK', 'SZCZYRK', 'dostepny'),
    ('F0000002', 'narty',     'Narty allmountain 175',   '{"dlugosc": 175, "din": 9}',  'SZCZYRK', 'SZCZYRK', 'wypozyczony'),
    ('F0000003', 'buty',      'Buty narciarskie 42',     '{"rozmiar": 42}',             'SZCZYRK', 'SZCZYRK', 'dostepny'),
    ('F0000004', 'buty',      'Buty narciarskie 43',     '{"rozmiar": 43}',             'SZCZYRK', 'SZCZYRK', 'wypozyczony'),
    ('F0000005', 'kask',      'Kask M',                  '{"rozmiar": "M"}',            'SZCZYRK', 'SZCZYRK', 'dostepny'),
    ('F0000006', 'snowboard', 'Snowboard allmountain 158', '{"dlugosc": 158}',          'KARPACZ', 'KARPACZ', 'dostepny'),
    ('F0000007', 'buty',      'Buty snowboardowe 42',    '{"rozmiar": 42}',             'KARPACZ', 'KARPACZ', 'dostepny'),
    ('F0000008', 'kijki',     'Kijki 125',               '{"dlugosc": 125}',            'KARPACZ', 'ZAKOPANE', 'dostepny'),  -- oddany w Zakopanem
    ('F0000009', 'narty',     'Narty slalom 155',        '{"dlugosc": 155, "din": 5}',  'KARPACZ', 'ZAKOPANE', 'w_transporcie');


-- ---------------------------------------------------------------------
-- Wypożyczenia
-- ---------------------------------------------------------------------
insert into wypozyczenia (id, oddzial, klient_imie, klient_nazwisko, klient_telefon, data_od, data_do, kaucja, status) values
    -- otwarte, w terminie – do pokazania zwrotu skanem prawdziwych naklejek
    ('ZAKOPANE-000001', 'ZAKOPANE', 'Anna',  'Testowa',     '500100200', now() - interval '1 day',  now() + interval '2 days', 300, 'otwarte'),
    -- otwarte, PO TERMINIE – do pokazania kar
    ('SZCZYRK-000001',  'SZCZYRK',  'Piotr', 'Przykładowy', '500300400', now() - interval '6 days', now() - interval '2 days', 400, 'otwarte'),
    -- zamknięte – historia
    ('KARPACZ-000001',  'KARPACZ',  'Ewa',   'Fikcyjna',    '500500600', now() - interval '10 days', now() - interval '8 days', 200, 'zamkniete');

insert into pozycje_wypozyczenia (wypozyczenie_id, uid, cena, data_zwrotu, oddzial_zwrotu, kara) values
    ('ZAKOPANE-000001', '6CB3DC42', 120, null, null, 0),
    ('ZAKOPANE-000001', 'A214986A',  60, null, null, 0),
    ('SZCZYRK-000001',  'F0000002', 160, null, null, 0),
    ('SZCZYRK-000001',  'F0000004',  80, null, null, 0),
    ('KARPACZ-000001',  'F0000008',  30, now() - interval '8 days', 'ZAKOPANE', 0);


-- ---------------------------------------------------------------------
-- Zamówienie między oddziałami
-- ---------------------------------------------------------------------
insert into zamowienia (id, uid, z_oddzialu, do_oddzialu, status, doplata) values
    ('ZAKOPANE-Z-000001', 'F0000009', 'KARPACZ', 'ZAKOPANE', 'wyslane', 50);


-- ---------------------------------------------------------------------
-- Log operacji
-- ---------------------------------------------------------------------
insert into operacje (id_operacji, oddzial, typ, uid, czas, dane) values
    ('KARPACZ-OP-000001',  'KARPACZ',  'wypozyczenie', 'F0000008', now() - interval '10 days', '{"wypozyczenie": "KARPACZ-000001"}'),
    ('ZAKOPANE-OP-000001', 'ZAKOPANE', 'zwrot',        'F0000008', now() - interval '8 days',  '{"wypozyczenie": "KARPACZ-000001"}'),
    ('SZCZYRK-OP-000001',  'SZCZYRK',  'wypozyczenie', 'F0000002', now() - interval '6 days',  '{"wypozyczenie": "SZCZYRK-000001"}'),
    ('SZCZYRK-OP-000002',  'SZCZYRK',  'wypozyczenie', 'F0000004', now() - interval '6 days',  '{"wypozyczenie": "SZCZYRK-000001"}'),
    ('ZAKOPANE-OP-000002', 'ZAKOPANE', 'wypozyczenie', '6CB3DC42', now() - interval '1 day',   '{"wypozyczenie": "ZAKOPANE-000001"}'),
    ('ZAKOPANE-OP-000003', 'ZAKOPANE', 'wypozyczenie', 'A214986A', now() - interval '1 day',   '{"wypozyczenie": "ZAKOPANE-000001"}'),
    ('ZAKOPANE-OP-000004', 'ZAKOPANE', 'zamowienie',   'F0000009', now() - interval '3 hours', '{"zamowienie": "ZAKOPANE-Z-000001"}'),
    ('KARPACZ-OP-000002',  'KARPACZ',  'wyslanie',     'F0000009', now() - interval '1 hour',  '{"zamowienie": "ZAKOPANE-Z-000001"}');
