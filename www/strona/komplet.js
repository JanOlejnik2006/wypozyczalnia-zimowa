// Dobieranie całego zestawu na jednym ekranie (/stany/komplet): wzrost, but i kask jednej osoby → gotowe rozmiary i cena.

import { dane, el, GLOWA, otwartyWTerminie as otwarty, krotko, opisRzeczy, RODZAJE, rozmiary, rysuj, rysunek, stan, wKoszyku, wolne, wycenRzeczy, zl } from './strona.js';

let dodano = '';   // potwierdzenie po dodaniu zestawu

// Ile jeszcze można wziąć w tym oddziale, licząc to, co klient już ma w rezerwacji
const zostalo = (id, rozmiar, oddzial) => wolne(id, rozmiar, oddzial) - wKoszyku(id, rozmiar);

// Wolna długość najbliższa środka zalecanego przedziału; undefined = nic nie pasuje
function dlugosc(id, wzrost, oddzial) {
  const [od, ile] = RODZAJE.find(r => r.id === id).pasuje(wzrost).map(Math.round), srodek = (od + ile) / 2;
  return rozmiary(id).filter(x => Number(x) >= od && Number(x) <= ile && zostalo(id, x, oddzial) > 0)
    .sort((a, b) => Math.abs(a - srodek) - Math.abs(b - srodek))[0];
}

function propozycja(oddzial, wybor, wzrost) {
  const rzeczy = [], braki = [];
  const dodaj = (rodzaj, rozmiar, czego) => rozmiar && zostalo(rodzaj, rozmiar, oddzial) > 0 ? rzeczy.push({ rodzaj, rozmiar }) : braki.push(czego);
  const narty = wybor.co === 'narty', buty = narty ? 'buty-narciarskie' : 'buty-snowboardowe';
  dodaj(wybor.co, dlugosc(wybor.co, wzrost, oddzial), narty ? 'narty na ten wzrost' : 'deska na ten wzrost');
  if (wybor.but) dodaj(buty, wybor.but, `buty ${wybor.but}`);
  if (wybor.kask) dodaj('kask', wybor.kask, `kask ${wybor.kask}`);
  if (narty && wybor.kijki) dodaj('kijki', dlugosc('kijki', wzrost, oddzial), 'kijki na ten wzrost');
  return { oddzial, rzeczy, braki };
}

export function komplet(wyborTerminu) {
  const wybor = stan.komplet ??= { co: 'narty', but: '', kask: '', kijki: true };
  const wynik = el('div', { className: 'karta' });

  const pokaz = () => {
    const wzrost = Number(stan.wzrost);
    if (!(wzrost >= 80 && wzrost <= 230)) {
      wynik.replaceChildren(dodano ? el('p', { role: 'status' }, dodano) : '', el('p', { className: 'szary' }, 'Wpisz wzrost, a dobierzemy długość z tego, co jest wolne.'));
      return;
    }
    // Wszystko musi być w jednym oddziale: wybranym albo otwartym w tym terminie, w którym brakuje najmniej
    const [{ oddzial, rzeczy, braki }] = dane.oddzialy.filter(o => !stan.gdzie || o.id === stan.gdzie)
      .map(o => propozycja(o.id, wybor, wzrost)).sort((a, b) => otwarty(b.oddzial) - otwarty(a.oddzial) || a.braki.length - b.braki.length);
    const pelny = stan.koszyk.length + rzeczy.length > dane.limity.rzeczy, cena = el('strong', {}, '…');
    const dodaj = el('button', { className: 'glowny', disabled: !rzeczy.length || pelny, onclick: () => {
      stan.koszyk.push(...rzeczy);
      stan.gdzie = oddzial;
      Object.assign(stan, { wzrost: '', komplet: { ...wybor, but: '', kask: '' } });
      dodano = 'Zestaw jest w rezerwacji. Wpisz rozmiary kolejnej osoby albo naciśnij „Dalej”.';
      rysuj();
      document.querySelector('.komplet input')?.focus();
    } }, 'Dodaj do rezerwacji');
    wynik.replaceChildren(el('h2', {}, `Zestaw w oddziale ${krotko(dane.oddzialy.find(o => o.id === oddzial))}`),
      el('ul', { className: 'lista' }, ...rzeczy.map(p => el('li', { className: 'wiersz' }, rysunek(p.rodzaj), el('span', { className: 'nazwa' }, opisRzeczy(p))))),
      braki.length ? el('p', { className: 'blad' }, `Nie ma wolnych: ${braki.join(', ')}. ${stan.gdzie ? 'Sprawdź inny oddział albo termin.' : 'Zmień termin.'}`) : '',
      rzeczy.length ? el('div', { className: 'suma' }, el('span', {}, 'Razem'), cena) : '',
      el('div', { className: 'przyciski' }, dodaj, pelny ? el('span', { className: 'szary' }, `W jednej rezerwacji mieści się ${dane.limity.rzeczy} rzeczy.`) : ''),
      el('p', { className: 'szary przyciski' }, 'Ostateczny rozmiar dobiera i wiązania ustawia obsługa.'));
    if (rzeczy.length) wycenRzeczy(rzeczy).then(w => cena.replaceChildren(w ? zl(w.cena) : 'cena przy odbiorze'));
  };
  const zmien = zmiana => { Object.assign(wybor, zmiana); dodano = ''; rysuj(); };
  const lista = (etykieta, wartosc, opcje, ustaw) => {
    const pole = el('select', { onchange: () => ustaw(pole.value) }, ...opcje.map(([v, opis]) => new Option(opis, v)));
    pole.value = opcje.some(([v]) => v === wartosc) ? wartosc : opcje[0][0];
    return el('label', {}, etykieta, pole);
  };
  const buty = rozmiary(wybor.co === 'narty' ? 'buty-narciarskie' : 'buty-snowboardowe');
  const wzrost = el('input', { inputMode: 'numeric', maxLength: 3, value: stan.wzrost, placeholder: 'np. 178',
    oninput: () => { stan.wzrost = wzrost.value; dodano = ''; pokaz(); } });
  pokaz();
  return [el('a', { className: 'wroc', href: '/stany' }, '‹ Cały sprzęt'), el('h1', { tabIndex: -1 }, 'Dobierz cały zestaw'),
    ...wyborTerminu,
    el('div', { className: 'dwie' }, el('div', { className: 'wybor komplet' },
      lista('Na czym jeździsz', wybor.co, [['narty', 'Narty'], ['snowboard', 'Snowboard']], co => zmien({ co, but: '' })),
      el('label', {}, 'Wzrost w cm', wzrost),
      lista('Rozmiar buta', wybor.but, [['', 'mam swoje'], ...buty.map(b => [b, b])], but => zmien({ but })),
      lista('Kask (obwód głowy)', wybor.kask, [['', 'mam swój'], ...rozmiary('kask').map(k => [k, GLOWA[k] ? `${k} (${GLOWA[k].join('–')} cm)` : k])], kask => zmien({ kask })),
      wybor.co === 'narty' ? lista('Kijki', wybor.kijki ? 'tak' : '', [['tak', 'tak'], ['', 'nie']], kijki => zmien({ kijki: Boolean(kijki) })) : ''), wynik)];
}
