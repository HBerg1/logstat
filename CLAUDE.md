# logstat

Outil CLI C++23 : analyse parallèle de logs d'accès web. Voir `docs/SPEC.md`, `docs/PLAN.md`,
`docs/DECISIONS.md`, `docs/TASKS.md`. Reprise : lire ce fichier, TASKS.md et HANDOFF.md.

## Structure
`src/` bibliothèque `logstat_core` + `main.cpp` · `tests/` GoogleTest · `tools/loggen.cpp` générateur.

## Commandes (depuis la racine)
- Configurer/compiler/tester : `cmake --preset <p> && cmake --build --preset <p> && ctest --preset <p>`
  avec `<p>` = `debug` | `release` | `asan-ubsan` | `tsan`
- Format : `clang-format-20 -i src/* tests/*.cpp tools/*.cpp`
- Lint : `cmake --preset clang && clang-tidy-20 -p build/clang <fichiers .cpp>`
- Mesures : seul sur la machine, preset `release` (commande exacte dans le README quand C9 sera fait)

## Conventions
RAII, `const` par défaut, `std::span`/`std::string_view`, pas d'exceptions dans la boucle chaude
(`std::expected`), pas d'état modifiable partagé sans mécanisme commenté, tout verrou documenté
(ce qu'il protège), aucune variable globale modifiable.

## Commits
Messages courts, à l'impératif, en français. Aucune mention d'IA, aucun Co-Authored-By.
Pas de commit/push sans demande. `main` + branches `feat/...`.

## Interdits
`new`/`delete`/`malloc` nus ; `reinterpret_cast` sans justification écrite ; suppression TSan sans
justification ; secrets, vraies IP ou vraies données ; dépôt public ; toucher à `~/.claude`.
