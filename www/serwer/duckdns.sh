#!/usr/bin/env bash
# Mówi DuckDNS, pod jakim adresem IP jest teraz ten serwer (domowy internet często go zmienia).
# Uruchamia go co 5 minut duckdns.timer; nazwa jest z config.txt, a token z secrets.txt.
set -euo pipefail
cd /var/lib/strona-wypozyczalni
nazwa="$(sed -n 's|^adres_strony=https://\([a-z0-9-]*\)\.duckdns\.org.*|\1|p' config.txt)"
token="$(sed -n 's|^duckdns_token=\([a-f0-9-]*\).*|\1|p' secrets.txt)"
[[ -n "$nazwa" && -n "$token" ]] || { echo "Brak duckdns_token w secrets.txt – adres trzeba ustawić na duckdns.org ręcznie"; exit 0; }
# Adres z tokenem idzie wejściem, żeby nie było go widać na liście uruchomionych programów
wynik="$(printf 'url = "https://www.duckdns.org/update?domains=%s&token=%s&ip="\n' "$nazwa" "$token" | curl --silent --show-error --max-time 20 --config -)"
[[ "$wynik" == OK* ]] || { echo "DuckDNS nie przyjął zmiany – sprawdź nazwę i token"; exit 1; }
