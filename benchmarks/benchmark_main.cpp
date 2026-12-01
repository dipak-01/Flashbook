#include "flashbook/fast_matching_engine.hpp"
#include "flashbook/matching_engine.hpp"
#include "flashbook/workload.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct BenchResult {
    std::string engine_name;
    std::string name;
    std::size_t num_events{0};
    double elapsed_ms{0.0};
    double throughput_ops{0.0};
    std::uint64_t p50_ns{0};
    std::uint64_t p99_ns{0};
    std::uint64_t p999_ns{0};
    std::uint64_t trades{0};
    std::size_t rss_kb{0};
};

std::size_t read_rss_kb() {
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line)) {
        if (line.rfind("VmRSS:", 0) == 0) {
            std::istringstream iss(line.substr(6));
            std::size_t kb = 0;
            iss >> kb;
            return kb;
        }
    }
    return 0;
}

template <typename EngineT>
BenchResult run_benchmark(const std::string& engine_name,
                          const std::string& name,
                          const flashbook::WorkloadConfig& cfg) {
    const auto events = flashbook::WorkloadGenerator::generate(cfg);
    std::vector<std::uint64_t> latencies_ns;
    latencies_ns.reserve(events.size());

    EngineT engine;
    std::vector<flashbook::Trade> trades_buf;
    trades_buf.reserve(64);

    const auto total_start = std::chrono::steady_clock::now();
    for (const auto& ev : events) {
        const auto t0 = std::chrono::steady_clock::now();
        if (ev.kind == flashbook::WorkloadEvent::Kind::Submit) {
            if constexpr (std::is_same_v<EngineT, flashbook::FastMatchingEngine>) {
                trades_buf.clear();
                [[maybe_unused]] auto res = engine.submit_order(ev.order, trades_buf);
            } else {
                [[maybe_unused]] auto res = engine.submit_order(ev.order);
            }
        } else {
            [[maybe_unused]] bool ok = engine.cancel_order(ev.cancel_id);
        }
        const auto t1 = std::chrono::steady_clock::now();
        latencies_ns.push_back(static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()));
    }
    const auto total_end = std::chrono::steady_clock::now();

    const double elapsed_s =
        std::chrono::duration<double>(total_end - total_start).count();

    std::sort(latencies_ns.begin(), latencies_ns.end());
    const auto pct = [&](double p) -> std::uint64_t {
        if (latencies_ns.empty()) {
            return 0;
        }
        const std::size_t idx = std::min(
            latencies_ns.size() - 1,
            static_cast<std::size_t>(p * static_cast<double>(latencies_ns.size())));
        return latencies_ns[idx];
    };

    BenchResult r;
    r.engine_name = engine_name;
    r.name = name;
    r.num_events = events.size();
    r.elapsed_ms = elapsed_s * 1000.0;
    r.throughput_ops = static_cast<double>(events.size()) / elapsed_s;
    r.p50_ns = pct(0.50);
    r.p99_ns = pct(0.99);
    r.p999_ns = pct(0.999);
    r.trades = engine.trade_count();
    r.rss_kb = read_rss_kb();
    return r;
}

} // namespace

int main(int argc, char** argv) {
    std::string csv_path;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--csv") {
            csv_path = argv[i + 1];
        }
    }

    const std::vector<std::pair<std::string, flashbook::WorkloadConfig>> suites = {
        {"100k_balanced", {100'000, 0.50, 0.20, 0.05, 10'000, 50, 1, 100, 42}},
        {"500k_balanced", {500'000, 0.50, 0.20, 0.05, 10'000, 50, 1, 100, 43}},
        {"1M_balanced", {1'000'000, 0.50, 0.20, 0.05, 10'000, 50, 1, 100, 44}},
        {"500k_buy_heavy_70_30", {500'000, 0.70, 0.20, 0.05, 10'000, 50, 1, 100, 45}},
        {"500k_high_cancel_40pct", {500'000, 0.50, 0.40, 0.05, 10'000, 50, 1, 100, 46}},
        {"500k_deep_book_500ticks", {500'000, 0.50, 0.20, 0.05, 10'000, 500, 1, 100, 47}},
    };

    std::vector<BenchResult> results;
    results.reserve(suites.size());

    std::cout << std::left << std::setw(11) << "Engine"
              << std::setw(26) << "Scenario"
              << std::right << std::setw(10) << "Events"
              << std::setw(14) << "Ops/sec"
              << std::setw(10) << "p50(ns)"
              << std::setw(10) << "p99(ns)"
              << std::setw(11) << "p99.9(ns)"
              << std::setw(11) << "Trades"
              << std::setw(11) << "RSS(KB)" << '\n';
    std::cout << std::string(114, '-') << '\n';

    auto record_and_print = [&](const BenchResult& r) {
        results.push_back(r);
        std::cout << std::left << std::setw(11) << r.engine_name
                  << std::setw(26) << r.name
                  << std::right << std::setw(10) << r.num_events
                  << std::setw(14) << std::fixed << std::setprecision(0) << r.throughput_ops
                  << std::setw(10) << r.p50_ns
                  << std::setw(10) << r.p99_ns
                  << std::setw(11) << r.p999_ns
                  << std::setw(11) << r.trades
                  << std::setw(11) << r.rss_kb << '\n';
    };

    for (const auto& [name, cfg] : suites) {
        record_and_print(run_benchmark<flashbook::MatchingEngine>("Baseline", name, cfg));
        record_and_print(run_benchmark<flashbook::FastMatchingEngine>("Optimized", name, cfg));
    }

    if (!csv_path.empty()) {
        std::ofstream out(csv_path);
        out << "engine,scenario,events,elapsed_ms,ops_per_sec,p50_ns,p99_ns,p999_ns,trades,rss_kb\n";
        for (const auto& r : results) {
            out << r.engine_name << ',' << r.name << ',' << r.num_events << ','
                << r.elapsed_ms << ',' << r.throughput_ops << ',' << r.p50_ns << ','
                << r.p99_ns << ',' << r.p999_ns << ',' << r.trades << ',' << r.rss_kb << '\n';
        }
    }

    return 0;
}
