# PLAN — logstat

## 1. Versions retenues (vérifiées le 26/11/2026 sur Ubuntu 24.04.5)
| Outil | Version | Remarque |
|---|---|---|
| GCC | 14.2.0 (`g++-14`) | `g++` par défaut = 13.3, trop ancien pour la base C++23 visée ; GCC 15/16 absents d'apt |
| Clang / clang-tidy / clang-format | 20.1.2 | Clang 22 absent d'apt |
| CMake | 3.28.3 | CMake 4.x non disponible ; 3.28 gère les presets (v6) |
| Ninja | 1.11.1 | |
| Standard | **C++23** | aucune fonction C++26 utilisée (voir D-01) |
La CI pourra ajouter des versions plus récentes si disponibles : à vérifier à l'étape B.

## 2. Architecture
Une bibliothèque `logstat_core` (testable) + deux exécutables : `logstat` (CLI) et `loggen` (générateur, `tools/`).

```
src/
  line_parser.{hpp,cpp}   analyse d'UNE ligne -> std::expected<Record, ParseError>   (pur, sans état)
  stats.{hpp,cpp}         Stats : agrégat PARTIEL (compteurs, minutes, URL, latences) ; add(Record), merge(Stats&&)
  file_source.{hpp,cpp}   MappedFile (RAII mmap lecture seule) -> std::string_view
  chunker.{hpp,cpp}       découpe un string_view en blocs alignés sur les lignes
  analyzer.{hpp,cpp}      analyze_sequential(view) (RÉFÉRENCE) ; analyze_parallel(view, N)
  report.{hpp,cpp}        Stats -> texte / JSON (percentiles calculés ici)
  cli.{hpp,cpp}           analyse des arguments -> Options (std::expected)
  main.cpp                assemble : cli -> analyzer -> report
tools/loggen.cpp          générateur reproductible (graine fixe, PRNG maison simple)
tests/                    un fichier de test par module + test d'équivalence parallèle/séquentiel
```

### Flux
1. `cli` lit les options. 2. Pour chaque fichier : `MappedFile` → vue. 3. `chunker` produit des blocs `[début, fin)` alignés sur les lignes. 4. Chaque thread traite des blocs (voir D-02) et remplit **son propre** `Stats`. 5. Fusion finale : `Stats::merge` dans le thread principal après `join` (aucun verrou sur les données). 6. `report` formate.

### Règle d'alignement des blocs
Un bloc possède les lignes qui **commencent** dans `[début, fin)`. Si `début > 0` et l'octet précédent n'est pas `\n`, on saute jusqu'après le prochain `\n`. On lit jusqu'à la fin de la dernière ligne commencée avant `fin`, même au-delà de `fin`. Résultat : chaque ligne traitée exactement une fois.

### Concurrence (règles)
- Les données du fichier sont en lecture seule partagée (vue `const`) : pas de course possible.
- Le seul état modifiable partagé est le compteur de prochain bloc (atomique, D-02) ; tout le reste est propre à un thread jusqu'au `join`.
- `std::jthread` ; pas de `detach`. Exceptions interdites dans la boucle chaude (`std::expected`).
- Chaque verrou (s'il y en a) est commenté : ce qu'il protège.

### Déterminisme
Les agrégats sont des multi-ensembles commutatifs (compteurs, sommes entières, latences triées avant calcul des percentiles, top-K avec départage alphabétique) → résultat indépendant de l'ordre de fusion. La moyenne se calcule sur une somme entière (µs, `uint64`), pas de flottants cumulés.

## 3. Outils qualité
- Tests : GoogleTest (D-04) + CTest.
- Presets : `debug`, `release`, `asan-ubsan`, `tsan` (Ninja ; GCC 14 par défaut, Clang 20 pour tidy).
- clang-format (style fixé dans `.clang-format`), clang-tidy (liste de checks modérée, `WarningsAsErrors` sur bugprone et cert).
- CI GitHub Actions : job release (build + tests) → job ASan/UBSan → job TSan.

## 4. Contraintes
Dépôt privé. Aucun secret. Pas de `new`/`delete`/`malloc`. `reinterpret_cast` interdit sauf justification écrite. Pas de variable globale modifiable. Mesures de performance toujours seul sur la machine.

## 5. Risques
- WSL2 : lecture de fichier sur ext4 (Linux FS), pas /mnt/c ; le cache de pages rendra les mesures « à chaud » : on le dira dans le README.
- TSan sous WSL2 peut échouer (ASLR) : à vérifier à l'étape B (`vm.mmap_rnd_bits`), sinon contournement documenté.
- Mémoire des latences exactes : 4 octets/ligne valide (voir D-06).
