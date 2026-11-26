# logstat

Outil en ligne de commande C++23 qui analyse en parallèle de gros fichiers de logs d'accès web
et produit des statistiques (codes HTTP, taux d'erreur par minute, top URL, latence moyenne et
percentiles p50/p95/p99, lignes invalides comptées). Sortie texte ou JSON.

> État : fondations (étape B). L'analyse n'est pas encore implémentée. Voir `docs/TASKS.md`.

## Compilation
Prérequis (Ubuntu 24.04) : `g++-14`, `cmake` ≥ 3.28, `ninja-build` ; `clang-20`, `clang-tidy-20`,
`clang-format-20` pour la qualité.

```
cmake --preset release && cmake --build --preset release && ctest --preset release
```
Presets : `debug`, `release`, `asan-ubsan`, `tsan`.

## Utilisation (cible)
```
logstat <fichier...> --threads N --format text|json --top 10
```

## Résultats de performance
À venir (étape C9) : tableau 1 vs N threads avec machine, commande exacte, nombre d'exécutions
et médiane.

## Documentation
`docs/SPEC.md`, `docs/PLAN.md`, `docs/DECISIONS.md`, `docs/TASKS.md`.

## Licence
MIT.
