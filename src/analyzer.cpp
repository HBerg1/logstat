#include "analyzer.hpp"

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

#include "chunker.hpp"
#include "line_parser.hpp"
#include "thread_pool.hpp"

namespace logstat {
namespace {

void handle_line(std::string_view line, Stats& out) {
  if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
  if (const auto rec = parse_line(line)) {
    out.add(*rec);
  } else {
    out.count_invalid();
  }
}

// Fusionne les partiels (après la fin de tous les threads) et rend le résultat canonique.
Stats merge_all(const std::vector<Stats>& partials) {
  Stats total;
  for (const Stats& p : partials) total.merge(p);
  total.finalize();
  return total;
}

std::size_t worker_count(std::size_t requested, std::size_t tasks) {
  return std::max<std::size_t>(1, std::min(requested, tasks));
}

}  // namespace

void process_block(std::string_view data, std::size_t begin, std::size_t end, Stats& out) {
  end = std::min(end, data.size());
  std::size_t pos = begin;
  if (pos >= end) return;
  if (pos > 0 && data[pos - 1] != '\n') {
    const std::size_t nl = data.find('\n', pos);
    if (nl == std::string_view::npos) return;  // tout le reste appartient à la ligne précédente
    pos = nl + 1;
  }
  while (pos < end) {
    const std::size_t nl = data.find('\n', pos);
    const std::size_t line_end = (nl == std::string_view::npos) ? data.size() : nl;
    handle_line(data.substr(pos, line_end - pos), out);
    pos = line_end + 1;
  }
}

Stats analyze_sequential(std::string_view data) {
  Stats s;
  process_block(data, 0, data.size(), s);
  s.finalize();
  return s;
}

Stats analyze_blocks(std::string_view data, std::size_t threads, std::size_t block_size) {
  const std::vector<Block> blocks = split_blocks(data.size(), block_size);
  const std::size_t n = worker_count(threads, blocks.size());
  std::vector<Stats> partials(n);  // partials[i] n'est écrit que par le thread i
  // Seul état modifiable partagé : le prochain bloc à traiter. Ordre relaxed suffisant : le
  // compteur ne publie aucune donnée ; la visibilité des partiels est assurée par le join.
  std::atomic<std::size_t> next{0};
  {
    std::vector<std::jthread> workers;
    workers.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
      workers.emplace_back([&, i] {
        for (;;) {
          const std::size_t b = next.fetch_add(1, std::memory_order_relaxed);
          if (b >= blocks.size()) return;
          process_block(data, blocks[b].begin, blocks[b].end, partials[i]);
        }
      });
    }
  }  // join de tous les threads ici
  return merge_all(partials);
}

Stats analyze_pool(std::string_view data, std::size_t threads, std::size_t block_size) {
  const std::vector<Block> blocks = split_blocks(data.size(), block_size);
  const std::size_t n = worker_count(threads, blocks.size());
  std::vector<Stats> partials(n);  // partials[w] n'est écrit que par le worker w
  {
    ThreadPool pool(n);
    for (const Block& b : blocks) {
      pool.submit([&data, &partials, b](std::size_t w) {
        process_block(data, b.begin, b.end, partials[w]);
      });
    }
    pool.wait_idle();  // happens-before via le mutex du pool : partiels visibles ensuite
  }
  return merge_all(partials);
}

Stats analyze_static(std::string_view data, std::size_t threads) {
  const std::size_t size = data.size();
  const std::size_t n = worker_count(threads, size);
  std::vector<Stats> partials(n);
  {
    std::vector<std::jthread> workers;
    workers.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
      workers.emplace_back([&, i] {
        process_block(data, size / n * i + std::min(i, size % n),
                      size / n * (i + 1) + std::min(i + 1, size % n), partials[i]);
      });
    }
  }
  return merge_all(partials);
}

Stats analyze(std::string_view data, const AnalyzeOptions& o) {
  switch (o.model) {
    case Model::Blocks:
      return analyze_blocks(data, o.threads, o.block_size);
    case Model::Pool:
      return analyze_pool(data, o.threads, o.block_size);
    case Model::Static:
      return analyze_static(data, o.threads);
    case Model::Sequential:
      return analyze_sequential(data);
  }
  return {};
}

}  // namespace logstat
