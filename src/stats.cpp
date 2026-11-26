#include "stats.hpp"

#include <algorithm>

namespace logstat {

void Stats::add(const Record& r) {
  ++lines;
  ++valid;
  if (r.latency_saturated) ++saturated;
  ++by_status[r.status];
  MinuteCount& m = minutes[r.minute];
  ++m.requests;
  if (r.status >= 500) ++m.errors;
  if (const auto it = urls.find(r.url); it != urls.end()) {
    ++it->second;
  } else {
    urls.emplace(std::string(r.url), 1);
  }
  latencies.push_back(r.latency_us);
  latency_sum_us += r.latency_us;
}

void Stats::count_invalid() noexcept {
  ++lines;
  ++invalid;
}

void Stats::merge(const Stats& o) {
  lines += o.lines;
  valid += o.valid;
  invalid += o.invalid;
  saturated += o.saturated;
  for (std::size_t i = 0; i < by_status.size(); ++i) by_status[i] += o.by_status[i];
  for (const auto& [minute, count] : o.minutes) {
    MinuteCount& m = minutes[minute];
    m.requests += count.requests;
    m.errors += count.errors;
  }
  for (const auto& [url, count] : o.urls) urls[url] += count;
  latencies.insert(latencies.end(), o.latencies.begin(), o.latencies.end());
  latency_sum_us += o.latency_sum_us;
}

void Stats::finalize() { std::ranges::sort(latencies); }

}  // namespace logstat
