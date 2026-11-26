# PERF — mesures logstat

Toutes les valeurs ci-dessous viennent de commandes réellement exécutées le 26/11/2026.

## Conditions
- Machine : AMD Ryzen 7 7800X3D (8 cœurs, 16 threads logiques), 15 Gio RAM, WSL2 (noyau 6.18.58.1), système de fichiers ext4 Linux.
- Compilateur : g++-14.2.0, preset `release` (CMake Release). Binaire : `build/release/logstat`.
- Fichier : `data/a.log` = `build/release/loggen data/a.log` (1 000 000 lignes, graine 42, 89 572 689 octets, sha256 commençant par `0b0b8e8a`).
- Fichier lu depuis le cache de pages (échauffement avant chaque configuration) : on ne mesure PAS le disque.
- Aucune autre tâche lourde en parallèle ; la session Claude Code elle-même tourne (charge ≈ 1,0–1,5).
- Temps = horloge murale du processus entier (lancement, mmap, analyse, fusion, sortie JSON). Pic mémoire = `%M` de `/usr/bin/time`.
- **Reproduire** : `cmake --preset release && cmake --build --preset release && build/release/loggen data/a.log && python3 tools/bench.py build/release/logstat data/a.log --runs 9`
- **Limite** : les valeurs absolues dérivent d'une série à l'autre (le mono-thread est passé de 0,140 s à 0,172 s en une heure sur ce poste WSL2). Seules les comparaisons entrelacées (A/B) ou faites dans une même série sont fiables.

## Résultats principaux (9 exécutions mesurées par ligne, médiane)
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

## Avant/après l'optimisation C10 (comparaison A/B entrelacée, 15 paires)
Remplacement du tri complet des latences par une sélection (`nth_element`) : voir DECISIONS D-09.

| config | ancien (médiane) | nouveau (médiane) | gain |
|---|---|---|---|
| sequential | 172,2 ms | 164,5 ms | +4,5 % |
| blocks, 8 threads | 61,6 ms | 55,8 ms | +9,4 % |
| blocks, 16 threads | 56,5 ms | 51,0 ms | +9,8 % |

## Fichier inégal (`data/skew.log` : 700 000 lignes invalides courtes puis 300 000 lignes valides)
Teste l'équilibrage de charge. 9 exécutions, médiane.

| modèle | threads | médiane (s) | min (s) | max (s) | écart-type (s) | accélération | pic mémoire médian (Mio) |
|---|---|---|---|---|---|---|---|
| sequential | 1 | 0.084 | 0.082 | 0.085 | 0.001 | x1.00 | 91 |
| static | 4 | 0.044 | 0.043 | 0.045 | 0.001 | x1.92 | 92 |
| static | 8 | 0.032 | 0.029 | 0.035 | 0.002 | x2.62 | 92 |
| static | 16 | 0.025 | 0.025 | 0.027 | 0.001 | x3.29 | 92 |
| blocks | 4 | 0.033 | 0.032 | 0.034 | 0.001 | x2.53 | 92 |
| blocks | 8 | 0.025 | 0.024 | 0.027 | 0.001 | x3.29 | 93 |
| blocks | 16 | 0.024 | 0.022 | 0.026 | 0.001 | x3.49 | 93 |
| pool | 4 | 0.033 | 0.032 | 0.037 | 0.001 | x2.54 | 92 |
| pool | 8 | 0.024 | 0.023 | 0.027 | 0.001 | x3.42 | 93 |
| pool | 16 | 0.024 | 0.023 | 0.026 | 0.001 | x3.44 | 93 |

## Analyse
- **Décomposition mono-thread** (programme jetable, 1 M lignes, avant C10) : analyse + agrégation ≈ 130 ms ; tri complet des latences ≈ 21 ms (supprimé depuis) ; fusion de 16 partiels ≈ 4 ms ; résumé + JSON ≈ 5 ms ; mmap ≈ 0 ms.
- **Loi d'Amdahl** : partie séquentielle (tri + fusion + résumé + démarrage) ≈ 30–35 ms avant C10. Prévision à 8 threads : 130/8 + 35 ≈ 51 ms ; mesuré : 50–55 ms. Le modèle explique bien le plafond.
- **Accélération réelle** : x3,0 à 8 threads et x3,4 à 16 threads (fichier homogène), loin du x8 / x16 idéal. Cause principale : la partie séquentielle (≈ 20 % du temps mono-thread).
- **16 threads logiques = 8 cœurs physiques + SMT** : passer de 8 à 16 threads rapporte peu (+5 à +15 %).
- **Mémoire** : ≈ 97–102 Mio quel que soit le modèle ; dominée par les pages du fichier mappé comptées dans le pic et par les latences (4 Mio). Les partiels par thread coûtent peu (≈ +5 Mio à 16 threads). Non vérifié : la répartition exacte.
- **Modèles** : sur fichier homogène, tranches statiques, blocs et pool sont proches (à 4 threads, les statiques sont un peu devant ; à 8 et 16, écarts de l'ordre de l'écart-type). Sur fichier inégal, blocs et pool gagnent nettement contre les tranches statiques (33 contre 44 ms à 4 threads, 25 contre 32 ms à 8 threads). Blocs ≈ pool partout : le pool (verrou + file) n'apporte aucun gain mesuré par rapport au compteur atomique.

## Non mesuré / limites
- Lecture disque à froid (le fichier était en cache de pages).
- Une seule machine ; logs synthétiques uniquement.
- Pas de profil au niveau instruction (perf) : l'analyse par phase est une mesure de temps, pas une preuve de cause.
