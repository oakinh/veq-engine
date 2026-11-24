#include <benchmark/benchmark.h>
#include "util/table_builders.hpp"
#include <veq/execution/hash_join.hpp>

namespace veq::bench {
static void BM_OneToManyJoinProbe(benchmark::State& state) {
    std::size_t build_row_count { static_cast<std::size_t>(state.range(0)) };
    std::size_t build_occupation_modulo { static_cast<std::size_t>(state.range(1)) };
    const veq::Table& build_table { buildVariableCardinalityOccupationTable(build_row_count, build_occupation_modulo) };
    const veq::Table& probe_table { buildVariableCardinalityOccupationTable(1, 2) };
    const auto build_cols { getTableCols(build_table) };
    const auto probe_cols { getTableCols(probe_table) };
    veq::HashJoin hash_join { build_cols, probe_cols, 2, 2 };
    std::vector<std::size_t> build_indices (10250);
    std::iota(build_indices.begin(), build_indices.end(), 0);

    // Build phase (not benchmarked)
    hash_join.build(build_indices);

    std::vector<std::uint64_t> probe_indices { 0 };

    for (auto _ : state) {
        std::vector<std::pair<std::size_t, std::size_t>> results {};

        while (hash_join.probe(probe_indices)) {
            auto buffer { hash_join.getJoinBuffer() };
            results.append_range(buffer);
            benchmark::DoNotOptimize(buffer);
        }
        results.append_range(hash_join.getJoinBuffer());

        benchmark::DoNotOptimize(results);
        benchmark::ClobberMemory();

        state.SetItemsProcessed(state.iterations() * results.size());
        state.SetBytesProcessed(state.iterations() * results.size() * sizeof(std::uint64_t));
    }
}

BENCHMARK(BM_OneToManyJoinProbe)
    ->Args({ 10250, 5000 })
    ->Unit(benchmark::kMicrosecond);
}


