# TASKS — logstat

Statuts : `todo` · `doing` · `done` (preuve = commande réellement lancée). Tout est séquentiel par défaut ; « parallélisable » = pourrait l'être, sans que ce soit décidé (voir D-08).

## Étape B — Fondations
| Id | Tâche | Dép. | Parallélisable | Statut | Validation |
|---|---|---|---|---|---|
| B1 | `git init`, config locale, `.gitignore`, LICENSE MIT, dépôt privé `gh repo create logstat --private`, vérif attribution Claude Code désactivée | A validée | non (base de tout) | done | `git log -1 --format=%B` sans mention d'IA ; `gh repo view --json isPrivate` = true |
| B2 | `CMakeLists.txt` + `CMakePresets.json` (debug, release, asan-ubsan, tsan), squelette `src/` `tests/` `tools/` | B1 | non | done | 4 presets configurent et compilent |
| B3 | `.clang-format`, `.clang-tidy`, GoogleTest via FetchContent, 1 test factice | B2 | non (touche le même CMake) | done | `ctest` vert sur les 4 presets |
| B4 | `README.md`, `CLAUDE.md` (court), docs/HANDOFF.md | B3 | oui (docs seuls) mais trivial | done | relecture |
| B5 | CI GitHub Actions : release → asan-ubsan → tsan | B3 | non | done (run 45831063865 : 3 jobs verts) | `gh run list` : 3 jobs verts |

## Étape C — Exécution
| Id | Tâche | Dép. | Parallélisable | Statut | Validation |
|---|---|---|---|---|---|
| C1 | Analyse d'une ligne (`line_parser`), tests d'abord (valides, invalides, limites §5) | B5 | non | done | tests verts, 3 sanitizers |
| C2 | `Stats` (add, merge) + `report` percentiles (nearest-rank) | C1 | non | done | tests unitaires dont merge commutatif |
| C3 | `MappedFile` RAII + `analyze_sequential` = RÉFÉRENCE | C2 | non | done | tests sur petits fichiers, fichier vide, dernière ligne sans `\n`, `\r\n` |
| C4 | `chunker` (blocs alignés sur les lignes) | C3 | non | done | propriété : union des blocs = toutes les lignes, une fois chacune, tailles de bloc 1,2,3,7,… |
| C5 | `analyze_parallel` (threads, partiels, fusion) | C4 | non | done | test d'équivalence N=1,2,4,8 = référence ; TSan propre |
| C5b | Variante `analyze_pool` : pool de threads + file de tâches sous mutex (`jthread`, `condition_variable`), même fonction `process(bloc, stats)` | C5 | non | done | équivalence N=1,2,4,8 = référence ; TSan propre ; verrou documenté |
| C5c | Variante `analyze_static` : N tranches statiques (référence de comparaison, ~10 lignes) | C5 | non | done | équivalence N=1,2,4,8 = référence ; TSan propre |
| C6 | `report` texte + JSON | C2 | oui (indépendant de C3–C5) | done | tests de sortie, JSON valide (vérifié avec `python3 -m json.tool`) |
| C7 | `cli` + `main` (option interne `--model` pour choisir le modèle, utilisée par les mesures) | C5, C5b, C6 | non | done | tests d'options, codes de sortie 0/1/2 |
| C8 | `tools/loggen` reproductible (graine fixe, 1 M lignes) | C1 | oui (indépendant de C2–C7) | done | deux générations → `sha256sum` identiques |
| C9 | Mesures 1/2/4/8/16 threads pour chaque modèle (blocs+atomique, pool, et tranches statiques en référence), ≥ 5 exécutions, médiane, écart, pic mémoire (`/usr/bin/time -v`) ; seul sur la machine | C7, C8 | **non** (la mesure exige la machine seule) | done (docs/PERF.md) | tableau dans README + commande exacte |
| C10 | Optimisations justifiées par C9 uniquement (sinon « aucune ») | C9 | non | done (D-09 : +5 à +10 %) | gain mesuré avant/après |

## Étape D — Vérification finale
| Id | Tâche | Dép. | Parallélisable | Statut | Validation |
|---|---|---|---|---|---|
| D1 | Build release, tests, ASan/UBSan, TSan, clang-tidy : sorties réelles | C10 | non | done (sorties réelles : 41 tests verts x3 presets, tidy 0) | sorties montrées |
| D2 | Push, CI verte (`gh run watch`) | D1 | non | done (CI verte) | `gh run list` |
| D3 | Revue du diff global (secrets, TODO, `new`/`delete`, verrous non documentés, mentions d'IA) | D2 | non | done (revue : rien à corriger) | liste de contrôle |
| D4 | Rapport final (10 lignes max) | D3 | non | done (rapport rendu) | — |

Chaque tâche : mise à jour de ce fichier + un commit. Fin d'étape : `docs/HANDOFF.md`.
