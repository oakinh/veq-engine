#include "util/table_builders.hpp"
#include <benchmark/benchmark.h>
#include <veq/execution/hash_join.hpp>

namespace veq::bench {
static void BM_HashJoinOneToManyJoinProbe(benchmark::State& state) {
    std::size_t build_row_count{ static_cast<std::size_t>(state.range(0)) };
    std::size_t build_occupation_modulo{ static_cast<std::size_t>(state.range(1)) };
    const veq::Table& build_table{ buildVariableCardinalityOccupationTable(
        build_row_count, build_occupation_modulo) };
    const veq::Table& probe_table{ buildVariableCardinalityOccupationTable(1, 2) };
    const auto build_cols{ getTableCols(build_table) };
    const auto probe_cols{ getTableCols(probe_table) };
    veq::HashJoin hash_join{ build_cols, probe_cols, 2, 2 };
    std::vector<std::size_t> build_indices(build_row_count);
    std::iota(build_indices.begin(), build_indices.end(), 0);

    // Build phase (not benchmarked)
    hash_join.build(build_indices);

    std::vector<std::uint64_t> probe_indices{ 0 };
    std::size_t result_count{};
    for (auto _ : state) {
        std::vector<std::pair<std::size_t, std::size_t>> results{};

        while (hash_join.probe(probe_indices)) {
            auto buffer{ hash_join.getJoinBuffer() };
            results.append_range(buffer);
            benchmark::DoNotOptimize(buffer);
        }
        results.append_range(hash_join.getJoinBuffer());

        benchmark::DoNotOptimize(results);
        benchmark::ClobberMemory();

        result_count = results.size();
    }

    state.SetItemsProcessed(state.iterations() * result_count);
    state.SetBytesProcessed(state.iterations() * result_count *
                            sizeof(std::pair<std::uint64_t, std::uint64_t>));
}

static void BM_HashJoinFanoutOfOneEqualRowCounts(benchmark::State& state) {
    std::size_t row_count{ static_cast<std::size_t>(state.range(0)) };

    const veq::Table build_table{ buildVariableCardinalityOccupationTable(row_count, row_count) };
    veq::Table probe_table{ buildVariableCardinalityOccupationTable(
        row_count, row_count) }; // Ensures fanout of one

    std::mt19937 rng{ 42 };
    std::ranges::shuffle(probe_table.occupation_id, rng);

    const auto build_cols{ getTableCols(build_table) };
    const auto probe_cols{ getTableCols(probe_table) };

    veq::HashJoin hash_join{ build_cols, probe_cols, 2, 2 };
    std::vector<std::size_t> build_indices(row_count);
    std::vector<std::size_t> probe_indices(row_count);

    std::iota(build_indices.begin(), build_indices.end(), 0);
    std::iota(probe_indices.begin(), probe_indices.end(), 0);

    // Build phase (not benchmarked)
    hash_join.build(build_indices);

    std::size_t result_count{};

    for (auto _ : state) {
        result_count = 0;
        std::span remaining{ probe_indices };

        while (!remaining.empty()) {
            const auto count{ std::min(veq::MAX_BATCH_SIZE, remaining.size()) };

            auto batch{ remaining.first(count) };

            while (hash_join.probe(batch)) {
                auto buffer{ hash_join.getJoinBuffer() };
                result_count += buffer.size();
                benchmark::DoNotOptimize(buffer);
            }

            auto buffer{ hash_join.getJoinBuffer() };
            benchmark::DoNotOptimize(buffer);
            result_count += buffer.size();

            remaining = remaining.subspan(count);
        }
        benchmark::ClobberMemory();
        if (result_count != row_count) {
            state.SkipWithError("Unexpected join result count");
            return;
        }
    }

    state.SetItemsProcessed(state.iterations() * result_count);
    state.SetBytesProcessed(state.iterations() * result_count *
                            sizeof(std::pair<std::uint64_t, std::uint64_t>));
}

static void BM_HashJoinFanoutOfOneGrowingBuildCount(benchmark::State& state) {
    std::size_t build_row_count{ static_cast<std::size_t>(state.range(0)) };
    std::size_t probe_row_count{ 1 << 22 };

    const veq::Table build_table{ buildVariableCardinalityOccupationTable(build_row_count,
                                                                          build_row_count) };
    veq::Table probe_table{ buildVariableCardinalityOccupationTable(
        probe_row_count, build_row_count) }; // Ensures fanout of one

    std::mt19937 rng{ 42 };

    std::ranges::shuffle(probe_table.occupation_id, rng);

    const auto build_cols{ getTableCols(build_table) };
    const auto probe_cols{ getTableCols(probe_table) };

    veq::HashJoin hash_join{ build_cols, probe_cols, 2, 2 };
    std::vector<std::size_t> build_indices(build_row_count);
    std::vector<std::size_t> probe_indices(probe_row_count);

    std::iota(build_indices.begin(), build_indices.end(), 0);
    std::iota(probe_indices.begin(), probe_indices.end(), 0);

    // Build phase (not benchmarked)
    hash_join.build(build_indices);

    std::size_t result_count{};

    for (auto _ : state) {
        result_count = 0;
        std::span remaining{ probe_indices };

        while (!remaining.empty()) {
            const auto count{ std::min(veq::MAX_BATCH_SIZE, remaining.size()) };

            auto batch{ remaining.first(count) };

            while (hash_join.probe(batch)) {
                auto buffer{ hash_join.getJoinBuffer() };
                result_count += buffer.size();
                benchmark::DoNotOptimize(buffer);
            }

            auto buffer{ hash_join.getJoinBuffer() };
            benchmark::DoNotOptimize(buffer);
            result_count += buffer.size();

            remaining = remaining.subspan(count);
        }
        benchmark::ClobberMemory();
        if (result_count != probe_row_count) {
            state.SkipWithError("Unexpected join result count");
            return;
        }
    }

    state.SetItemsProcessed(state.iterations() * result_count);
    state.SetBytesProcessed(state.iterations() * result_count *
                            sizeof(std::pair<std::uint64_t, std::uint64_t>));
}

static void BM_HashJoinGrowingFanout(benchmark::State& state) {
    std::size_t row_count{ static_cast<std::size_t>(state.range(0)) };
    std::size_t fanout{ static_cast<std::size_t>(state.range(1)) };

    assert(fanout > 0);
    assert(row_count >= fanout);
    assert(row_count % fanout == 0);

    std::size_t cardinality{ row_count / fanout };

    const veq::Table build_table{ buildVariableCardinalityOccupationTable(row_count, cardinality) };
    veq::Table probe_table{ buildVariableCardinalityOccupationTable(row_count, cardinality) };

    std::mt19937 rng{ 42 };

    std::ranges::shuffle(probe_table.occupation_id, rng);

    const auto build_cols{ getTableCols(build_table) };
    const auto probe_cols{ getTableCols(probe_table) };

    veq::HashJoin hash_join{ build_cols, probe_cols, 2, 2 };
    std::vector<std::size_t> build_indices(row_count);
    std::vector<std::size_t> probe_indices(row_count);

    std::iota(build_indices.begin(), build_indices.end(), 0);
    std::iota(probe_indices.begin(), probe_indices.end(), 0);

    // Build phase (not benchmarked)
    hash_join.build(build_indices);

    std::size_t result_count{};

    for (auto _ : state) {
        result_count = 0;
        std::span remaining{ probe_indices };

        while (!remaining.empty()) {
            const auto count{ std::min(veq::MAX_BATCH_SIZE, remaining.size()) };

            auto batch{ remaining.first(count) };

            while (hash_join.probe(batch)) {
                auto buffer{ hash_join.getJoinBuffer() };
                result_count += buffer.size();
                benchmark::DoNotOptimize(buffer);
            }

            auto buffer{ hash_join.getJoinBuffer() };
            benchmark::DoNotOptimize(buffer);
            result_count += buffer.size();

            remaining = remaining.subspan(count);
        }
        benchmark::ClobberMemory();
        if (result_count != row_count * fanout) {
            state.SkipWithError("Unexpected join result count");
            return;
        }
    }

    state.counters["probe_rows/s"] =
        benchmark::Counter(row_count, benchmark::Counter::kIsIterationInvariantRate);
    state.SetItemsProcessed(state.iterations() * result_count);
    state.SetBytesProcessed(state.iterations() * result_count *
                            sizeof(std::pair<std::uint64_t, std::uint64_t>));
}

BENCHMARK(BM_HashJoinFanoutOfOneEqualRowCounts)
    ->RangeMultiplier(4)
    ->Range(1 << 10, 1 << 22)
    ->Unit(benchmark::kMicrosecond);

BENCHMARK(BM_HashJoinFanoutOfOneGrowingBuildCount)
    ->RangeMultiplier(4)
    ->Range(1 << 10, 1 << 22)
    ->Unit(benchmark::kMicrosecond);

BENCHMARK(BM_HashJoinGrowingFanout)->Apply([](auto* b) {
    for (std::int64_t rows{ 1 << 10 }; rows <= (1 << 18); rows *= 4) {
        for (std::int64_t fanout{ 1 }; fanout <= (1 << 10); fanout *= 4) {
            b->Args({ rows, fanout });
        }
    }
}) -> Unit(benchmark::kMicrosecond);

BENCHMARK(BM_HashJoinOneToManyJoinProbe)
    // Small hash table
    ->Args({ 1024, 1024 })
    ->Args({ 1024, 128 })
    ->Args({ 1024, 1 })

    // Output batch boundary conditions
    ->Args({ 1023, 1 })
    ->Args({ 1025, 1 })
    ->Args({ 2048, 1 })
    ->Args({ 2049, 1 })

    // Medium hash table
    ->Args({ 1 << 16, 1 << 16 })
    ->Args({ 1 << 16, 1024 })
    ->Args({ 1 << 16, 64 })
    ->Args({ 1 << 16, 8 })
    ->Args({ 1 << 16, 1 })

    // Large hash table
    ->Args({ 1 << 20, 1 << 20 })
    ->Args({ 1 << 20, 1 << 14 })
    ->Args({ 1 << 20, 1024 })
    ->Args({ 1 << 20, 64 })
    ->Args({ 1 << 20, 1 })
    ->Unit(benchmark::kMicrosecond);
} // namespace veq::bench
