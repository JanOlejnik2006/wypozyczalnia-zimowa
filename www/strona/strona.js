// Wspólna część strony (dane z serwera, wybory klienta, oddziały) oraz sekcje: główna, stany magazynowe, cennik.
// Mapa jest w mapa.js, rezerwacja i konto w konto.js – wczytują się tylko tam, gdzie są potrzebne.
// Dobieranie całego zestawu – komplet.js.

import { komplet } from './komplet.js';

// id – jak w danych z serwera i w adresie (/stany/narty), typ – jak w cenniku,
// cm – rozmiar to długość, pasuje – od jakiego do jakiego rozmiaru dla wpisanej miary (DOBOR)
export const GLOWA = { XS: [50, 52], S: [52, 55], M: [55, 59], L: [59, 62], XL: [62, 65] };   // kaski: obwód głowy w cm
const but = stopa => [1.5 * stopa + 1, 1.5 * stopa + 2];
export const RODZAJE = [
  { id: 'narty', nazwa: 'Narty', jeden: 'Narty', typ: 'narty', cm: true, dobor: 'wzrost', pasuje: w => [w - 15, w - 5] },
  { id: 'snowboard', nazwa: 'Snowboard', jeden: 'Snowboard', typ: 'snowboard', cm: true, dobor: 'wzrost', pasuje: w => [w * .85, w * .9] },
  { id: 'buty-narciarskie', nazwa: 'Buty narciarskie', jeden: 'Buty narciarskie', typ: 'buty', dobor: 'stopa', pasuje: but },
  { id: 'buty-snowboardowe', nazwa: 'Buty snowboardowe', jeden: 'Buty snowboardowe', typ: 'buty', dobor: 'stopa', pasuje: but },
  { id: 'kask', nazwa: 'Kaski', jeden: 'Kask', typ: 'kask', dobor: 'glowa' },
  { id: 'kijki', nazwa: 'Kijki', jeden: 'Kijki', typ: 'kijki', cm: true, dobor: 'wzrost', pasuje: w => [w * .68, w * .72] },
];
// Miary, po których strona zaznacza pasujące rozmiary; od, ile – jakie wartości mają sens
const DOBOR = {
  wzrost: { etykieta: 'Twój wzrost w cm', przyklad: '178', od: 80, ile: 230, opis: (v, a) => `Przy wzroście ${v} cm pasuje długość od ${a[0]} do ${a.at(-1)} cm.` },
  stopa: { etykieta: 'Długość stopy w cm', przyklad: '27', od: 14, ile: 34, opis: (v, a) => `Przy stopie ${v} cm pasuje rozmiar ${a.join(' albo ')}.` },
  glowa: { etykieta: 'Obwód głowy w cm', przyklad: '57', od: 48, ile: 66, opis: (v, a) => `Przy obwodzie ${v} cm pasuje rozmiar ${a.join(' albo ')}.` },
};
const LITERY = ['XXS', 'XS', 'S', 'M', 'L', 'XL', 'XXL'];
const DNI = ['pn', 'wt', 'śr', 'cz', 'pt', 'sb', 'nd'];
const W_DNIU = ['w poniedziałek', 'we wtorek', 'w środę', 'w czwartek', 'w piątek', 'w sobotę', 'w niedzielę'];
const TYPY = { narty: 'Narty', snowboard: 'Snowboard', buty: 'Buty narciarskie i snowboardowe', kask: 'Kask', kijki: 'Kijki' };

export let dane = null;   // ostatnia odpowiedź /api/stany
// Wybory klienta; zostają po odświeżeniu strony, znikają z zamknięciem karty (opisane na stronie /cookies)
export const stan = { gdzie: '', od: '', dni: 1, wzrost: '', koszyk: [], stopa: '', glowa: '' };
try { Object.assign(stan, JSON.parse(sessionStorage.wybor)); } catch { /* pierwsze wejście */ }

const [, sekcja] = location.pathname.split('/');
let ekran = '', rozmiar = '';        // w stanach magazynowych: /stany/narty/170
export let otwarty = stan.gdzie;     // rozwinięty wiersz na liście oddziałów
let mapa = null;

// ------------------------------------------------------------------ narzędzia

export const $ = id => document.getElementById(id);
// Teksty z bazy trafiają na stronę tylko przez append(), więc nigdy nie są HTML-em
export function el(nazwa, opcje = {}, ...dzieci) {
  const e = Object.assign(document.createElement(nazwa), opcje);
  e.append(...dzieci);
  return e;
}
export function rysunek(id) {
  const e = el('span');
  e.innerHTML = `<svg aria-hidden="true"><use href="/rysunki.svg#${id}"/></svg>`;
  return e.firstChild;
}
export const zl = kwota => kwota.toLocaleString('pl-PL', { minimumFractionDigits: kwota % 1 ? 2 : 0, maximumFractionDigits: 2 }) + '\u00a0zł';
const data = dzien => new Date(dzien + 'T12:00');
const dzienMiesiaca = dzien => data(dzien).toLocaleDateString('pl-PL', { day: 'numeric', month: 'long' });
export const dzienSlownie = dzien => data(dzien).toLocaleDateString('pl-PL', { weekday: 'long', day: 'numeric', month: 'long' });
export const ileDni = dni => dni === 1 ? '1 dzień' : `${dni} dni`;
export const ileRzeczy = ile => ile === 1 ? '1 rzecz' : `${ile} rzeczy`;
const iso = d => `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`;
function dodajDni(dzien, ile) {
  const d = data(dzien);
  d.setDate(d.getDate() + ile);
  return iso(d);
}
export function zapisz() {
  try { sessionStorage.wybor = JSON.stringify(stan); } catch { /* pamięć wyłączona w przeglądarce */ }
  const link = document.querySelector('.moje a[href="/rezerwacja"]');
  link.replaceChildren('Rezerwacja', stan.koszyk.length ? el('b', { ariaLabel: ileRzeczy(stan.koszyk.length) }, stan.koszyk.length) : '');
}

// POST z JSON-em; przy błędzie rzuca Error z opisem dla klienta
export async function wyslij(adres, tresc = {}) {
  let odpowiedz, wynik;
  try {
    odpowiedz = await fetch(adres, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(tresc) });
    wynik = await odpowiedz.json();
  } catch {
    throw new Error('Brak połączenia z serwerem. Spróbuj ponownie za chwilę.');
  }
  if (!odpowiedz.ok) throw Object.assign(new Error(wynik.blad), { kod: odpowiedz.status, czekaj: wynik.czekaj });
  return wynik;
}

export async function pobierz() {
  const odpowiedz = await fetch(`/api/stany?${new URLSearchParams({ od: stan.od, dni: stan.dni })}`);
  if (!odpowiedz.ok) throw new Error(odpowiedz.status);
  dane = await odpowiedz.json();
  dane.oddzialy.sort((a, b) => a.nazwa.localeCompare(b.nazwa, 'pl'));
  if (!dane.oddzialy.some(o => o.id === stan.gdzie)) stan.gdzie = '';
  stan.od = dane.od === dane.dzis ? '' : dane.od;   // miniony termin serwer zamienia na „od dziś”
  stan.dni = dane.dni;
}

// ------------------------------------------------------------------ sprzęt

const rodzaj = id => RODZAJE.find(r => r.id === id);
export const opisRzeczy = p => `${rodzaj(p.rodzaj)?.jeden || p.rodzaj} ${p.rozmiar}${rodzaj(p.rodzaj)?.cm ? ' cm' : ''}`;
const cena = typ => dane.cennik[typ] || { dzien: 0, kaucja: 0 };
export const wolne = (id, rozmiar, oddzial) => dane.sprzet
  .filter(s => s.rodzaj === id && (!rozmiar || s.rozmiar === rozmiar) && (!oddzial || s.oddzial === oddzial))
  .reduce((suma, s) => suma + s.wolne, 0);

export function rozmiary(id) {
  const numer = r => LITERY.includes(r) ? LITERY.indexOf(r) : Number(r);
  return [...new Set(dane.sprzet.filter(s => s.rodzaj === id).map(s => s.rozmiar))].sort((a, b) => numer(a) - numer(b) || a.localeCompare(b));
}

// Najbliższy mniejszy i większy rozmiar, który jest wolny w oddziale
function najblizsze(id, rozmiar, oddzial) {
  const lista = rozmiary(id), i = lista.indexOf(rozmiar), jest = r => wolne(id, r, oddzial);
  const obok = [lista.slice(0, i).reverse().find(jest), lista.slice(i + 1).find(jest)].filter(Boolean);
  return obok.length ? 'najbliższe wolne: ' + obok.join(' i ') : 'innych rozmiarów też nie ma';
}

// Cena podanych rzeczy w wybranym terminie, z rabatem; null, gdy serwer nie odpowiada. To samo pytanie idzie raz.
let ostatniaWycena = {};
export function wycenRzeczy(pozycje) {
  const pytanie = { oddzial: stan.gdzie, od: stan.od || dane.dzis, dni: stan.dni, pozycje }, klucz = JSON.stringify(pytanie);
  if (!ostatniaWycena[klucz]) {
    if (Object.keys(ostatniaWycena).length > 20) ostatniaWycena = {};
    ostatniaWycena[klucz] = wyslij('/api/wycena', pytanie).catch(() => { delete ostatniaWycena[klucz]; return null; });
  }
  return ostatniaWycena[klucz];
}

// ------------------------------------------------------------------ oddziały

const miasto = o => o.nazwa.split(' – ')[0];
// „Zakopane”, a gdy w jednym mieście są dwa oddziały – pełna nazwa
export const krotko = o => dane.oddzialy.filter(x => miasto(x) === miasto(o)).length > 1 ? o.nazwa : miasto(o);

// Czas w Polsce, także gdy telefon klienta ma ustawioną inną strefę
function teraz() {
  const t = new Date(new Date().toLocaleString('en-US', { timeZone: 'Europe/Warsaw', hourCycle: 'h23' }));
  return { dzis: iso(t), minuta: t.getHours() * 60 + t.getMinutes() };
}
const minuty = godzina => { const [h, m] = godzina.split(':'); return h * 60 + Number(m); };
const dzienTygodnia = dzien => (data(dzien).getDay() + 6) % 7;   // 0 = poniedziałek
const swieto = (o, dzien) => [dzien, dzien.slice(5)].find(klucz => klucz in o.swieta);
export const godziny = (o, dzien) => swieto(o, dzien) ? o.swieta[swieto(o, dzien)] : o.godziny[dzienTygodnia(dzien)];   // null = zamknięte

// „otwarte do 18:00” albo „zamknięte, otwieramy jutro o 8:00”
function czyOtwarte(o) {
  const { dzis, minuta } = teraz(), teGodziny = godziny(o, dzis);
  if (teGodziny && minuta >= minuty(teGodziny[0]) && minuta < minuty(teGodziny[1])) return { otwarte: true, tekst: `otwarte do ${teGodziny[1]}` };
  let za = teGodziny && minuta < minuty(teGodziny[0]) ? 0 : 1;   // za ile dni otwieramy
  while (!godziny(o, dodajDni(dzis, za))) za++;
  const dzien = dodajDni(dzis, za), kiedy = ['dziś', 'jutro'][za] || (za < 7 ? W_DNIU[dzienTygodnia(dzien)] : dzienMiesiaca(dzien));
  return { otwarte: false, tekst: `zamknięte, otwieramy ${kiedy} o ${godziny(o, dzien)[0]}` };
}

// Kolejne dni z tymi samymi godzinami w jednym wierszu: „pn–pt 8:00–18:00”, pod nimi święta z najbliższych tygodni
function tydzien(o) {
  const { dzis } = teraz(), slownie = g => g ? g.join('–') : 'zamknięte', wiersze = [];
  let grupa = null;
  o.godziny.forEach((g, dzien) => {
    if (grupa?.tekst !== slownie(g)) wiersze.push(grupa = { pierwszy: dzien, tekst: slownie(g) });
    grupa.nazwa = DNI[grupa.pierwszy] + (dzien > grupa.pierwszy ? '–' + DNI[dzien] : '');
    grupa.dzis ||= dzien === dzienTygodnia(dzis) && !swieto(o, dzis);
  });
  for (let za = 0; za <= dane.limity.naprzod; za++) {
    const dzien = dodajDni(dzis, za);
    if (swieto(o, dzien)) wiersze.push({ nazwa: dzienMiesiaca(dzien), tekst: slownie(godziny(o, dzien)), dzis: !za });
  }
  return el('dl', { className: 'pary' }, ...wiersze.flatMap(w => {
    const className = w.dzis ? 'dzis' : '';
    return [el('dt', { className }, w.nazwa), el('dd', { className }, w.tekst)];
  }));
}

export const telefon = o => el('a', { href: 'tel:' + o.telefon.replace(/[^+\d]/g, '') }, o.telefon);

function szczegoly(o) {
  const przyciski = el('div', { className: 'przyciski' });
  if (o.polozenie) przyciski.append(el('a', { className: 'drugi maly', href: `https://www.google.com/maps/dir/?api=1&destination=${o.polozenie}`, target: '_blank', rel: 'noopener noreferrer' }, 'Wyznacz trasę'));
  if (sekcja !== 'stany') przyciski.append(el('a', { className: 'drugi maly', href: '/stany', onclick: () => { stan.gdzie = o.id; zapisz(); } }, 'Pokaż wolny sprzęt'));
  return el('div', { className: 'szczegoly' }, el('p', {}, o.adres || ''), o.telefon ? el('p', {}, 'tel. ', telefon(o)) : '', o.godziny ? tydzien(o) : '', przyciski);
}

export function otworz(id) {
  otwarty = id;
  rysuj();
}

// Wiersz listy oddziałów; prawa – np. liczba sztuk, podpis – zamiast informacji, czy jest otwarte
function wiersz(o, prawa = '', podpis = '') {
  const kiedy = o.godziny && !podpis ? czyOtwarte(o) : null;
  const naglowek = el('summary', { className: 'wiersz', onclick: e => { e.preventDefault(); otworz(otwarty === o.id ? '' : o.id); } },
    el('span', {}, sekcja === 'stany' ? krotko(o) : o.nazwa, kiedy ? el('small', { className: 'kropka' + (kiedy.otwarte ? ' otwarte' : '') }, kiedy.tekst) : el('small', {}, podpis)), prawa);
  return el('li', {}, el('details', { open: otwarty === o.id }, naglowek, szczegoly(o)));
}

// Oddział i termin: pola, które zmieniają wybór klienta; zmiana() – co odświeżyć
export function wyborTerminu(zmiana, zOddzialem = true) {
  const oddzial = el('select', { onchange: () => { stan.gdzie = otwarty = oddzial.value; zmiana(false); } },
    new Option('Wszystkie oddziały', ''), ...dane.oddzialy.map(o => new Option(krotko(o), o.id)));
  oddzial.value = stan.gdzie;
  const od = el('input', { type: 'date', required: true, value: dane.od, min: dane.dzis, max: dodajDni(dane.dzis, dane.limity.naprzod),
    onchange: () => { if (od.validity.valid) { stan.od = od.value; zmiana(true); } } });
  const dni = el('select', { onchange: () => { stan.dni = Number(dni.value); zmiana(true); } },
    ...Array.from({ length: dane.limity.dni }, (_, i) => new Option(ileDni(i + 1), i + 1)));
  dni.value = stan.dni;
  return el('div', { className: 'wybor' }, zOddzialem ? el('label', {}, 'Oddział', oddzial) : '', el('label', {}, 'Odbiór', od), el('label', {}, 'Na ile', dni));
}

export function otwartyWTerminie(id) {
  const o = dane.oddzialy.find(x => x.id === id);
  return !o.godziny || Boolean(godziny(o, dane.od) && godziny(o, dodajDni(dane.od, dane.dni)));
}
// Oddział zamknięty w dniu odbioru albo zwrotu – od razu przy terminie, zanim klient cokolwiek wybierze
export function zamkniete() {
  const ktore = dane.oddzialy.filter(o => !stan.gdzie || o.id === stan.gdzie);
  const uwagi = [['odbioru', dane.od], ['zwrotu', dodajDni(dane.od, dane.dni)]].flatMap(([czego, dzien]) => {
    const zamkniete = ktore.filter(o => o.godziny && !godziny(o, dzien));
    return zamkniete.length ? [`W dniu ${czego} (${dzienSlownie(dzien)}) ${zamkniete.length === dane.oddzialy.length && zamkniete.length > 1
      ? 'wszystkie oddziały są zamknięte' : 'zamknięte: ' + zamkniete.map(krotko).join(', ')}.`] : [];
  });
  return uwagi.length ? el('p', { className: 'blad', role: 'status' }, uwagi.join(' ') + ' Zmień termin' + (ktore.length < dane.oddzialy.length ? ' albo oddział.' : '.')) : '';
}

// ------------------------------------------------------------------ strona główna

function glowna() {
  for (const e of document.querySelectorAll('[data-cena]')) e.textContent = cena(e.dataset.cena).dzien ? `${zl(cena(e.dataset.cena).dzien)} za dzień` : '';
  $('lista').replaceChildren(...dane.oddzialy.map(o => wiersz(o)));
  $('zwroty').textContent = 'W święta godziny mogą być inne, zadzwoń przed przyjazdem. Sprzęt możesz oddać też w innym oddziale, '
    + (dane.oplaty.zwrot ? `dopłata ${zl(dane.oplaty.zwrot)} za sztukę.` : 'bez dopłaty.');
  if (!dane.oddzialy.some(o => o.polozenie)) return;
  mapa ??= import('./mapa.js');
  mapa.then(m => m.rysujMape());
}

// ------------------------------------------------------------------ stany magazynowe

const kiedySlownie = () => (stan.od ? dzienSlownie(stan.od) : 'dziś') + ', na ' + ileDni(stan.dni);
export const wKoszyku = (id, r) => stan.koszyk.filter(x => x.rodzaj === id && x.rozmiar === r).length;

function stanDanych() {
  const kiedy = new Date(dane.pobrano).toLocaleTimeString('pl-PL', { hour: '2-digit', minute: '2-digit' });
  return el('span', { className: 'szary' + (dane.aktualne && !rysuj.blad ? '' : ' blad') },
    rysuj.blad ? 'Nie udało się odświeżyć, to ostatnie dane' : dane.aktualne ? `Stan z ${kiedy}` : `Baza chwilowo nie odpowiada, stan z ${kiedy}`);
}

async function zmienTermin(odSerwera) {
  zapisz();
  if (odSerwera) await odswiez();
  else rysuj();
}

function stany() {
  const r = rodzaj(ekran);
  if (r) return kategoria(r);
  if (ekran === 'komplet') return komplet([wyborTerminu(zmienTermin), zamkniete()]);
  return [el('div', { className: 'tytul' }, el('h1', { tabIndex: -1 }, 'Stany magazynowe'), stanDanych()),
    wyborTerminu(zmienTermin), zamkniete(),
    el('p', { className: 'karta zestaw' }, el('span', {}, el('b', {}, 'Potrzebujesz całego zestawu? '), 'Podaj wzrost i rozmiar buta, resztę dobierzemy.'),
      el('a', { className: 'glowny maly', href: '/stany/komplet' }, 'Dobierz zestaw')),
    el('div', { className: 'kafle' }, ...RODZAJE.map(k => {
      const ile = wolne(k.id, '', stan.gdzie);
      return el('a', { href: '/stany/' + k.id }, el('b', {}, k.nazwa), el('span', { className: 'szary' }, ile ? `wolne: ${ile}` : 'brak wolnych'), rysunek(k.id));
    }))];
}

function kategoria(r) {
  const c = cena(r.typ), jednostka = r.cm ? ' cm' : '', lista = rozmiary(r.id);
  if (!lista.includes(rozmiar)) rozmiar = '';   // np. ze starego linku

  const siatka = el('div', { className: 'rozmiary' }, ...lista.map(x => {
    const ile = wolne(r.id, x, stan.gdzie);
    return el('button', { className: ile ? '' : 'brak', value: x, ariaPressed: String(x === rozmiar), onclick: () => wybierzRozmiar(x) },
      el('b', {}, x || '?'), el('small', {}, ile ? `${ile} szt.` : 'brak'));
  }));
  const naglowek = el('div', { className: 'naglowek' }, el('h2', {}, r.cm ? 'Długość w cm' : 'Rozmiar')), uwaga = el('p', { className: 'szary' });
  const miara = DOBOR[r.dobor], pole = el('input', { className: 'pole', inputMode: 'decimal', maxLength: 4, value: stan[r.dobor] || '', placeholder: miara.przyklad });
  const zaznacz = () => {
    stan[r.dobor] = pole.value;
    const v = Number(pole.value.replace(',', '.')), dobra = v >= miara.od && v <= miara.ile;
    const przedzial = r.pasuje?.(v).map(x => r.cm ? Math.round(x) : x);
    const pasuje = x => przedzial ? Number(x) >= przedzial[0] && Number(x) <= przedzial[1] : GLOWA[x] && v >= GLOWA[x][0] && v <= GLOWA[x][1];
    for (const b of siatka.children) b.classList.toggle('pasuje', Boolean(dobra && pasuje(b.value)));
    const dobre = r.cm ? przedzial : przedzial ? lista.filter(pasuje) : Object.keys(GLOWA).filter(pasuje);
    uwaga.textContent = !dobra ? '' : (dobre.length ? miara.opis(pole.value, dobre) : 'Takiego rozmiaru nie mamy na stronie, zadzwoń do oddziału.') + ' Ostatecznie dobiera go obsługa.';
  };
  pole.oninput = () => { zaznacz(); zapisz(); };
  zaznacz();
  naglowek.append(el('label', {}, miara.etykieta, pole));

  // Najpierw wybrany oddział, potem te, które mają wolną sztukę
  const kolejnosc = o => (o.id === stan.gdzie ? 0 : 2) + (wolne(r.id, rozmiar, o.id) ? 0 : 1);
  const gdzie = el('ul', { className: 'lista' }, ...[...dane.oddzialy].sort((a, b) => kolejnosc(a) - kolejnosc(b)).map(o => {
    const ile = wolne(r.id, rozmiar, o.id);
    return wiersz(o, el('span', { className: ile ? 'ile' : 'ile nie' }, ile ? `${ile} szt.` : 'brak'), ile || !rozmiar ? '' : najblizsze(r.id, rozmiar, o.id));
  }));
  const prawa = el('div', { id: 'gdzie' }, el('h2', {}, rozmiar ? `${r.jeden} ${rozmiar}${jednostka}: gdzie są` : 'Gdzie są'), gdzie);
  if (rozmiar) prawa.append(doRezerwacji(r));
  return [el('a', { className: 'wroc', href: '/stany' }, '‹ Cały sprzęt'),
    el('div', { className: 'baner' }, el('h1', { tabIndex: -1 }, r.nazwa),
      el('p', {}, `${zl(c.dzien)} za dzień, kaucja ${zl(c.kaucja)}. `, el('a', { href: '/cennik' }, 'Cały cennik')), rysunek(r.id)),
    wyborTerminu(zmienTermin), zamkniete(),
    el('div', { className: 'dwie' }, el('div', {}, naglowek, lista.length ? siatka : el('p', {}, 'Nie mamy teraz tego sprzętu.'), uwaga, el('p', { className: 'przyciski' }, stanDanych())), prawa)];
}

// „Dodaj do rezerwacji”, a gdy ta rzecz już tam jest – licznik sztuk
function doRezerwacji(r) {
  const ile = wKoszyku(r.id, rozmiar), wolnych = Math.max(0, ...dane.oddzialy.filter(o => !stan.gdzie || o.id === stan.gdzie).map(o => wolne(r.id, rozmiar, o.id)));
  const pelny = stan.koszyk.length >= dane.limity.rzeczy, nazwa = `${r.jeden} ${rozmiar}`;
  const dodaj = () => { stan.koszyk.push({ rodzaj: r.id, rozmiar }); rysuj(); };
  const zabierz = () => { stan.koszyk.splice(stan.koszyk.findLastIndex(x => x.rodzaj === r.id && x.rozmiar === rozmiar), 1); rysuj(); };
  if (!ile) {
    return el('div', { className: 'przyciski' }, wolnych ? el('button', { className: 'glowny', disabled: pelny, onclick: dodaj }, 'Dodaj do rezerwacji') : '',
      wolnych && pelny ? el('span', { className: 'szary' }, `W jednej rezerwacji mieści się ${dane.limity.rzeczy} rzeczy.`) : '');
  }
  return el('div', { className: 'przyciski' }, el('span', { className: 'licznik' },
    el('button', { ariaLabel: `Zabierz z rezerwacji: ${nazwa}`, onclick: zabierz }, '−'), el('span', { ariaLive: 'polite' }, `${ile} w rezerwacji`),
    el('button', { ariaLabel: `Dodaj jeszcze jedną sztukę: ${nazwa}`, disabled: pelny || ile >= wolnych, onclick: dodaj }, '+')));
}

function wybierzRozmiar(x) {
  history.replaceState(null, '', `/stany/${ekran}/${encodeURIComponent(x)}`);   // „wstecz” wraca do sprzętu, nie do poprzedniego rozmiaru
  rozmiar = x;
  rysuj();
  $('gdzie').scrollIntoView({ block: 'nearest', behavior: matchMedia('(prefers-reduced-motion: reduce)').matches ? 'auto' : 'smooth' });
}

// ------------------------------------------------------------------ cennik

function tabela(naglowki, wiersze) {
  return el('table', { className: 'przewijana' }, el('thead', {}, el('tr', {}, ...naglowki.map((n, i) => el('th', { scope: 'col', className: i ? 'kwota' : '' }, n)))),
    el('tbody', {}, ...wiersze.map(([nazwa, ...kwoty]) => el('tr', {}, el('th', { scope: 'row' }, nazwa), ...kwoty.map((k, i) => {
      const e = el('td', { className: 'kwota' }, typeof k === 'number' ? (k ? zl(k) : '–') : k);
      e.dataset.nazwa = naglowki[i + 1];
      return e;
    })))));
}

function cennik() {
  const typy = Object.keys(TYPY).filter(t => dane.cennik[t]), c = t => dane.cennik[t];
  const zRabatem = (k, pole) => k.typy.reduce((suma, t) => suma + Math.round((c(t)?.[pole] || c(t)?.dzien || 0) * (100 - k.rabat)) / 100, 0);
  const zRysunkiem = t => el('span', { className: 'obrazek' }, rysunek(RODZAJE.find(r => r.typ === t).id), TYPY[t]);
  const dodatkowe = [['Oddanie sprzętu w innym oddziale', dane.oplaty.zwrot], ['Sprowadzenie sprzętu z innego oddziału', dane.oplaty.sprowadzenie]].filter(([, kwota]) => kwota);
  return [el('div', { className: 'tytul' }, el('h1', { tabIndex: -1 }, 'Cennik')),
    el('p', {}, 'Ceny są końcowe (brutto), za jedną sztukę. Płacisz przy odbiorze w oddziale. Najtańszą taryfę dla Twojego terminu strona wybiera sama.'),
    el('h2', {}, 'Wypożyczenie'),
    tabela(['Sprzęt', 'Godzina', 'Dzień', 'Dzień weekendu', 'Tydzień', 'Kaucja'], typy.map(t => [zRysunkiem(t), c(t).godzina, c(t).dzien, c(t).weekend, c(t).tydzien, c(t).kaucja])),
    el('p', { className: 'szary' }, 'Na godziny wypożyczysz sprzęt tylko w oddziale, najwyżej za cenę całego dnia. Dni ponad pełny tydzień liczą się po cenie dziennej. Kaucja wraca przy zwrocie.'),
    ...(dane.komplety.length ? [el('h2', {}, 'Komplety'), tabela(['Komplet', 'Taniej', 'Dzień', 'Dzień weekendu', 'Tydzień'], dane.komplety.map(k =>
      [el('span', {}, k.nazwa, el('br'), el('span', { className: 'szary nie' }, k.typy.join(' + '))), `${k.rabat}%`, zRabatem(k, 'dzien'), zRabatem(k, 'weekend'), zRabatem(k, 'tydzien')])),
      el('p', { className: 'szary' }, 'Rabat nalicza się sam, gdy wypożyczasz razem wszystkie rzeczy z kompletu. Kaucja jest bez rabatu.')] : []),
    el('h2', {}, 'Dodatkowe opłaty'),
    tabela(['Sprzęt', 'Dzień spóźnienia', 'Uszkodzenie', 'Zgubienie'], typy.map(t => [TYPY[t], c(t).spoznienie, c(t).uszkodzenie, c(t).zgubienie])),
    ...(dodatkowe.length ? [el('ul', { className: 'lista' }, ...dodatkowe.map(([nazwa, kwota]) => el('li', { className: 'wiersz' }, el('span', {}, nazwa), el('span', { className: 'ile' }, `${zl(kwota)} za sztukę`))))] : []),
    el('p', { className: 'szary' }, 'Za ślady zwykłego używania nie płacisz. Kiedy naliczamy opłaty i jak się odwołać, opisuje ', el('a', { href: '/regulamin' }, 'regulamin'), '.')];
}

// ------------------------------------------------------------------ rysowanie, adres, odświeżanie

const kontakt = () => $('lista').replaceChildren(...dane.oddzialy.map(o => el('li', {}, el('h3', { className: 'wiersz' }, o.nazwa), szczegoly(o))));
const SEKCJE = { '': glowna, stany, cennik, kontakt };

export function rysuj() {
  zapisz();
  if (!dane || !(sekcja in SEKCJE)) return;
  // Po przerysowaniu klawiatura zostaje w tym samym miejscu
  const pola = () => [...document.querySelectorAll('main :is(a, button, input, select, summary)')], wybrane = pola().indexOf(document.activeElement);
  const wynik = SEKCJE[sekcja]();
  if (wynik) $('widok').replaceChildren(...wynik);   // strona główna i kontakt są w HTML-u, tu tylko się uzupełniają
  if (sekcja === 'stany') {
    document.title = `${rodzaj(ekran)?.nazwa || (ekran ? 'Dobierz zestaw' : 'Stany magazynowe')} – Wypożyczalnia zimowa`;
    pasek();
  }
  if (wybrane >= 0) pola()[wybrane]?.focus({ preventScroll: true });
}

// Pasek na dole: co już jest w rezerwacji
function pasek() {
  document.querySelector('.pasek')?.remove();
  document.body.classList.toggle('z-paskiem', stan.koszyk.length > 0);
  if (!stan.koszyk.length) return;
  const cena = el('b');
  wycenRzeczy(stan.koszyk).then(w => { if (w) cena.textContent = `, ${zl(w.cena)}`; });
  document.body.append(el('div', { className: 'pasek' }, el('div', { className: 'szer' }, el('span', {}, `W rezerwacji: ${ileRzeczy(stan.koszyk.length)}`, cena, el('br'),
    el('span', { className: 'szary' }, kiedySlownie())), el('a', { className: 'glowny', href: '/rezerwacja' }, 'Dalej'))));
}

async function odswiez() {
  try {
    await pobierz();
    rysuj.blad = false;
  } catch {
    rysuj.blad = true;
    if (!dane) {
      const opis = 'Nie udało się pobrać danych. Spróbuję ponownie za chwilę, możesz też zadzwonić do oddziału.';
      if ($('widok')) $('widok').replaceChildren(el('h1', { className: 'tytul' }, document.title.split(' – ')[0]), el('p', { className: 'karta blad', role: 'alert' }, opis));
      else $('lista').replaceChildren(el('li', { className: 'wiersz blad' }, opis));
      return;
    }
  }
  rysuj();
}

function zAdresu() {
  const [, , id = '', reszta = ''] = location.pathname.split('/');
  ekran = rodzaj(id) || id === 'komplet' ? id : '';
  try { rozmiar = decodeURIComponent(reszta); } catch { rozmiar = ''; }
  otwarty = ekran ? '' : stan.gdzie;
}

if (sekcja === 'stany') {
  zAdresu();
  // Między sprzętami przechodzi się bez wczytywania całej strony; „wstecz” działa normalnie
  const pokaz = () => { zAdresu(); rysuj(); scrollTo(0, 0); document.querySelector('h1')?.focus({ preventScroll: true }); };
  addEventListener('popstate', pokaz);
  addEventListener('click', e => {
    const link = e.target.closest('a[href^="/stany"]');
    if (!link || e.defaultPrevented || e.metaKey || e.ctrlKey || e.shiftKey) return;
    e.preventDefault();
    history.pushState(null, '', link.href);
    pokaz();
  });
}
zapisz();
$('widok')?.append(el('p', { className: 'tytul szary' }, 'Wczytuję…'));
if (sekcja in SEKCJE) {
  document.addEventListener('visibilitychange', () => document.hidden || odswiez());   // karta w tle nie pyta serwera
  setInterval(() => document.hidden || odswiez(), 30000);
  odswiez();
} else if (sekcja === 'konto' || sekcja === 'rezerwacja') {
  import('./konto.js').then(m => m.start(sekcja));
}
