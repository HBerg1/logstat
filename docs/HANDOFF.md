# HANDOFF

## Où j'en suis
Étapes A à D terminées. Projet livré ; voir le rapport final.
- Fonctionnel : `logstat` (CLI), `loggen` (générateur), `tools/bench.py` (mesures).
- Tests : 41 verts (debug, release, asan-ubsan, tsan, clang). clang-tidy : 0 avertissement.
- Mesures : docs/PERF.md. Décisions : docs/DECISIONS.md (D-02 tranchée : `blocks` par défaut, D-09).
- Erreurs et corrections : docs/ERRORS.md (E1 à E5).

## Prochaine tâche
Aucune obligatoire. Pistes : ajouter clang-tidy à la CI ; décider du sort de la variante `pool` (D-02) ; mesurer la lecture à froid et des logs réels.

## Pièges
- `g++` par défaut = 13 ; les presets forcent `g++-14` ; le lint utilise le preset `clang` (`build/clang`).
- TSan : tests lancés via `setarch -R` (E2). Hors CMake : `setarch -R build/tsan/logstat ...`.
- Email git du dépôt = noreply GitHub (E1). Push : `git -c credential.helper= -c credential.helper='!gh auth git-credential' push`.
- Heredoc bash : toujours `<<'EOF'` si le texte contient des accents graves (E5).
- Mesures : seul sur la machine ; valeurs absolues instables d'une série à l'autre : comparer en A/B entrelacé.
- `data/` (logs générés) est ignoré par git : `build/release/loggen data/a.log`.

## Commandes utiles
`cmake --preset <p> && cmake --build --preset <p> && ctest --preset <p>` (p = debug|release|asan-ubsan|tsan|clang)
`clang-tidy-20 -p build/clang src/*.cpp tools/*.cpp tests/*.cpp`
`python3 tools/bench.py build/release/logstat data/a.log --runs 9`
