// Klucze dostępu (passkey): przeglądarka pyta o odcisk palca, twarz albo PIN, a serwer sprawdza podpis.

import { el, wyslij } from './strona.js';

const naBajty = tekst => Uint8Array.from(atob(tekst.replace(/-/g, '+').replace(/_/g, '/')), z => z.charCodeAt(0));
const naTekst = bufor => btoa(String.fromCharCode(...new Uint8Array(bufor))).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');

// Rezygnacja w okienku systemu to nie błąd: null
async function zapytajUrzadzenie(pytanie) {
  try {
    return await pytanie();
  } catch (problem) {
    if (problem.name === 'InvalidStateError') throw new Error('To urządzenie ma już klucz do tego konta.');
    if (problem.name === 'NotAllowedError' || problem.name === 'AbortError') return null;
    throw new Error('Ta przeglądarka nie obsłużyła klucza dostępu. Użyj hasła.');
  }
}

// { dostepne, klucze } – czy pokazywać przyciski i co jest na koncie
export async function kluczeDostepu() {
  if (!window.PublicKeyCredential) return { dostepne: false, klucze: [] };
  try {
    const odpowiedz = await fetch('/api/passkey');
    return odpowiedz.ok ? await odpowiedz.json() : { dostepne: false, klucze: [] };
  } catch {
    return { dostepne: false, klucze: [] };
  }
}

// true = zalogowany, false = klient zrezygnował
async function zalogujKluczem() {
  const { wyzwanie, domena } = await wyslij('/api/passkey/wyzwanie');
  const klucz = await zapytajUrzadzenie(() => navigator.credentials.get({ publicKey: { challenge: naBajty(wyzwanie), rpId: domena, userVerification: 'required' } }));
  if (!klucz) return false;
  const { clientDataJSON, authenticatorData, signature } = klucz.response;
  await wyslij('/api/passkey/zaloguj', { id: naTekst(klucz.rawId), klient: naTekst(clientDataJSON), urzadzenie: naTekst(authenticatorData), podpis: naTekst(signature) });
  return true;
}

// false = klient zrezygnował
export async function dodajKlucz(haslo, nazwa) {
  const p = await wyslij('/api/passkey/dodaj', { haslo });
  const klucz = await zapytajUrzadzenie(() => navigator.credentials.create({ publicKey: {
    challenge: naBajty(p.wyzwanie), rp: { id: p.domena, name: document.title.split(' – ').at(-1) },
    user: { id: new TextEncoder().encode(p.konto), name: p.email, displayName: p.email },
    pubKeyCredParams: [{ type: 'public-key', alg: -7 }, { type: 'public-key', alg: -257 }],
    excludeCredentials: p.klucze.map(id => ({ type: 'public-key', id: naBajty(id) })),
    authenticatorSelection: { residentKey: 'required', userVerification: 'required' }, attestation: 'none' } }));
  if (!klucz) return false;
  const o = klucz.response;
  await wyslij('/api/passkey/zapisz', { klient: naTekst(o.clientDataJSON), urzadzenie: naTekst(o.getAuthenticatorData()), klucz: naTekst(o.getPublicKey()), nazwa });
  return true;
}

export function przyciskLogowania(zalogowany) {
  const blad = el('p', { className: 'blad', role: 'alert' });
  const przycisk = el('button', { type: 'button', className: 'drugi', onclick: async () => {
    przycisk.disabled = true;
    blad.textContent = '';
    try {
      if (await zalogujKluczem()) await zalogowany();
    } catch (problem) {
      blad.textContent = problem.message;
    }
    przycisk.disabled = false;
  } }, 'Zaloguj się kluczem dostępu (passkey)');
  return el('div', { className: 'bez-hasla' }, el('p', { className: 'szary' }, 'Bez hasła: odciskiem palca, twarzą albo PIN-em urządzenia.'), przycisk, blad);
}
