# DECISIONS — logstat

Statut : **PROPOSÉ** = en attente de votre accord. Chaque entrée : contexte, options, choix, coût, condition de révision.

## D-01 Versions et standard — ACCEPTÉ
- Contexte : Ubuntu 24.04.5 ; GCC 16 / Clang 22 / CMake 4.4 indisponibles via apt.
- Options : (a) apt : GCC 14.2, Clang 20.1.2, CMake 3.28.3 ; (b) PPA toolchain pour GCC 15/16 ; (c) compiler/télécharger les dernières versions ; (d) ne rien changer (GCC 13).
- Pour/contre : (a) simple, supporté, aucune source tierce, mais en retard. (b) plus récent mais dépôt tiers. (c) lourd. (d) GCC 13 : support C++23 partiel.
- Choix : **(a)**, **C++23**, aucune fonction C++26 (aucun besoin identifié : réflexion, contrats, `std::simd` n'apportent rien à ce projet ; risque expérimental).
- Coût : nul. Révision : passage Ubuntu 26.04 ou besoin réel d'une fonction récente.

## D-02 Modèle de parallélisme — ACCEPTÉ, tranché par les mesures (C9)
- Contexte : lignes de longueur variable ; objectif d'apprentissage = pool, file protégée, fusion sans course.
- Options :
  1. **Tranches statiques** : N tranches égales, un thread chacune. + le plus simple, aucune synchronisation ; − déséquilibre si les lignes ou le cache sont inégaux ; N tranches seulement.
  2. **Blocs + compteur atomique** : fichier découpé en blocs (ex. 4 Mio) ; chaque thread prend le prochain bloc via `fetch_add`. + équilibrage dynamique, un seul atomique partagé, ~15 lignes ; − le « pool » est minimal (pas de file).
  3. **Pool de threads + file de tâches sous mutex** (`std::jthread`, `condition_variable`). + c'est le point d'apprentissage demandé, extensible ; − plus de code, verrou à documenter et à tester sous TSan, souvent pas plus rapide ici.
  4. `std::for_each(std::execution::par)` : − dépend de TBB sous GCC, moins de contrôle ; écarté.
- **Décision utilisateur : options 2 ET 3 implémentées et comparées en C9** (détails : `D-02-parallelisme.md`). Le modèle gardé par défaut est celui que les mesures justifient ; l'autre est retiré ou conservé comme variante selon le résultat. Recommandation initiale : **option 2** d'abord (la plus simple qui équilibre la charge), mesurée contre l'option 1 si utile. L'option 3 n'est ajoutée que si vous voulez le pool pour l'apprentissage, ce qui serait un choix pédagogique et non un besoin mesuré. **À trancher par vous.**
- Révision : si les mesures (C9) montrent un déséquilibre ou une contention.

## D-03 Lecture du fichier — ACCEPTÉ
- Options : (a) `mmap` ; (b) lecture par blocs (`read`/`pread`) ; (c) `ifstream`/`getline`.
- (a) + zéro copie, accès parallèle naturel, fichier > RAM géré par pagination, découpage trivial ; − Linux/POSIX seulement, pas de pipes, SIGBUS si le fichier est tronqué pendant la lecture. (b) + portable, tampons bornés ; − gestion des lignes à cheval entre tampons, copies. (c) + très simple ; − lent, séquentiel (inutilisable en parallèle).
- Choix : **(a)** via un wrapper RAII ; `static_cast<const char*>` suffit (pas de `reinterpret_cast`). Frontières : règle du PLAN §2.
- Révision : besoin de stdin ou de Windows → (b).

## D-04 Framework de tests et dépendances — ACCEPTÉ
- Options tests : GoogleTest, Catch2 v3, ou aucun framework (assert maison).
- GoogleTest : + standard de fait, intégration CTest (`gtest_discover_tests`), TSan/ASan courants ; − un peu verbeux. Catch2 : + syntaxe légère ; − compile plus lent. Maison : + zéro dépendance ; − on réinvente rapports et découverte.
- Gestionnaire : aucun (FetchContent suffit) / vcpkg / Conan. Choix : **GoogleTest via FetchContent, version fixée par tag**, vérifiée à l'étape B ; pas de vcpkg/Conan (surcoût). JSON et CLI : **écrits à la main** (≈ 60 lignes chacun ; la sortie JSON est simple, aucun parsing JSON n'est nécessaire, quatre options seulement).
- Révision : si le CLI grossit (sous-commandes) → bibliothèque d'arguments.

## D-05 Fusion des résultats — ACCEPTÉ
- Options : (a) un `Stats` PARTIEL par thread, fusion finale après `join` ; (b) structure partagée + mutex ; (c) atomiques.
- (a) + aucune course par construction, aucun verrou, simple à prouver ; − mémoire × N, fusion séquentielle finale (coût mesuré en C9). (b) − contention sur la boucle chaude. (c) − inadapté aux maps/vecteurs.
- Choix : **(a)**. Révision : si C9 montre que la fusion limite le gain (alors fusion en arbre).

## D-06 Percentiles — ACCEPTÉ
- Options : (a) exacts (vecteur de `uint32` µs, tri/`nth_element` à la fin) ; (b) histogramme à buckets log (mémoire constante, ~1 % d'erreur) ; (c) ne rien ajouter d'avance.
- (a) + exact, vérifiable, simple ; − 4 octets par ligne (1 M lignes = 4 Mio ; 1 G lignes = 4 Gio). (b) + mémoire bornée ; − approximation, plus de code.
- Choix : **(a)**, limite documentée. Révision : si le pic mémoire mesuré (C9) pose problème pour les très gros fichiers → (b).

## D-07 Pour mon propre travail : séquentiel — ACCEPTÉ
- Options : tout seul en séquence / worktrees + fenêtres tmux / subagents.
- Les tâches se touchent (même CMake, mêmes modules) et le total tient en peu de code ; le coût de coordination dépasse le gain. Seules C6 et C8 sont indépendantes mais petites.
- Choix : **séquentiel, seul, une fenêtre, aucun subagent.** Révision : si le découpage en modules est figé ET qu'une tâche est assez grosse pour amortir un worktree.

## D-08 Concepts Claude Code — ACCEPTÉ
| Concept | Retenu ? | Raison |
|---|---|---|
| CLAUDE.md court | **oui** | coûte peu, évite de réexpliquer commandes et conventions à chaque reprise |
| Spec-driven (SPEC/PLAN/TASKS) | **oui** | déjà en cours ; sert de référence aux tests |
| Hook clang-format après édition | **oui, à confirmer** | 1 ligne, évite les diffs de style ; si gênant, on le retire |
| Skills | non | aucune tâche répétitive assez grosse |
| Subagents / équipes | non | voir D-07 |
| Composant IA dans l'outil | non | hors sujet |

## D-02 (suite) Résultat des mesures : défaut = `blocks`
- Mesuré (docs/PERF.md) : fichier homogène = modèles proches ; fichier inégal = `blocks` et `pool` battent `static` (33 contre 44 ms à 4 threads) ; `blocks` ≈ `pool` partout.
- Choix : **`blocks` par défaut** (même vitesse que le pool, environ 15 lignes, aucun verrou, bat `static` sur charge inégale). `pool` est CONSERVÉ comme variante testée (choix pédagogique de l'utilisateur, aucun gain mesuré) ; `static` est conservé comme référence de comparaison. Coût : environ 80 lignes en plus et 3 chemins à tester.
- Révision : si le pool n'a plus d'intérêt pédagogique, le retirer (aucune dépendance côté produit).

## D-09 Percentiles par sélection plutôt que tri complet : ACCEPTÉ (mesuré)
- Contexte : mesure par phase en C9 : tri complet de 1 M latences ≈ 21 ms séquentiels sur ≈ 150 ms (Amdahl).
- Options : (a) ne rien changer ; (b) `nth_element` pour p50/p95/p99 + `max_element` ; (c) tri parallèle par partiel puis fusion triée ; (d) histogramme (approximatif, refusé en D-06).
- (b) : +4,5 % en mono-thread, +9 à +10 % à 8 et 16 threads (A/B entrelacé, 15 paires), mêmes résultats exacts (test de comparaison avec un tri complet, plus une vérification Python indépendante). (c) : plus de code, gain non mesuré.
- Choix : **(b)**. Coût : `Stats` n'est plus canonique après l'analyse ; les tests comparent via `finalize()`.
- Révision : si le séquentiel final (fusion, JSON) redevient le facteur limitant.

## D-02 (confirmation sur logs réalistes, 26/11/2026)
- Mesure (docs/PERF.md, section « Logs réalistes ») : `blocks` et `pool` sont équivalents avec des blocs ≥ 64 Kio (défaut : 4 Mio). Avec de très petites tâches et 16 threads, `pool` devient jusqu'à 3,2 fois plus lent (4 Kio : 1 052 ms contre 330 ms) ; `blocks` n'est pas affecté.
- Décision inchangée : `blocks` reste le défaut ; `pool` reste une variante pédagogique, sans gain mesuré. Aucune protection codée contre les petits blocs (le défaut est sûr) : si `--block-size` est mis très bas avec `--model pool`, c'est un choix de l'utilisateur.
- Nouveau constat (D-05) : le coût « un partiel par thread » devient la limite sur un log à forte cardinalité d'URL (fusion + résumé + destruction = 160 à 250 ms à 8 ou 16 threads, contre 110 ms à 1 thread). Piste à décider : fusion parallèle en arbre. Non appliquée faute de décision.
