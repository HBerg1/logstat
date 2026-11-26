#!/usr/bin/env python3
"""Mesure logstat : temps (mur) et pic mémoire, pour chaque modèle et nombre de threads.

Usage : python3 tools/bench.py <logstat> <fichier.log> [--runs 7]
À lancer SEUL sur la machine (aucun autre travail lourd en parallèle).
Chaque configuration : 1 exécution d'échauffement (ignorée) puis `runs` exécutions mesurées.
Temps = horloge murale (perf_counter) ; pic mémoire = %M de /usr/bin/time (Kio).
"""
import argparse, os, platform, statistics, subprocess, sys, time

def run_once(cmd):
    t0 = time.perf_counter()
    p = subprocess.run(["/usr/bin/time", "-f", "%M"] + cmd, stdout=subprocess.DEVNULL,
                       stderr=subprocess.PIPE, text=True)
    dt = time.perf_counter() - t0
    if p.returncode != 0:
        sys.exit(f"échec : {cmd}\n{p.stderr}")
    return dt, int(p.stderr.strip().splitlines()[-1])

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("logstat"); ap.add_argument("logfile")
    ap.add_argument("--runs", type=int, default=7)
    ap.add_argument("--threads", default="1,2,4,8,16")
    ap.add_argument("--extra", default="", help="options supplémentaires (ex: --block-size 1048576)")
    a = ap.parse_args()
    extra = a.extra.split()
    configs = [("sequential", 1)] + [(m, int(n)) for m in ("static", "blocks", "pool") for n in a.threads.split(",")]
    print(f"machine : {platform.node() and 'WSL2'} {platform.platform()} ; cœurs logiques : {os.cpu_count()}")
    print(f"fichier : {a.logfile} ({os.path.getsize(a.logfile)} octets) ; exécutions mesurées par config : {a.runs} (+1 échauffement)")
    print()
    print("| modèle | threads | médiane (s) | min (s) | max (s) | écart-type (s) | accélération | pic mémoire médian (Mio) |")
    print("|---|---|---|---|---|---|---|---|")
    base = None
    for model, n in configs:
        cmd = [a.logstat, a.logfile, "--model", model, "--threads", str(n), "--format", "json"] + extra
        run_once(cmd)
        res = [run_once(cmd) for _ in range(a.runs)]
        times = [r[0] for r in res]; mem = [r[1] for r in res]
        med = statistics.median(times)
        if base is None: base = med
        sd = statistics.stdev(times) if len(times) > 1 else 0.0
        print(f"| {model} | {n} | {med:.3f} | {min(times):.3f} | {max(times):.3f} | {sd:.3f} | x{base/med:.2f} | {statistics.median(mem)/1024:.0f} |", flush=True)

main()
