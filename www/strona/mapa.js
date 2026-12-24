// Mapa oddziałów na stronie głównej: Leaflet i mapa OpenStreetMap, jedno i drugie przez nasz serwer (www/mapa.cpp),
// więc przeglądarka klienta nie łączy się z żadną inną firmą.

import { $, el, dane, krotko, otwarty, otworz } from './strona.js';

const pinezki = new Map();
let pokazany = null;   // oddział, na którym stoi mapa ('' = wszystkie)

function wczytaj(nazwa, opcje) {
  return new Promise((ok, blad) => document.head.append(el(nazwa, { ...opcje, onload: ok, onerror: blad })));
}

let mapa = null;
const gotowa = Promise.all([wczytaj('link', { rel: 'stylesheet', href: '/mapa/leaflet.css' }), wczytaj('script', { src: '/mapa/leaflet.js' })]).then(() => {
  $('mapa').hidden = false;
  // Na telefonie jeden palec przewija stronę, dwa przesuwają mapę; na komputerze kółko działa po kliknięciu w mapę
  mapa = L.map('mapa', { scrollWheelZoom: false, zoomControl: false, minZoom: 5, maxZoom: 18, dragging: !matchMedia('(pointer: coarse)').matches });
  L.control.zoom({ position: 'topright', zoomInTitle: 'Przybliż', zoomOutTitle: 'Oddal' }).addTo(mapa);
  mapa.on('focus', () => mapa.scrollWheelZoom.enable()).on('blur', () => mapa.scrollWheelZoom.disable()).on('zoomend resize', podpisy);
  mapa.attributionControl.setPrefix(false);
  L.tileLayer('/mapa/{z}/{x}/{y}.png', { attribution: '© <a href="https://www.openstreetmap.org/copyright">autorzy OpenStreetMap</a>' }).addTo(mapa);
}).catch(() => { $('mapa').hidden = true; });   // bez mapy zostaje lista z adresami i godzinami

export async function rysujMape() {
  await gotowa;
  const naMapie = dane.oddzialy.filter(o => o.polozenie);
  if (!mapa || !naMapie.length) return;
  mapa.invalidateSize();
  if (pokazany !== otwarty) {   // zwykłe odświeżenie danych nie przesuwa mapy
    const wybrany = naMapie.find(o => o.id === otwarty);
    const ruch = { animate: pokazany !== null && !matchMedia('(prefers-reduced-motion: reduce)').matches, duration: .8 };
    if (wybrany) mapa.flyTo(wybrany.polozenie, 15, ruch);
    else mapa.flyToBounds(naMapie.map(o => o.polozenie), { ...ruch, paddingTopLeft: [44, 48], paddingBottomRight: [44, 24], maxZoom: 13 });
    pokazany = otwarty;
  }
  for (const [id, pinezka] of pinezki) {
    if (!naMapie.some(o => o.id === id)) { pinezka.remove(); pinezki.delete(id); }
  }
  for (const o of naMapie) {
    if (!pinezki.has(o.id)) {
      const pinezka = L.marker(o.polozenie, { title: o.nazwa, icon: L.divIcon({ className: 'pinezka', iconSize: [0, 0], html: el('span', {}, el('i'), el('b', {}, krotko(o))) }) }).addTo(mapa);
      pinezka.on('click', () => { otworz(o.id); $('lista').querySelector('[open]').scrollIntoView({ block: 'nearest' }); });
      pinezki.set(o.id, pinezka);
    }
    const wybrana = otwarty === o.id, pinezka = pinezki.get(o.id).setLatLng(o.polozenie).setZIndexOffset(wybrana ? 1000 : 0);
    pinezka.getElement().classList.toggle('wybrana', wybrana);
  }
  podpisy();
}

// Podpis stoi nad kropką, a gdy zasłaniałby inny oddział – pod nią; jeśli i tam się nie mieści, zostaje sama kropka
function podpisy() {
  const lista = [...pinezki.values()].sort((a, b) => b.options.zIndexOffset - a.options.zIndexOffset).map(p => p.getElement());
  const zajete = lista.map(e => e.querySelector('i').getBoundingClientRect());
  lista.forEach((e, nr) => {
    const podpis = e.querySelector('b');
    const koliduje = () => {
      const p = podpis.getBoundingClientRect();
      return zajete.some((z, i) => i !== nr && p.left < z.right && p.right > z.left && p.top < z.bottom && p.bottom > z.top);
    };
    podpis.hidden = false;
    e.classList.remove('pod');
    if (koliduje()) e.classList.add('pod');
    if (koliduje()) podpis.hidden = true;
    else zajete.push(podpis.getBoundingClientRect());
  });
}
