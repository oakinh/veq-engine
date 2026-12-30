#include <algorithm>
#include <cassert>
#include <gtest/gtest.h>
#include <numeric>
#include <veq/execution/hash_join.hpp>
#include <veq/execution/projection.hpp>
#include <veq/storage/batch.hpp>
#include <veq/storage/table/table.hpp>

#include "fixtures/table_fixtures.hpp"

class HashJoinTest : public testing::Test {
  protected:
    veq::Table t1_{ veq::test::makeTinyTable(1) };
    veq::Table t2_{ veq::test::makeTinyTable(2) };

    std::vector<veq::ColumnView> column_views_tiny_1_{
        veq::ColumnView{ t1_.id }, veq::ColumnView{ t1_.age },
        veq::ColumnView{ t1_.occupation_id }
    };
    std::vector<std::size_t> selected_indexes_tiny_1_{ 0, 1, 2, 8 };

    veq::Batch tiny_batch_1_ { .col_views = column_views_tiny_1_, selected_indexes_tiny_1_ };

    std::vector<veq::ColumnView> column_views_tiny_2_{
        veq::ColumnView{ t2_.id }, veq::ColumnView{ t2_.age },
        veq::ColumnView{ t2_.occupation_id }
    };

    std::vector<std::size_t> selected_indexes_tiny_2_{ 0, 1, 2, 7 };

    veq::Batch tiny_batch_2_ { .col_views = column_views_tiny_2_, .selection = selected_indexes_tiny_2_ };

    veq::HashJoin hash_join_1_{ 2, 1, 1 };

    void SetUp() override {
        for (std::size_t i : selected_indexes_tiny_1_) {
            ASSERT_EQ(column_views_tiny_1_[1][i], 40);
        }
        ASSERT_EQ(column_views_tiny_2_[1][7], 40);
    }

    HashJoinTest() {

    }

    struct TestBatch {
        std::vector<veq::ColumnView> columns;
        std::vector<std::size_t> selection;

        veq::Batch getBatch() const {
            return { .col_views = columns, .selection = selection };
        }
    };

    static void appendOutput(const veq::Batch& output_batch,
                            std::vector<veq::test::RowPair>& results) {
        ASSERT_EQ(output_batch.col_views.size(), 2);
        const auto build_ids { output_batch.col_views[0] };
        const auto probe_ids { output_batch.col_views[1] };
        ASSERT_EQ(build_ids.size(), probe_ids.size());

        for (std::size_t i {}; i < build_ids.size(); ++i) {
            results.emplace_back(build_ids[i], probe_ids[i]);
        }
    }

    static void collectProbeResults(veq::HashJoin& hash_join, const veq::Batch& batch,
                                    std::vector<veq::test::RowPair>& results) {
        while (hash_join.execute(batch) == veq::OperatorResult::HAS_MORE_OUTPUT) {
            const auto output_batch{ hash_join.getBatch() };
            ASSERT_NO_FATAL_FAILURE(appendOutput(output_batch, results));
            EXPECT_EQ(output_batch.col_views[0].size(), veq::MAX_BATCH_SIZE);
        }

        ASSERT_NO_FATAL_FAILURE(appendOutput(hash_join.getBatch(), results));
    }

    static std::vector<TestBatch> makeBatches(
        veq::BatchView columns, std::span<const std::size_t> global_selection) {
        std::vector<TestBatch> batches {};
        const auto row_count { columns[0].size() };

        for (std::size_t start{}; start < row_count; start += veq::MAX_BATCH_SIZE) {
            const auto count { std::min(veq::MAX_BATCH_SIZE, row_count - start) };
            auto& batch { batches.emplace_back() };

            for (const auto& column : columns) {
                batch.columns.emplace_back(column.subspan(start, count));
            }

            for (std::size_t index : global_selection) {
                if (index >= start && index - start < count) {
                    batch.selection.emplace_back(index - start);
                }
            }
        }

        return batches;
    }

    void findFirstIncorrectProbeRow(const std::vector<veq::test::RowPair>& expected_results,
                                    const std::vector<veq::test::RowPair>& actual_results,
                                    std::size_t probe_size) {
        std::vector<std::size_t> expected_by_probe(probe_size);
        std::vector<std::size_t> actual_by_probe(probe_size);

        for (const auto& probe_idx : expected_results | std::views::values) {
            ++expected_by_probe.at(probe_idx);
        }

        for (const auto& probe_idx : actual_results | std::views::values) {
            ++actual_by_probe.at(probe_idx);
        }

        for (std::size_t i{}; i < probe_size; ++i) {
            if (expected_by_probe[i] != actual_by_probe[i]) {
                ADD_FAILURE() << "First incorrect probe row: " << i
                              << ", expected: " << expected_by_probe[i]
                              << ", actual: " << actual_by_probe[i];
                break;
            }
        }
    }

    void
    testHashJoinVariant(std::size_t build_size, std::size_t probe_size,
                        std::size_t build_col_join_idx, std::size_t probe_col_join_idx,
                        std::optional<std::vector<std::size_t>> build_selection = std::nullopt,
                        std::optional<std::vector<std::size_t>> probe_selection = std::nullopt) {
        const auto build{ veq::test::buildEvenlyDistributedAgeAndOccupationTable(build_size) };
        const auto probe{ veq::test::buildEvenlyDistributedAgeAndOccupationTable(probe_size) };
        auto build_cols{ veq::test::getTableCols(build) };
        auto probe_cols{ veq::test::getTableCols(probe) };

        //veq::HashJoin hash_join{ build_cols, probe_cols, build_col_join_idx, probe_col_join_idx };
        veq::HashJoin hash_join{ build_cols.size(), build_col_join_idx, probe_col_join_idx };


        std::vector<std::size_t> build_indices{
            build_selection.has_value() ? build_selection.value()
                                        : std::views::iota(std::size_t{}, build_size) |
                                              std::ranges::to<std::vector<std::size_t>>()
        };

        // Build phase
        // TODO: Do the build phase in batches
        hash_join.consume({ .col_views = build_cols, .selection = build_indices });
        hash_join.finalize();

#ifndef NDEBUG
        ASSERT_EQ(build_indices.size(), hash_join.getHashTableRecordIdCount());
#endif

        std::vector<veq::test::RowPair> results{};
        //std::pair<std::vector<std::uint64_t>, std::vector<std::uint64_t>> results {};

        // Probe phase
        std::vector<std::size_t> probe_indices{
            probe_selection.has_value() ? probe_selection.value()
                                        : std::views::iota(std::size_t{}, probe_size) |
                                              std::ranges::to<std::vector<std::size_t>>()
        };

        std::span remaining_indices{ probe_indices };
        std::span remaining_col_view { probe_cols };

        while (!remaining_indices.empty()) {
            const auto count{ std::min(veq::MAX_BATCH_SIZE, remaining_indices.size()) };

            veq::Batch batch{ remaining_col_view.first(count), remaining_indices.first(count) };

            collectProbeResults(hash_join, batch, results);

            remaining_indices = remaining_indices.subspan(count);
            remaining_col_view = remaining_col_view.subspan(count);
        }

        auto expected_results{ veq::test::referenceInnerJoin(build_cols[build_col_join_idx],
                                                             probe_cols[probe_col_join_idx],
                                                             build_cols[0],
                                                             probe_cols[0],
                                                             build_indices, probe_indices) };


        std::ranges::sort(expected_results);
        std::ranges::sort(results);

        EXPECT_EQ(expected_results.size(), results.size());

        findFirstIncorrectProbeRow(expected_results, results, probe_size);

        for (std::size_t i{}; i < results.size(); ++i) {
            ASSERT_EQ(expected_results[i], results[i]);
        }
    }
};

TEST_F(HashJoinTest, OneToManyTinyJoin) {
    hash_join_1_.consume(tiny_batch_1_);
    hash_join_1_.finalize();

    std::vector<veq::test::RowPair> joined_ids {};
    collectProbeResults(hash_join_1_, tiny_batch_2_, joined_ids);

    ASSERT_EQ(joined_ids.size(), 4);
    ASSERT_EQ(selected_indexes_tiny_1_.size(), 4);

    for (std::size_t i{}; i < 4; ++i) {
        ASSERT_EQ(joined_ids[i].first, selected_indexes_tiny_1_[i]);
        ASSERT_EQ(joined_ids[i].second, 7);
    }
}

TEST_F(HashJoinTest, BatchBoundariesHandledCorrectly) {
    auto build{ veq::test::buildEvenlyDistributedAgeAndOccupationTable(2050) };
    auto probe{ veq::test::buildEvenlyDistributedAgeAndOccupationTable(2050) };
    auto build_cols{ veq::test::getTableCols(build) };
    auto probe_cols{ veq::test::getTableCols(probe) };

    std::vector<std::size_t> selection{
        1023, 1024, 2047, 2048, 2049
    };

    veq::HashJoin hash_join(build_cols.size(), 0, 0);

    for (const auto& batch : makeBatches(build_cols, selection)) {
        hash_join.consume(batch.getBatch());
    }
    hash_join.finalize();

    std::vector<veq::test::RowPair> row_pair_results{};
    for (const auto& probe_batch : makeBatches(probe_cols, selection)) {
        ASSERT_NO_FATAL_FAILURE(
            collectProbeResults(hash_join, probe_batch.getBatch(), row_pair_results)
        );
    }

    std::vector<veq::test::RowPair> expected_results{
        { { 1023, 1023 }, { 1024, 1024 }, { 2047, 2047 }, { 2048, 2048 }, { 2049, 2049 } }
    };
    ASSERT_EQ(row_pair_results.size(), expected_results.size());

    for (std::size_t i{}; i < row_pair_results.size(); ++i) {
        EXPECT_EQ(row_pair_results[i], expected_results[i]);
    }
}

TEST_F(HashJoinTest, SparseSelectionAcrossMultipleBatches) {
    testHashJoinVariant(2050, 3075, 0, 0, veq::test::selectModulo(2050, 2, 1),
                        veq::test::selectModulo(3075, 3, 0));
}

TEST_F(HashJoinTest, ManyToManyAgeJoin) {
    testHashJoinVariant(2050, 2050, 1, 1);
}

TEST_F(HashJoinTest, HighFanoutExceedingBatchCapacity) {
    testHashJoinVariant(10250, 1025, 2, 2, veq::test::selectModulo(10250, 10, 0),
                        std::vector<std::size_t>{ 0 });
}

TEST_F(HashJoinTest, NoMatchesMadeWithNonEmptyInputs) {
    testHashJoinVariant(2050, 2050, 2, 2, veq::test::selectModulo(2050, 10, 3),
                        veq::test::selectModulo(2050, 10, 4));
}

TEST_F(HashJoinTest, EmptyBatchesBeforeValidMatch) {
    testHashJoinVariant(2050, 2050, 0, 0, std::vector<std::size_t>{ 2049 },
                        std::vector<std::size_t>{ 2049 });
}

TEST_F(HashJoinTest, JoinsWhenIdsDiffer) {
    std::size_t build_size{ 2050 };
    std::size_t probe_size{ 3075 };
    std::size_t build_col_join_idx{};
    std::size_t probe_col_join_idx{};

    const auto build{ veq::test::buildEvenlyDistributedAgeAndOccupationTable(build_size) };
    auto probe{ veq::test::buildEvenlyDistributedAgeAndOccupationTable(probe_size) };
    auto build_cols{ veq::test::getTableCols(build) };
    auto probe_cols{ veq::test::getTableCols(probe) };

    // Weakness of the current table generator is that id == physical row idx, so we change the ids
    for (auto& id : probe.id) {
        id += 500;
    }

    veq::HashJoin hash_join{ build_cols.size(), build_col_join_idx, probe_col_join_idx };

    std::vector<std::size_t> build_indices{ std::views::iota(std::size_t{}, build_size) |
                                            std::ranges::to<std::vector<std::size_t>>() };

    // Build phase
    for (auto test_batch : makeBatches(build_cols, build_indices)) {
        hash_join.consume(test_batch.getBatch());
    }
    hash_join.finalize();

#ifndef NDEBUG
    ASSERT_EQ(build_indices.size(), hash_join.getHashTableRecordIdCount());
#endif

    std::vector<veq::test::RowPair> results{};

    // Probe phase
    std::vector<std::size_t> probe_indices{ std::views::iota(std::size_t{}, probe_size) |
                                            std::ranges::to<std::vector<std::size_t>>() };

    for (auto test_batch : makeBatches(probe_cols, probe_indices)) {
        collectProbeResults(hash_join, test_batch.getBatch(), results);
    }

    auto expected_results{ veq::test::referenceInnerJoin(build_cols[build_col_join_idx],
                                                         probe_cols[probe_col_join_idx],
                                                         build_cols[0],
                                                         probe_cols[0],
                                                         build_indices, probe_indices) };

    std::ranges::sort(expected_results);
    std::ranges::sort(results);

    EXPECT_EQ(expected_results.size(), results.size());

    findFirstIncorrectProbeRow(expected_results, results, probe_size);

    for (std::size_t i{}; i < results.size(); ++i) {
        ASSERT_EQ(expected_results[i], results[i]);
    }
}
