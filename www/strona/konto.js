// Rezerwacja (/rezerwacja) i konto klienta (/konto). Ceny, dostępność i zasady sprawdza serwer, tu jest tylko ich widok.

import { $, dane, dzienSlownie, el, godziny, ileDni, krotko, opisRzeczy, pobierz, rysunek, stan, telefon, wyborTerminu, wyslij, zapisz, zl } from './strona.js';
import { dodajKlucz, kluczeDostepu, przyciskLogowania } from './passkey.js';

const STATUSY = { nowa: 'czeka na odbiór', odebrana: 'odebrana', anulowana: 'anulowana', nieodebrana: 'nieodebrana' };
const nazwaOddzialu = id => dane.oddzialy.find(o => o.id === id)?.nazwa || id;
const pokaz = (...tresc) => { $('widok').replaceChildren(...tresc); scrollTo(0, 0); document.querySelector('h1')?.focus({ preventScroll: true }); };
const tytul = tekst => el('div', { className: 'tytul' }, el('h1', { tabIndex: -1 }, tekst));

async function mojeKonto() {
  const odpowiedz = await fetch('/api/konto');
  const wynik = await odpowiedz.json();
  if (!odpowiedz.ok) throw new Error(wynik.blad);
  return wynik.konto;
}

// Formularz: pola [nazwa, etykieta, opcje inputa]; wyslano dostaje wpisane wartości, a błąd pokazuje się nad przyciskiem
function formularz(pola, napis, wyslano, ...podPolami) {
  const blad = el('p', { className: 'blad', role: 'alert' }), przycisk = el('button', { className: 'glowny' }, napis);
  const f = el('form', { className: 'formularz', onsubmit: async e => {
    e.preventDefault();
    przycisk.disabled = true;
    blad.textContent = '';
    try {
      await wyslano(Object.fromEntries(new FormData(f)));
    } catch (problem) {
      blad.textContent = problem.message;
    }
    przycisk.disabled = false;
  } }, ...pola.map(([name, etykieta, opcje]) => {
    const pole = el('input', { name, required: true, className: opcje.type === 'checkbox' ? '' : 'pole', ...opcje });
    return opcje.type === 'checkbox' ? el('label', {}, pole, etykieta) : el('label', {}, etykieta, pole);
  }), ...podPolami, blad, przycisk);
  return f;
}

const EMAIL = ['email', 'E-mail', { type: 'email', autocomplete: 'username' }];
const haslo = (name, etykieta, nowe) => [name, etykieta, { type: 'password', autocomplete: nowe ? 'new-password' : 'current-password', minLength: nowe ? 10 : 1, maxLength: 200 }];
const daneOsoby = k => [
  ['imie', 'Imię', { autocomplete: 'given-name', maxLength: 50, value: k?.imie || '' }],
  ['nazwisko', 'Nazwisko', { autocomplete: 'family-name', maxLength: 50, value: k?.nazwisko || '' }],
  ['telefon', 'Telefon', { type: 'tel', autocomplete: 'tel', pattern: '\\+?[0-9 \\-]{9,20}', title: 'co najmniej 9 cyfr', value: k?.telefon || '' }],
];

// ------------------------------------------------------------------ logowanie i zakładanie konta

// zalogowany() – co zrobić po zalogowaniu
function logowanie(zalogowany) {
  const dokument = (adres, nazwa) => el('a', { href: adres, target: '_blank' }, nazwa);
  const reset = el('a', { href: '/konto/przypomnij' }, 'Nie pamiętam hasła'), klucz = el('div');
  const zaloguj = formularz([EMAIL, haslo('haslo', 'Hasło')], 'Zaloguj się', async wpisane => {
    try {
      await wyslij('/api/konto/zaloguj', wpisane);
    } catch (problem) {
      if (problem.czekaj) Object.assign(reset, { className: 'glowny', textContent: 'Ustaw nowe hasło' });   // zdejmuje blokadę
      throw problem;
    }
    await zalogowany();
  });
  kluczeDostepu().then(({ dostepne }) => { if (dostepne) klucz.replaceChildren(przyciskLogowania(zalogowany)); });
  const nowe = formularz([...daneOsoby(), EMAIL, haslo('haslo', 'Hasło, co najmniej 10 znaków', true),
    ['zgoda', el('span', {}, 'Mam co najmniej 18 lat i akceptuję ', dokument('/regulamin', 'regulamin')), { type: 'checkbox' }]], 'Załóż konto', async wpisane => {
    const wynik = await wyslij('/api/konto/zaloz', { ...wpisane, zgoda: wpisane.zgoda === 'on' });
    if (wynik.wyslano) nowe.replaceChildren(el('p', { role: 'status' }, `Wysłaliśmy wiadomość na ${wynik.wyslano}. Otwórz link, który w niej jest, a potem wróć tutaj i zaloguj się.`));
    else await zalogowany();
  }, $('rodo').content.cloneNode(true));
  return el('div', { className: 'dwie po-rowno' },
    el('section', { className: 'karta' }, el('h2', {}, 'Mam konto'), zaloguj, el('p', { className: 'przyciski' }, reset), klucz),
    el('section', { className: 'karta' }, el('h2', {}, 'Nowe konto'), nowe));
}

function kontaNieDzialaja() {
  return el('p', { className: 'karta' }, 'Konta i rezerwacje przez stronę teraz nie działają. Zadzwoń, sprawdzimy, co jest wolne: ',
    ...dane.oddzialy.filter(o => o.telefon).flatMap((o, i) => [i ? ', ' : '', krotko(o) + ' ', telefon(o)]), '.');
}

// ------------------------------------------------------------------ rezerwacja

function rezerwacja() {
  if (!stan.koszyk.length) {
    pokaz(tytul('Rezerwacja'), el('p', {}, 'Nie masz jeszcze nic w rezerwacji. Wybierz sprzęt i rozmiar, a potem „Dodaj do rezerwacji”.'),
      el('p', { className: 'przyciski' }, el('a', { className: 'glowny', href: '/stany' }, 'Zobacz, co jest wolne')));
    return;
  }
  const lista = el('div'), oddzialy = el('ul', { className: 'lista' }), zwrot = el('p', { className: 'szary' }), przeszkoda = el('p', { className: 'blad', role: 'status' }), potwierdzenie = el('div');
  const godzina = el('select');
  let konto = null, wycena = null;

  const odswiez = async () => {
    zapisz();
    if (!stan.koszyk.length) return rezerwacja();
    try {
      wycena = await wyslij('/api/wycena', { oddzial: stan.gdzie, od: stan.od || dane.dzis, dni: stan.dni, pozycje: stan.koszyk });
    } catch (problem) {
      lista.replaceChildren(el('p', { className: 'blad', role: 'alert' }, problem.message));
      return;
    }
    // Gdy klient nie wybrał oddziału, a wszystko jest tylko w jednym – podpowiadamy ten
    const komplet = dane.oddzialy.filter(o => !wycena.braki[o.id].length);
    if (!stan.gdzie && komplet.length === 1) {
      stan.gdzie = komplet[0].id;
      return odswiez();
    }
    rysujListe();
    rysujOddzialy();
    rysujPotwierdzenie();
  };

  const rysujListe = () => lista.replaceChildren(
    el('ul', { className: 'lista' }, ...wycena.pozycje.map((p, i) => el('li', { className: 'wiersz' }, rysunek(stan.koszyk[i].rodzaj), el('span', { className: 'nazwa' }, p.opis),
      el('span', { className: 'ile' }, zl(p.cena), el('button', { className: 'usun nie', ariaLabel: `Usuń: ${p.opis}`, onclick: () => { stan.koszyk.splice(i, 1); odswiez(); } }, 'usuń')))),
    wycena.rabat ? el('li', { className: 'wiersz' }, el('span', {}, wycena.komplety.join(', ')), el('span', { className: 'ile' }, '−' + zl(wycena.rabat))) : ''),
    el('div', { className: 'suma' }, el('span', {}, `Razem za ${ileDni(stan.dni)}`), el('strong', {}, zl(wycena.cena))),
    el('p', { className: 'szary' }, `${wycena.taryfa}. Do tego ${zl(wycena.kaucja)} kaucji, która wraca przy zwrocie.`),
    el('p', { className: 'przyciski' }, el('a', { className: 'drugi maly', href: '/stany' }, 'Dodaj coś jeszcze')));

  const rysujOddzialy = () => {
    oddzialy.replaceChildren(...[...dane.oddzialy].sort((a, b) => wycena.braki[a.id].length - wycena.braki[b.id].length).map(o => {
      const braki = wycena.braki[o.id];
      return el('li', {}, el('label', { className: 'opcja' }, el('input', { type: 'radio', name: 'oddzial', checked: stan.gdzie === o.id, onchange: () => { stan.gdzie = o.id; odswiez(); } }),
        el('span', {}, o.nazwa, el('small', {}, braki.length ? 'brakuje: ' + braki.join(', ') : 'wszystko jest wolne'))));
    }));
    // Pełne godziny, w których wybrany oddział jest otwarty w dniu odbioru
    const o = dane.oddzialy.find(x => x.id === stan.gdzie), otwarcie = (o?.godziny && godziny(o, stan.od || dane.dzis)) || ['8:00', '18:00'];
    const [od, ile] = otwarcie.map(g => g.split(':').map(Number)).map(([h, m]) => h + (m ? 1 : 0)), wybrana = godzina.value;
    const pelne = Array.from({ length: Math.max(0, ile - od) }, (_, i) => `${String(od + i).padStart(2, '0')}:00`);
    godzina.replaceChildren(new Option('jeszcze nie wiem', ''), ...pelne.map(g => new Option(g, g)));
    godzina.value = pelne.includes(wybrana) ? wybrana : '';
    zwrot.textContent = `Zwrot: ${dzienSlownie(wycena.zwrot)}. W święta godziny mogą być inne, zadzwoń przed przyjazdem.`;
    przeszkoda.textContent = wycena.przeszkoda;   // także bez konta: szkoda zakładać je na termin, który się nie uda
  };

  const rysujPotwierdzenie = () => {
    if (!dane.konta) return potwierdzenie.replaceChildren(kontaNieDzialaja());
    if (!konto) {
      if (!potwierdzenie.querySelector('form')) {   // wpisywane dane nie znikają przy zmianie terminu
        potwierdzenie.replaceChildren(el('h2', {}, 'Zaloguj się, żeby zarezerwować'), logowanie(async () => { konto = await mojeKonto(); rysujPotwierdzenie(); }));
      }
      return;
    }
    const blad = el('p', { className: 'blad', role: 'alert' }), przycisk = el('button', { className: 'glowny', disabled: Boolean(wycena.przeszkoda) }, 'Zarezerwuj bezpłatnie');
    przycisk.onclick = async () => {
      przycisk.disabled = true;
      try {
        const { id } = await wyslij('/api/rezerwacje', { oddzial: stan.gdzie, od: stan.od || dane.dzis, dni: stan.dni, godzina: godzina.value, pozycje: stan.koszyk });
        gotowe(id, wycena, godzina.value);
      } catch (problem) {
        await pobierz().then(odswiez).catch(() => {});   // ktoś mógł być szybszy – pokazujemy, co się zmieniło
        potwierdzenie.querySelector('.blad').textContent = problem.message;
      }
    };
    potwierdzenie.replaceChildren(el('div', { className: 'karta' },
      el('p', {}, `Rezerwujesz jako ${konto.imie} ${konto.nazwisko}, tel. ${konto.telefon}. `, el('a', { href: '/konto' }, 'Zmień dane')),
      el('p', { className: 'szary' }, 'Rezerwacja nic nie kosztuje i do niczego Cię nie zobowiązuje. Umowę podpisujesz i płacisz w oddziale, przy odbiorze.'),
      blad, el('div', { className: 'przyciski' }, przycisk)));
  };

  const zmianaTerminu = async () => {
    try { await pobierz(); } catch { /* wycena pokaże błąd */ }
    await odswiez();
  };
  pokaz(tytul('Rezerwacja'), el('div', { className: 'dwie' }, el('section', {}, el('h2', {}, 'Sprzęt'), lista),
    el('section', {}, el('h2', {}, 'Kiedy i gdzie'), wyborTerminu(zmianaTerminu, false), el('div', { className: 'wybor' }, el('label', {}, 'O której przyjdziesz? Nie musisz podawać.', godzina)), zwrot, przeszkoda, el('h3', {}, 'Oddział'), oddzialy)), potwierdzenie);
  potwierdzenie.style.marginTop = '28px';
  mojeKonto().then(k => { konto = k; }).catch(() => {}).then(odswiez);
}

function gotowe(id, wycena, godzina) {
  const o = dane.oddzialy.find(x => x.id === stan.gdzie);
  pokaz(tytul('Zarezerwowane'), el('div', { className: 'karta udalo' },
    el('p', {}, 'Numer rezerwacji: ', el('strong', {}, id)),
    el('dl', { className: 'pary' }, ...[['Sprzęt', wycena.pozycje.map(p => p.opis).join(', ')], ['Oddział', `${o.nazwa}, ${o.adres || ''}`], ['Odbiór', dzienSlownie(stan.od || dane.dzis) + (godzina ? `, około ${godzina}` : '')],
      ['Zwrot', dzienSlownie(wycena.zwrot)], ['Do zapłaty przy odbiorze', `${zl(wycena.cena)} i ${zl(wycena.kaucja)} kaucji`]].flatMap(([n, w]) => [el('dt', {}, n), el('dd', {}, w)])),
    el('p', { className: 'przyciski' }, el('a', { className: 'glowny', href: '/konto' }, 'Moje rezerwacje'), el('button', { className: 'drugi', onclick: () => print() }, 'Wydrukuj'))),
    el('p', {}, 'Weź ze sobą dokument ze zdjęciem. Sprzęt czeka do zamknięcia oddziału w dniu odbioru. Jeśli zmienisz plany, anuluj rezerwację na swoim koncie.'));
  stan.koszyk = [];
  zapisz();
}

// ------------------------------------------------------------------ konto

function mojeRezerwacje(konto) {
  if (!konto.rezerwacje.length) return el('p', {}, 'Nie masz jeszcze rezerwacji. ', el('a', { href: '/stany' }, 'Zobacz, co jest wolne'));
  return el('ul', { className: 'lista' }, ...konto.rezerwacje.map(r => {
    const blad = el('span', { className: 'blad', role: 'alert' });
    const anuluj = el('button', { className: 'drugi maly', onclick: async () => {
      if (!confirm(`Anulować rezerwację ${r.id}?`)) return;
      try { await wyslij('/api/rezerwacje/anuluj', { id: r.id }); await kontoKlienta(); } catch (problem) { blad.textContent = problem.message; }
    } }, 'Anuluj');
    // Te same rzeczy i oddział; termin klient wybiera na nowo
    const ponow = el('button', { className: 'drugi maly', onclick: () => {
      Object.assign(stan, { koszyk: r.pozycje.map(({ rodzaj, rozmiar }) => ({ rodzaj, rozmiar })), gdzie: r.oddzial, od: '' });
      zapisz();
      location.href = '/rezerwacja';
    } }, 'Jeszcze raz');
    return el('li', { className: 'wiersz' }, el('span', {}, el('b', {}, r.id), ' ', el('span', { className: 'znacznik' }, STATUSY[r.status] || r.status),
      el('small', {}, `${dzienSlownie(r.data_od)}${r.godzina ? ', ' + r.godzina.slice(0, 5) : ''} – ${dzienSlownie(r.data_do)}, ${nazwaOddzialu(r.oddzial)}`),
      el('small', {}, r.pozycje.map(opisRzeczy).join(', ')), blad),
    el('span', { className: 'ile' }, zl(r.cena)), ponow, r.status === 'nowa' ? anuluj : '');
  }));
}

function mojeWypozyczenia(konto) {
  if (!konto.wypozyczenia.length) return el('p', {}, 'Tu pojawi się sprzęt, który wypożyczysz w oddziale.');
  return el('ul', { className: 'lista' }, ...konto.wypozyczenia.map(w => el('li', { className: 'wiersz' },
    el('span', {}, el('b', {}, w.id), ' ', el('span', { className: 'znacznik' }, w.status === 'otwarte' ? 'u Ciebie' : 'zwrócone'),
      el('small', {}, `${dzienSlownie(w.data_od.slice(0, 10))} – ${dzienSlownie(w.data_do.slice(0, 10))}, ${nazwaOddzialu(w.oddzial)}`),
      el('small', {}, w.pozycje_wypozyczenia.map(p => p.sprzet?.nazwa || 'sprzęt').join(', '))),
    el('span', { className: 'ile' }, zl(w.pozycje_wypozyczenia.reduce((suma, p) => suma + p.cena + p.kara, 0))))));
}

// Klucze dostępu na koncie: lista, dodawanie (z hasłem) i usuwanie
function mojeKlucze(klucze) {
  const blad = el('p', { className: 'blad', role: 'alert' });
  const dzien = data => new Date(data).toLocaleDateString('pl-PL');
  const lista = klucze.map(k => el('li', { className: 'wiersz' }, el('span', {}, el('b', {}, k.nazwa), el('small', {}, `dodany ${dzien(k.utworzono)}${k.uzyto ? `, użyty ${dzien(k.uzyto)}` : ''}`)),
    el('button', { type: 'button', className: 'drugi maly', ariaLabel: `Usuń klucz: ${k.nazwa}`, onclick: async () => {
      if (!confirm(`Usunąć klucz „${k.nazwa}”?`)) return;
      try { await wyslij('/api/passkey/usun', { id: k.id }); await kontoKlienta(); } catch (problem) { blad.textContent = problem.message; }
    } }, 'Usuń')));
  return el('div', {}, el('p', {}, 'Zalogujesz się bez hasła: odciskiem palca, twarzą albo PIN-em telefonu lub komputera. Klucz nie zadziała na podrobionej stronie.'),
    lista.length ? el('ul', { className: 'lista' }, ...lista) : '', blad,
    formularz([['nazwa', 'Nazwa, na przykład „mój telefon”', { maxLength: 40, autocomplete: 'off' }], haslo('haslo', 'Hasło do konta')], 'Dodaj klucz na tym urządzeniu', async wpisane => {
      if (await dodajKlucz(wpisane.haslo, wpisane.nazwa)) await kontoKlienta();
    }));
}

async function kontoKlienta() {
  const konto = await mojeKonto();
  if (!konto) {
    pokaz(tytul('Konto'), el('p', {}, 'Konto jest potrzebne tylko do rezerwacji. Stany magazynowe i cennik zobaczysz bez niego.'), logowanie(kontoKlienta));
    return;
  }
  const passkey = await kluczeDostepu();
  const zapisano = el('p', { className: 'szary', role: 'status' });
  const blokada = (naglowek, tresc) => el('details', { className: 'karta' }, el('summary', {}, naglowek + ' '), tresc);
  pokaz(el('div', { className: 'tytul' }, el('h1', { tabIndex: -1 }, 'Twoje konto'),
    el('button', { className: 'drugi maly', onclick: async () => { await wyslij('/api/konto/wyloguj').catch(() => {}); location.href = '/'; } }, 'Wyloguj się')),
  el('h2', {}, 'Rezerwacje'), mojeRezerwacje(konto), el('h2', {}, 'Wypożyczenia'), mojeWypozyczenia(konto),
  el('h2', {}, 'Twoje dane'),
  el('div', { className: 'karta' }, el('p', {}, `E-mail: ${konto.email}`), formularz(daneOsoby(konto), 'Zapisz', async wpisane => {
    zapisano.textContent = '';
    await wyslij('/api/konto/zmien', wpisane);
    zapisano.textContent = 'Zapisane.';
  }, zapisano)),
  passkey.dostepne ? blokada(`Klucze dostępu (passkey): ${passkey.klucze.length || 'brak'}`, mojeKlucze(passkey.klucze)) : '',
  blokada('Zmień hasło', formularz([haslo('haslo', 'Obecne hasło'), haslo('nowe', 'Nowe hasło, co najmniej 10 znaków', true)], 'Zmień hasło', async wpisane => {
    await wyslij('/api/konto/zmien-haslo', wpisane);
    pokaz(tytul('Hasło zmienione'), el('p', {}, 'Na innych urządzeniach trzeba się zalogować od nowa.'), el('p', { className: 'przyciski' }, el('a', { className: 'glowny', href: '/konto' }, 'Wróć do konta')));
  })),
  el('p', { className: 'karta' }, el('a', { href: '/api/konto/moje-dane' }, 'Pobierz wszystkie swoje dane'), ' (plik JSON)'),
  blokada('Usuń konto', el('div', {}, el('p', {}, 'Usuniemy konto i wszystkie rezerwacje, także te, które czekają na odbiór. Tego nie da się cofnąć. Dane wypożyczeń zostają tak długo, jak wymagają przepisy.'),
    formularz([haslo('haslo', 'Hasło')], 'Usuń konto na zawsze', async wpisane => {
      await wyslij('/api/konto/usun', wpisane);
      pokaz(tytul('Konto usunięte'), el('p', {}, 'Twoje konto i rezerwacje zniknęły z naszej bazy.'));
    }))));
}

// ------------------------------------------------------------------ linki z wiadomości i zapomniane hasło

function przypomnij() {
  const f = formularz([EMAIL], 'Wyślij link', async wpisane => {
    const { wyslano, poczta } = await wyslij('/api/konto/przypomnij', wpisane);
    f.replaceWith(el('p', { className: 'karta udalo', role: 'status' }, poczta ? `Jeśli konto z adresem ${wyslano} istnieje, za chwilę przyjdzie tam link do ustawienia nowego hasła.`
      : 'Wersja pokazowa nie wysyła wiadomości. Jeśli takie konto istnieje, link jest na komputerze z serwerem, w pliku dane/poczta.txt.'));
  });
  pokaz(tytul('Nowe hasło'), el('p', {}, 'Podaj adres e-mail swojego konta. Wyślemy link, który działa przez dobę. Nowe hasło zdejmuje blokadę po złych próbach, wylogowuje inne urządzenia i usuwa klucze dostępu.'), el('div', { className: 'karta' }, f));
}

function noweHaslo(kod) {
  pokaz(tytul('Nowe hasło'), el('div', { className: 'karta' }, formularz([haslo('nowe', 'Nowe hasło, co najmniej 10 znaków', true)], 'Zapisz hasło', async wpisane => {
    await wyslij('/api/konto/ustaw-haslo', { kod, ...wpisane });
    pokaz(tytul('Hasło zmienione'), el('p', { className: 'przyciski' }, el('a', { className: 'glowny', href: '/konto' }, 'Zaloguj się')));
  })));
}

async function potwierdz(kod) {
  await wyslij('/api/konto/potwierdz', { kod });
  pokaz(tytul('Adres potwierdzony'), el('p', {}, 'Konto jest gotowe. Jeśli masz otwartą kartę z rezerwacją, wróć do niej i zaloguj się.'), el('p', { className: 'przyciski' }, el('a', { className: 'glowny', href: '/konto' }, 'Zaloguj się')));
}

export async function start(sekcja) {
  const [, , podstrona = ''] = location.pathname.split('/'), kod = location.hash.slice(1);
  try {
    await pobierz();
    if (sekcja === 'rezerwacja') rezerwacja();
    else if (!dane.konta) pokaz(tytul('Konto'), kontaNieDzialaja());
    else if (podstrona === 'przypomnij') przypomnij();
    else if (podstrona === 'nowe-haslo') noweHaslo(kod);
    else if (podstrona === 'potwierdz') await potwierdz(kod);
    else await kontoKlienta();
  } catch (problem) {
    pokaz(tytul('Coś poszło nie tak'), el('p', { className: 'blad', role: 'alert' }, dane ? problem.message : 'Nie udało się pobrać danych. Spróbuj ponownie za chwilę.'));
  }
}
