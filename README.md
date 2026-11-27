# logstat

Outil en ligne de commande C++23 qui analyse en parallèle de gros fichiers de logs d'accès web
et produit des statistiques (codes HTTP, taux d'erreur par minute, top URL, latence moyenne et
percentiles p50/p95/p99, lignes invalides comptées). Sortie texte ou JSON.

> État : fonctionnel. Voir `docs/TASKS.md` et `docs/PERF.md`.

## Méthode de développement
Projet développé avec Claude Code, en développement piloté par spécification : la spec, le plan, les tâches et les décisions sont dans `docs/`, relus et validés par l'auteur.

## Compilation
Prérequis (Ubuntu 24.04) : `g++-14`, `cmake` ≥ 3.28, `ninja-build` ; `clang-20`, `clang-tidy-20`,
`clang-format-20` pour la qualité.

```
cmake --preset release && cmake --build --preset release && ctest --preset release
```
Presets : `debug`, `release`, `asan-ubsan`, `tsan`, `clang` (analyse statique : `clang-tidy` et `clang-format` tournent aussi en CI).

## Utilisation
```
logstat <fichier...> [--threads N] [--format text|json] [--top K]
build/release/loggen data/a.log        # 1 million de lignes, graine fixe (reproductible)
```
Défaut : N = nombre de cœurs, `--format text`, `--top 10`. Codes de sortie : 0 succès, 1 usage, 2 fichier illisible.
Options avancées (mesures) : `--model blocks|pool|static|sequential`, `--block-size B`.

## Résultats de performance
Machine : AMD Ryzen 7 7800X3D (8 cœurs / 16 threads), WSL2, g++-14.2 Release. Fichier : 1 000 000 lignes (89,6 Mo), en cache de pages.
Commande : `python3 tools/bench.py build/release/logstat data/a.log --runs 9` (médiane de 9 exécutions, plus 1 d'échauffement).

| modèle | threads | médiane (s) | min (s) | max (s) | écart-type (s) | accélération | pic mémoire médian (Mio) |
|---|---|---|---|---|---|---|---|
| sequential | 1 | 0.159 | 0.157 | 0.162 | 0.002 | x1.00 | 97 |
| static | 1 | 0.162 | 0.151 | 0.167 | 0.005 | x0.98 | 97 |
| static | 2 | 0.093 | 0.091 | 0.095 | 0.001 | x1.71 | 99 |
| static | 4 | 0.065 | 0.064 | 0.077 | 0.005 | x2.44 | 100 |
| static | 8 | 0.054 | 0.051 | 0.057 | 0.002 | x2.96 | 99 |
| static | 16 | 0.049 | 0.046 | 0.051 | 0.001 | x3.28 | 100 |
| blocks | 1 | 0.152 | 0.151 | 0.160 | 0.003 | x1.05 | 97 |
| blocks | 2 | 0.094 | 0.093 | 0.106 | 0.005 | x1.69 | 99 |
| blocks | 4 | 0.071 | 0.067 | 0.074 | 0.003 | x2.24 | 101 |
| blocks | 8 | 0.053 | 0.049 | 0.057 | 0.003 | x3.02 | 99 |
| blocks | 16 | 0.046 | 0.044 | 0.048 | 0.001 | x3.45 | 101 |
| pool | 1 | 0.152 | 0.148 | 0.157 | 0.003 | x1.05 | 97 |
| pool | 2 | 0.094 | 0.092 | 0.098 | 0.003 | x1.70 | 99 |
| pool | 4 | 0.070 | 0.068 | 0.074 | 0.002 | x2.29 | 101 |
| pool | 8 | 0.055 | 0.049 | 0.059 | 0.003 | x2.91 | 100 |
| pool | 16 | 0.050 | 0.049 | 0.053 | 0.001 | x3.18 | 101 |

- Gain réel : **x3,0 à 8 threads, x3,4 à 16 threads** (modèle `blocks`), pas x8 ni x16.
- Ce qui limite : la loi d'Amdahl (≈ 30 ms séquentiels : fusion, résumé, démarrage) et le SMT (16 threads logiques = 8 cœurs physiques).
- Sur un fichier inégal, `blocks` et `pool` battent `static` ; `blocks` ≈ `pool`. Détails, avant/après et limites : `docs/PERF.md`.
- Les valeurs absolues dérivent d'une série à l'autre sur ce poste : comparez toujours dans une même série.
- Sur un log plus réaliste (`tools/realgen.py`, 2 M lignes, 187 000 URL distinctes) le gain tombe à x1,8 : la fusion séquentielle des tables d'URL domine. `blocks` ≈ `pool`, sauf `pool` avec de très petits blocs et 16 threads (jusqu'à 3 fois plus lent). Voir `docs/PERF.md`.

## Documentation
`docs/SPEC.md`, `docs/PLAN.md`, `docs/DECISIONS.md`, `docs/TASKS.md`, `docs/PERF.md`, `docs/ERRORS.md`.

## Licence
MIT.
