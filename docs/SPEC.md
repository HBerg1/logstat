# SPEC — logstat

## 1. Utilisateurs et besoin
Équipe exploitation : analyser vite des fichiers de logs d'accès web (millions de lignes) en ligne de commande, sur une machine Linux. Pas de service, pas de base de données.

## 2. Ligne de commande
```
logstat <fichier...> [--threads N] [--format text|json] [--top K]
```
- `--threads N` : défaut = `std::thread::hardware_concurrency()` (16 sur la machine de dev). N ≥ 1.
- `--format` : défaut `text`. `--top K` : défaut 10, K ≥ 1.
- Plusieurs fichiers : un seul résultat agrégé (somme de tous les fichiers).
- Codes de sortie : 0 succès ; 1 erreur d'usage (option inconnue, valeur invalide) ; 2 fichier illisible (message sur stderr, aucune sortie partielle).
- Pas de lecture sur stdin (hors périmètre v1, voir §6).

## 3. Format de log pris en charge
Format « combined » simplifié, un enregistrement par ligne, avec le temps de réponse en dernier champ (comme `$request_time` de nginx, en secondes) :
```
<ip> - - [<jj>/<Mon>/<aaaa>:<HH>:<MM>:<SS> <fuseau>] "<METHODE> <url> <proto>" <statut> <octets> <secondes>
192.0.2.17 - - [26/Nov/2026:14:03:07 +0000] "GET /api/items?id=42 HTTP/1.1" 200 5123 0.042
192.0.2.80 - - [26/Nov/2026:14:03:08 +0000] "POST /login HTTP/1.1" 503 0 1.250
```
Règles d'interprétation :
- Une ligne est valide si TOUS les champs sont présents et bien formés : date, requête entre guillemets (3 éléments), statut 100–599, octets entier ou `-`, durée décimale ≥ 0.
- L'URL est comptée **sans** la query string (`/api/items?id=42` → `/api/items`).
- La minute d'une ligne est celle écrite dans la ligne (date locale du log), **fuseau ignoré** : on regroupe sur `jj/Mon/aaaa:HH:MM`.
- Latence stockée en microsecondes entières (arrondi au µs), `uint32`. Au-delà de ~71 minutes elle est saturée : la ligne reste valide et sera plafonnée (compté dans un champ « saturées »).
- **Erreur** = statut ≥ 500. (4xx = erreur client, comptée par code mais pas dans le taux d'erreur.) À confirmer à la relecture.
- Adresses IP : jamais de vraies adresses ; le générateur utilise 192.0.2.0/24 (réservé documentation, RFC 5737).

## 4. Sorties
Statistiques calculées :
1. Total de lignes lues, lignes valides, lignes invalides.
2. Nombre de requêtes par code HTTP.
3. Par minute : requêtes, erreurs (5xx), taux d'erreur (erreurs / requêtes), trié par minute croissante.
4. Top K des URL (nombre de requêtes ; égalité départagée par ordre alphabétique pour un résultat déterministe).
5. Latence : moyenne, p50, p95, p99, max (exacts, voir DECISIONS D-06). Percentile = méthode « nearest-rank » : valeur de rang `ceil(p/100 × n)`.

Sortie `text` : sections lisibles alignées. Sortie `json` : un objet JSON valide (échappement correct des URL), clés stables, écrit à la main (pas de bibliothèque). Les deux formats contiennent la même information ; les valeurs sont identiques quel que soit N.

## 5. Cas limites (chacun a un test)
| Cas | Comportement attendu |
|---|---|
| Ligne invalide (champ manquant, statut hors plage, durée non numérique, ligne tronquée, octets nuls NUL, ligne géante) | comptée dans « invalides », jamais de crash ; une ligne > 64 Kio est invalide |
| Fichier vide | succès, tous les compteurs à 0, percentiles « n/a » (text) / `null` (json) |
| Dernière ligne sans `\n` | analysée comme les autres |
| Fin de ligne `\r\n` | `\r` final ignoré |
| Ligne vide | comptée comme invalide |
| Ligne coupée entre deux blocs | analysée exactement une fois, jamais deux, jamais zéro (propriété testée avec tailles de bloc minuscules 1, 2, 3, 7 octets) |
| Fichier plus gros que la mémoire | traité sans le charger entièrement (mmap paginé) ; mémoire = O(latences) + O(URLs distinctes) + O(minutes), pas O(fichier) |
| Beaucoup d'URL distinctes | mémoire croît avec le nombre d'URL distinctes (limite connue, documentée) |
| Fichier inexistant / répertoire | erreur code 2, message clair |
| `--threads` > nombre de blocs | pas de thread inutile, résultat inchangé |

## 6. Hors périmètre (v1)
Lecture stdin/pipes, fichiers compressés, formats de log multiples, fuseaux horaires, percentiles approximatifs, Windows/macOS.

## 7. Critères de réussite (quoi et pourquoi)
| # | Critère | Pourquoi |
|---|---|---|
| C1 | Résultat parallèle (N=1,2,4,8, et nombre de cœurs) **identique** au mono-thread sur le même fichier | exactitude : la parallélisation ne doit rien changer au résultat |
| C2 | Suite de tests verte en release, ASan+UBSan, **TSan** (zéro avertissement, zéro suppression) | pas de course de données ni de comportement indéfini |
| C3 | Chaque cas limite du §5 couvert par un test | robustesse |
| C4 | Générateur reproductible : même graine → fichier octet pour octet identique (1 M lignes) | mesures comparables |
| C5 | Mesure honnête 1 vs N threads (≥ 5 exécutions, médiane, écart, machine et commande indiquées) | le gain annoncé doit être réel |
| C6 | CI GitHub verte (release, ASan/UBSan, TSan) sur dépôt privé | reproductibilité hors machine locale |
| C7 | clang-tidy et clang-format sans avertissement ; pas de `new`/`delete`/`malloc` nus | qualité et sécurité mémoire |
| C8 | Aucune dépendance runtime ; seule dépendance de build : framework de tests | simplicité |

Pas d'objectif de gain chiffré fixé à l'avance (ce serait inventer) : on mesure puis on rapporte.
