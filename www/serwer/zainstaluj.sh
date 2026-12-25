#!/usr/bin/env bash
# Strona WWW na serwerze z Ubuntu 26.04: budowanie, usługa systemowa i https (Caddy).
# Uruchomić z folderu repozytorium:  sudo www/serwer/zainstaluj.sh adres-strony.pl
# Darmowy adres z duckdns.org też działa:  sudo www/serwer/zainstaluj.sh nazwa.duckdns.org
# To samo polecenie po „git pull” wgrywa nową wersję; ustawienia i dane zostają.
set -euo pipefail

adres="${1:-}"
tu="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$tu/../.." && pwd)"
dane=/var/lib/strona-wypozyczalni

if [[ ! "$adres" =~ ^([a-z0-9]([a-z0-9-]*[a-z0-9])?\.)+[a-z]{2,}$ ]]; then
    echo "Podaj domenę bez https://, np.: sudo $0 wypozyczalnia.example.pl" >&2
    exit 1
fi
if [[ $EUID -ne 0 ]]; then
    echo "Uruchom przez sudo." >&2
    exit 1
fi

echo "== 1/4 Pakiety"
apt-get update -q
apt-get install -y -q cmake g++ qt6-base-dev qt6-serialport-dev libssl-dev caddy curl

echo "== 2/4 Budowanie (kilka minut)"
cmake -S "$repo/app" -B "$repo/app/build-serwer" -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build "$repo/app/build-serwer" --target strona_www --parallel 2
install -m 755 "$repo/app/build-serwer/www/strona_www" /usr/local/bin/strona_www

echo "== 3/4 Dane i ustawienia w $dane"
id strona > /dev/null 2>&1 || useradd --system --home-dir "$dane" --shell /usr/sbin/nologin strona
install -d -o strona -g strona -m 750 "$dane"
# Brakujące pliki w dane/ strona sama skopiuje z przykładowych; te, które już są, zostają bez zmian
cp -r "$repo/app/dane_przykladowe" "$dane/"
chown -R strona:strona "$dane/dane_przykladowe"
if [[ ! -e "$dane/config.txt" ]]; then
    sed "s|^adres_strony=.*|adres_strony=https://$adres|" "$repo/app/config.example.txt" > "$dane/config.txt"
fi
[[ -e "$dane/secrets.txt" ]] || cp "$repo/app/secrets.example.txt" "$dane/secrets.txt"
chown root:strona "$dane/config.txt" "$dane/secrets.txt"
chmod 640 "$dane/config.txt" "$dane/secrets.txt"

echo "== 4/4 Usługa i https"
install -m 644 "$tu/strona-wypozyczalni.service" /etc/systemd/system/
nowy="$(mktemp)"
trap 'rm -f "$nowy"' EXIT
sed "s|ADRES_STRONY {|$adres {|" "$tu/Caddyfile" > "$nowy"
caddy validate --adapter caddyfile --config "$nowy" > /dev/null
if ! cmp -s "$nowy" /etc/caddy/Caddyfile; then
    [[ -e /etc/caddy/Caddyfile ]] && cp /etc/caddy/Caddyfile "/etc/caddy/Caddyfile.$(date +%Y%m%d-%H%M%S)"
    install -m 644 "$nowy" /etc/caddy/Caddyfile
fi
if [[ "$adres" == *.duckdns.org ]]; then
    install -m 755 "$tu/duckdns.sh" /usr/local/bin/strona-duckdns
    install -m 644 "$tu/duckdns.service" "$tu/duckdns.timer" /etc/systemd/system/
fi
systemctl daemon-reload
systemctl enable -q strona-wypozyczalni caddy

if ! grep -q '^supabase_klucz=sb_secret_' "$dane/secrets.txt" || grep -q 'TWOJ-PROJEKT' "$dane/config.txt"; then
    echo
    echo "Zostało wpisać ustawienia (sudo nano …), a potem uruchomić to polecenie jeszcze raz:"
    echo "  $dane/config.txt    serwer_url oraz skrzynka (smtp_serwer, smtp_login)"
    echo "  $dane/secrets.txt   klucz tajny Supabase i hasło do skrzynki"
    [[ "$adres" != *.duckdns.org ]] || echo "                      oraz duckdns_token (ze strony duckdns.org, po zalogowaniu)"
    exit 0
fi
if [[ "$adres" == *.duckdns.org ]]; then
    systemctl enable -q --now duckdns.timer
    systemctl start duckdns.service || journalctl -u duckdns -n 5 --no-pager
fi
systemctl restart strona-wypozyczalni
systemctl reload-or-restart caddy
sleep 3
systemctl is-active --quiet strona-wypozyczalni || { journalctl -u strona-wypozyczalni -n 20 --no-pager; exit 1; }
echo
echo "Gotowe: https://$adres (certyfikat pojawi się po chwili, jeśli domena wskazuje na ten serwer)."
echo "Zapora: z zewnątrz potrzebne są tylko porty 22 (ssh), 80 i 443."
