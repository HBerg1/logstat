#include "cli.hpp"

#include <charconv>
#include <ostream>
#include <thread>

#include "file_source.hpp"
#include "report.hpp"
#include "version.hpp"

namespace logstat {
namespace {

constexpr std::string_view kUsage =
    "Usage : logstat <fichier...> [--threads N] [--format text|json] [--top K]\n"
    "  --threads N      nombre de threads (défaut : nombre de cœurs)\n"
    "  --format F       text (défaut) ou json\n"
    "  --top K          nombre d'URL dans le classement (défaut : 10)\n"
    "  --help, --version\n"
    "Options avancées (mesures) :\n"
    "  --model M        blocks (défaut), pool, static ou sequential\n"
    "  --block-size B   taille des blocs en octets (défaut : 4194304)\n";

std::expected<std::size_t, std::string> parse_positive(std::string_view name, std::string_view v) {
  std::size_t n = 0;
  const auto [ptr, ec] = std::from_chars(v.data(), v.data() + v.size(), n);
  if (ec != std::errc{} || ptr != v.data() + v.size() || n < 1) {
    return std::unexpected("valeur invalide pour " + std::string(name) + " : '" + std::string(v) +
                           "' (entier >= 1 attendu)");
  }
  return n;
}

}  // namespace

std::expected<CliOptions, std::string> parse_args(std::span<const std::string_view> args) {
  CliOptions o;
  o.threads = std::max(1U, std::thread::hardware_concurrency());
  for (std::size_t i = 0; i < args.size(); ++i) {
    std::string_view arg = args[i];
    if (arg == "-h" || arg == "--help") {
      o.help = true;
      continue;
    }
    if (arg == "--version") {
      o.version = true;
      continue;
    }
    if (!arg.starts_with("--")) {
      if (arg.starts_with('-') && arg.size() > 1) {
        return std::unexpected("option inconnue : " + std::string(arg));
      }
      o.files.emplace_back(arg);
      continue;
    }
    std::string_view name = arg;
    std::string_view value;
    bool has_value = false;
    if (const std::size_t eq = arg.find('='); eq != std::string_view::npos) {
      name = arg.substr(0, eq);
      value = arg.substr(eq + 1);
      has_value = true;
    }
    if (name != "--threads" && name != "--format" && name != "--top" && name != "--model" &&
        name != "--block-size") {
      return std::unexpected("option inconnue : " + std::string(name));
    }
    if (!has_value) {
      if (i + 1 >= args.size())
        return std::unexpected("valeur manquante pour " + std::string(name));
      value = args[++i];
    }
    if (name == "--format") {
      if (value == "text") {
        o.format = Format::Text;
      } else if (value == "json") {
        o.format = Format::Json;
      } else {
        return std::unexpected("format inconnu : '" + std::string(value) + "' (text ou json)");
      }
    } else if (name == "--model") {
      if (value == "blocks") {
        o.model = Model::Blocks;
      } else if (value == "pool") {
        o.model = Model::Pool;
      } else if (value == "static") {
        o.model = Model::Static;
      } else if (value == "sequential") {
        o.model = Model::Sequential;
      } else {
        return std::unexpected("modèle inconnu : '" + std::string(value) + "'");
      }
    } else {
      const auto n = parse_positive(name, value);
      if (!n) return std::unexpected(n.error());
      if (name == "--threads") o.threads = *n;
      if (name == "--top") o.top = *n;
      if (name == "--block-size") o.block_size = *n;
    }
  }
  if (!o.help && !o.version && o.files.empty()) {
    return std::unexpected("aucun fichier à analyser");
  }
  return o;
}

int run_cli(std::span<const std::string_view> args, std::ostream& out, std::ostream& err) {
  const auto parsed = parse_args(args);
  if (!parsed) {
    err << "logstat : " << parsed.error() << '\n' << kUsage;
    return 1;
  }
  const CliOptions& o = *parsed;
  if (o.help) {
    out << kUsage;
    return 0;
  }
  if (o.version) {
    out << "logstat " << version() << '\n';
    return 0;
  }

  const AnalyzeOptions opts{o.model, o.threads, o.block_size};
  Stats total;
  for (const std::string& file : o.files) {
    const auto mapped = MappedFile::open(file);
    if (!mapped) {
      err << "logstat : " << mapped.error() << '\n';
      return 2;  // aucune sortie partielle
    }
    total.merge(analyze(mapped->view(), opts));
  }
  const Summary summary = summarize(total, o.top);
  out << (o.format == Format::Json ? format_json(summary) : format_text(summary));
  return 0;
}

}  // namespace logstat
