# HANDOFF

## Où j'en suis
Étape B terminée : fondations poussées sur le dépôt privé HBerg1/logstat, CI verte (release, asan-ubsan, tsan).
Erreurs et corrections : docs/ERRORS.md.

## Prochaine tâche
C1 : analyse d'une ligne (`line_parser`), tests d'abord. Attendre l'accord de l'utilisateur avant l'étape C.

## Pièges
- `g++` par défaut = 13 ; les presets forcent `g++-14` ; le lint utilise le preset `clang`.
- TSan : tests lancés via `setarch -R` (E2).
- Email git du dépôt = noreply GitHub (E1). Push : `git -c credential.helper= -c credential.helper='!gh auth git-credential' push`.
- Décision D-02 : modèles blocs+atomique (C5), pool (C5b), tranches statiques (C5c), comparés en C9.

## Commandes utiles
`cmake --preset <p> && cmake --build --preset <p> && ctest --preset <p>` (p = debug|release|asan-ubsan|tsan|clang)
