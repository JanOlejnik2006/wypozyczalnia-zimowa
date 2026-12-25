// Wygląd strony: jak w systemie (domyślnie), jasny albo ciemny. Wybór zostaje w przeglądarce (opisany na stronie /cookies).
// Zwykły skrypt w <head>, a nie moduł: działa przed pierwszym narysowaniem strony, więc nie ma błysku złego koloru.
{
  const system = matchMedia('(prefers-color-scheme: dark)');
  let wybor = '';   // puste = jak w systemie
  const odczytaj = () => {
    try { wybor = localStorage.motyw || ''; } catch { /* pamięć wyłączona – wybór działa do odświeżenia */ }
  };
  const ustaw = () => {
    if (wybor !== 'jasny' && wybor !== 'ciemny') wybor = '';
    document.documentElement.dataset.motyw = wybor || (system.matches ? 'ciemny' : 'jasny');
    const lista = document.getElementById('motyw');
    if (lista) lista.value = wybor;
  };

  odczytaj();
  ustaw();
  system.addEventListener('change', ustaw);
  addEventListener('storage', () => { odczytaj(); ustaw(); });   // zmiana w innej karcie
  document.addEventListener('DOMContentLoaded', () => {
    const lista = document.getElementById('motyw');
    lista.parentElement.hidden = false;   // bez skryptów wybór by nie działał, więc go nie widać
    lista.addEventListener('change', () => {
      wybor = lista.value;
      try {
        if (wybor) localStorage.motyw = wybor;
        else localStorage.removeItem('motyw');
      } catch { /* j.w. */ }
      ustaw();
    });
    ustaw();
  });
}
