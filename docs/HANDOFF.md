# HANDOFF

## Où j'en suis
Étape B (fondations) : B1–B4 faits localement (voir TASKS.md). B5 (CI) écrite, non vérifiée.
Push bloqué par E1 (email privé), voir docs/ERRORS.md.

## Prochaine tâche
Résoudre E1, pousser, vérifier la CI (B5), puis C1 (analyse d'une ligne, tests d'abord).

## Pièges
- `g++` par défaut = 13 ; les presets forcent `g++-14`.
- TSan : lancé via `setarch -R` (E2).

## Commandes utiles
`cmake --preset tsan && cmake --build --preset tsan && ctest --preset tsan`
