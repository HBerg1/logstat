# D-02 — Option 2 (blocs + compteur atomique) contre option 3 (pool + file sous mutex)

Notes de relecture. Les chiffres de performance ne sont PAS encore mesurés : tout ce qui touche à la vitesse est une hypothèse à vérifier en C9.

## Rappel du problème
Le fichier est mappé en mémoire (lecture seule). Il faut répartir le travail entre N threads, chacun remplit son propre `Stats`, fusion finale après `join`. Question : comment les threads obtiennent-ils leur travail ?

## Option 2 — Blocs + compteur atomique
Le fichier est découpé en blocs (ex. 4 Mio). Chaque thread boucle :
```cpp
// seul état partagé modifiable : next_block (atomique)
for (;;) {
    const size_t i = next_block.fetch_add(1, std::memory_order_relaxed);
    if (i >= nb_blocks) break;
    process(block(i), my_stats);
}
```
**Pour**
- Très peu de code (environ 15 lignes), pas de mutex, pas de `condition_variable` : aucun risque d'interblocage ni de réveil perdu.
- Équilibrage dynamique : un thread qui tombe sur des blocs lents ne retarde pas les autres.
- Un seul atomique partagé, accédé une fois par bloc (soit quelques centaines de fois pour 1 M lignes) : contention négligeable.
- Facile à prouver correct et à passer sous TSan.
- Les blocs sont connus à l'avance, donc le travail est fini et borné : c'est exactement notre cas.

**Contre**
- Ce n'est pas un « pool de threads » au sens classique : les threads sont créés pour l'analyse puis terminent. Pas de réutilisation entre analyses.
- Pas de file : on ne peut pas ajouter de tâches de types différents ou découvertes pendant l'exécution.
- Moins formateur pour apprendre mutex + `condition_variable` (le point d'apprentissage cité dans votre énoncé n'est qu'en partie couvert : atomiques, `std::jthread`, partiels par thread, fusion sans course, TSan).

## Option 3 — Pool de threads + file de tâches sous mutex
N `std::jthread` créés une fois ; une `std::queue<std::function<void()>>` protégée par un `std::mutex` ; `std::condition_variable` pour réveiller les threads ; arrêt propre via `stop_token`. Le programme principal pousse une tâche par bloc, puis attend la fin (compteur ou futures).
```cpp
// verrou mtx protège : queue, stopping, pending
```
**Pour**
- C'est le pattern classique d'un pool : enseigne mutex, `condition_variable`, `stop_token`, arrêt propre, attente de fin, tests TSan sur un vrai verrou.
- Réutilisable et extensible (tâches hétérogènes, plusieurs fichiers en pipeline, I/O et calcul mélangés).
- Équilibrage dynamique comme l'option 2.

**Contre**
- Beaucoup plus de code (environ 80 à 120 lignes avec attente de fin, arrêt, gestion des exceptions de tâches) et plus de surface de bugs : réveils perdus, faux réveils, ordre d'arrêt, tâches perdues.
- Un verrou à documenter, à tester, et un coût par tâche (verrou + `std::function` + éventuel allocation). Avec des blocs de 4 Mio ce coût devrait être négligeable, mais pas mesuré.
- La file est inutile ici : toutes les tâches sont connues au départ ; une simple liste de blocs + un compteur fait la même chose (c'est l'option 2).
- Rien dans les besoins ne l'exige : aucune tâche n'apparaît pendant l'exécution.

## Option 1 (rappel) — Tranches statiques
N tranches égales, un thread chacune. Le plus simple et sans aucun partage, mais déséquilibre possible (tranche plus lente = tout le monde attend) et peu de granularité. Garde sa place comme **point de comparaison** en C9 : si elle est aussi rapide que l'option 2, la plus simple l'emporte.

## Pourquoi je recommande l'option 2
1. **Règle de simplicité de votre énoncé (§1)** : la solution la plus simple qui tient la mesure. L'option 2 donne le même équilibrage que l'option 3 avec ~6 fois moins de code et sans verrou.
2. **Règle de preuve** : l'option 3 n'ajoute rien de mesurable ici. Si on la prend, c'est un choix pédagogique, pas un besoin.
3. **Risque** : moins de code concurrent = moins de risques de course et d'interblocage, donc plus facile à valider sous TSan.
4. **Réversible** : la fonction `process(block, stats)` et le découpage en blocs restent identiques ; passer à l'option 3 ne change que la façon de distribuer les blocs.

## Pourquoi pas l'option 3 (maintenant)
Pas parce qu'elle est mauvaise : elle est juste plus chère que le besoin. Sa valeur réelle est pédagogique.

## Alternative qui respecte votre point d'apprentissage
Faire l'option 2 comme implémentation principale (C5), PUIS ajouter l'option 3 comme variante comparée (tâche supplémentaire C5b, ~1 commit) et la mesurer en C9 contre l'option 2. Vous obtenez le pool et une mesure honnête de son coût réel. Elle n'est gardée dans le produit que si la mesure la justifie ; sinon elle reste dans les tests ou est retirée. Coût : une demi-journée de code en plus.

## Décision attendue
- [ ] Option 2 seule (recommandée par la règle de simplicité)
- [x] Option 2, puis option 3 comme variante mesurée (apprentissage + mesure honnête) — CHOISI
- [ ] Option 3 directement (choix pédagogique assumé)
