#!/usr/bin/env python3
"""Générateur de logs « réalistes » (synthétiques) pour tester logstat hors du cas régulier de loggen.

Usage : python3 tools/realgen.py <fichier> [--lines N] [--seed S]

Traits réalistes ajoutés par rapport à loggen :
- très nombreuses URL distinctes, popularité de type Zipf (quelques URL très chaudes, longue traîne),
  avec identifiants et paramètres de requête (longueurs de ligne très variables, 60 à 2000+ octets) ;
- trafic par rafales (taux horaire sinusoïdal + pics) sur 24 h ;
- latences à longue traîne (lognormale par type de ressource, quelques timeouts) ;
- robots/scanners (404 sur /wp-login.php, /.env, ...), requêtes d'attaque à URL très longue ;
- ~0,2 % de lignes invalides dispersées, UNE zone corrompue de plusieurs milliers de lignes
  consécutives (lignes bon marché à analyser), et quelques lignes > 64 Kio.
Adresses : plages de documentation uniquement (RFC 5737 / RFC 3849). Aucune vraie donnée.
"""
import argparse, bisect, math, random

MONTHS = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("path")
    ap.add_argument("--lines", type=int, default=2_000_000)
    ap.add_argument("--seed", type=int, default=2026)
    a = ap.parse_args()
    rnd = random.Random(a.seed)
    n = a.lines

    # Catalogue d'URL : 400 000 ressources, popularité Zipf (exposant ~1).
    kinds = ["api", "static", "page", "search", "user"]
    catalog = []
    for i in range(400_000):
        k = kinds[i % 5]
        if k == "api":
            catalog.append((k, f"/api/v2/items/{i}/details"))
        elif k == "static":
            catalog.append((k, f"/static/assets/img_{i}.{rnd.choice(['png', 'jpg', 'css', 'js'])}"))
        elif k == "page":
            catalog.append((k, f"/blog/{2015 + i % 12}/post-{i}"))
        elif k == "search":
            catalog.append((k, "/search"))
        else:
            catalog.append((k, f"/users/{i * 7}/profile"))
    weights = [1.0 / (r + 1) for r in range(len(catalog))]
    cum, s = [], 0.0
    for w in weights:
        s += w
        cum.append(s)
    total_w = s

    def pick():
        return catalog[min(bisect.bisect_left(cum, rnd.random() * total_w), len(catalog) - 1)]

    # Taux horaire : jour/nuit + pics. On avance l'horloge de 1/taux secondes par ligne.
    def rate(t):
        base = 0.55 + 0.45 * math.sin((t / 86400.0) * 2 * math.pi - math.pi / 2)  # 0.1..1.0
        spike = 3.0 if (int(t) // 600) % 17 == 5 else 1.0                        # rafale toutes ~3 h
        return max(0.05, base) * spike

    # Zone corrompue : lignes consécutives de bruit (bon marché à analyser) à ~40 % du fichier.
    corrupt_start, corrupt_len = int(n * 0.40), min(6000, n // 20)
    giant = {int(n * 0.25), int(n * 0.75)}  # lignes > 64 Kio

    start_day = 1_795_000_000 // 86400 * 86400  # un jour de fin 2026, en secondes UTC
    t = float(start_day)
    avg_per_sec = n / 86400.0
    sizes_codes = [200] * 78 + [304] * 6 + [301] * 3 + [404] * 6 + [403] * 2 + [500] * 2 + [502] + [503] + [429]
    scanners = ["/wp-login.php", "/.env", "/phpmyadmin/index.php", "/admin", "/.git/config", "/xmlrpc.php"]

    with open(a.path, "w", encoding="ascii", newline="\n") as out:
        buf = []
        for i in range(n):
            t += 1.0 / (avg_per_sec * rate(t - start_day) * 1.0)
            if t - start_day >= 86400:
                t = float(start_day)
            ts = int(t)
            day = ts // 86400
            sod = ts % 86400
            # date civile à partir des secondes (algorithme standard)
            z = day + 719468
            era = z // 146097
            doe = z - era * 146097
            yoe = (doe - doe // 1460 + doe // 36524 - doe // 146096) // 365
            y = yoe + era * 400
            doy = doe - (365 * yoe + yoe // 4 - yoe // 100)
            mp = (5 * doy + 2) // 153
            d = doy - (153 * mp + 2) // 5 + 1
            m = mp + 3 if mp < 10 else mp - 9
            y += 1 if m <= 2 else 0
            stamp = f"{d:02d}/{MONTHS[m - 1]}/{y}:{sod // 3600:02d}:{sod % 3600 // 60:02d}:{sod % 60:02d} +0000"

            if i in giant:
                buf.append("192.0.2.1 - - [" + stamp + '] "GET /' + "A" * 70_000 + ' HTTP/1.1" 414 0 0.001\n')
                continue
            if corrupt_start <= i < corrupt_start + corrupt_len:
                buf.append("\x7f".replace("\x7f", "#") + "".join(rnd.choice("abcdef0123456789 ") for _ in range(rnd.randint(20, 200))) + "\n")
                continue
            if rnd.random() < 0.002:  # invalide dispersé
                buf.append(rnd.choice(["", "-", "GET /broken HTTP/1.1", '192.0.2.9 - - [bad] "GET / HTTP/1.1" 200 1 0.1', "192.0.2.9 - - [" + stamp + '] "GET /x HTTP/1.1" 200 1']) + "\n")
                continue

            r = rnd.random()
            if r < 0.5:
                ip = f"192.0.2.{rnd.randint(1, 254)}"
            elif r < 0.8:
                ip = f"198.51.100.{rnd.randint(1, 254)}"
            elif r < 0.95:
                ip = f"203.0.113.{rnd.randint(1, 254)}"
            else:
                ip = f"2001:db8::{rnd.randint(1, 65535):x}"  # IPv6 documentation

            kind, url = pick()
            method = "GET"
            status = rnd.choice(sizes_codes)
            if rnd.random() < 0.01:  # robot / scanner
                url, kind, status = rnd.choice(scanners), "scan", rnd.choice([404, 404, 403, 200])
            elif rnd.random() < 0.0005:  # requête d'attaque, URL très longue
                url, kind, status = "/search?q=" + "%27%20OR%201%3D1--" * rnd.randint(20, 120), "search", 400
            else:
                if kind == "search":
                    url += "?q=" + "".join(rnd.choice("abcdefghij") for _ in range(rnd.randint(3, 40))) + f"&page={rnd.randint(1, 50)}&sort={rnd.choice(['new', 'top'])}"
                elif kind == "api" and rnd.random() < 0.3:
                    url += f"?fields={'%2C'.join(rnd.choice(['id', 'name', 'price', 'stock', 'tags']) for _ in range(rnd.randint(1, 5)))}&v={rnd.randint(1, 9)}"
                if kind in ("api", "user") and rnd.random() < 0.15:
                    method = rnd.choice(["POST", "PUT", "DELETE"])
            mu = {"static": 0.002, "page": 0.03, "api": 0.04, "user": 0.06, "search": 0.3, "scan": 0.005}[kind]
            lat = mu * math.exp(rnd.gauss(0, 0.9))
            if rnd.random() < 0.002:
                lat = rnd.choice([30.0, 60.0, 120.0])  # timeouts
            if rnd.random() < 0.00001:
                lat = 99999.0  # latence absurde : doit être plafonnée, ligne reste valide
            size = 0 if status in (304, 301) else int(rnd.lognormvariate(8, 1.4))
            buf.append(f'{ip} - - [{stamp}] "{method} {url} HTTP/1.1" {status} {size} {lat:.3f}\n')
            if len(buf) >= 20000:
                out.write("".join(buf))
                buf = []
        out.write("".join(buf))


main()
