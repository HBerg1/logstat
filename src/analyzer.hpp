#pragma once
#include <cstddef>
#include <string_view>

#include "stats.hpp"

namespace logstat {

enum class Model { Blocks, Pool, Static, Sequential };

struct AnalyzeOptions {
  Model model = Model::Blocks;
  std::size_t threads = 1;
  std::size_t block_size = std::size_t{4} << 20;  // 4 Mio (D-02), à confirmer par les mesures
};

// Analyse les lignes qui COMMENCENT dans [begin, end) de `data` et les ajoute à `out`.
// Règle d'appartenance : si begin > 0 et que l'octet précédent n'est pas '\n', la ligne en cours
// appartient au bloc précédent : on saute jusqu'après le prochain '\n'. La dernière ligne
// commencée avant `end` est lue en entier, même si elle dépasse `end`. Chaque ligne est donc
// traitée exactement une fois, quelles que soient les frontières.
void process_block(std::string_view data, std::size_t begin, std::size_t end, Stats& out);

// RÉFÉRENCE mono-thread : un seul bloc [0, size).
[[nodiscard]] Stats analyze_sequential(std::string_view data);
// Modèle 2 : blocs, chaque thread prend le suivant via un compteur atomique.
[[nodiscard]] Stats analyze_blocks(std::string_view data, std::size_t threads,
                                   std::size_t block_size);
// Modèle 3 : pool de threads + file de tâches sous mutex.
[[nodiscard]] Stats analyze_pool(std::string_view data, std::size_t threads,
                                 std::size_t block_size);
// Modèle 1 : N tranches statiques, un thread chacune.
[[nodiscard]] Stats analyze_static(std::string_view data, std::size_t threads);

// Dispatch selon le modèle. Pour comparer deux Stats avec ==, appeler finalize() sur chacun.
[[nodiscard]] Stats analyze(std::string_view data, const AnalyzeOptions& options);

}  // namespace logstat
