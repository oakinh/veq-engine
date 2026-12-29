#include <algorithm>
#include <expected>
#include <gtest/gtest.h>

#include <ranges>
#include <unordered_map>
#include <unordered_set>

#include <veq/execution/count_aggregation.hpp>
#include <veq/execution/scan.hpp>
#include <veq/storage/table/table.hpp>

#include "../benchmarks/util/column_batch_builders.hpp"
#include "../benchmarks/util/table_builders.hpp"
#include "fixtures/table_fixtures.hpp"
#include "util/find_collision.hpp"

class CountAggregationTest : public testing::Test {
  protected:
    veq::Table t0_{ veq::test::makeTinyTable() };

    std::vector<veq::ColumnView> column_views_{
        veq::ColumnView{ t0_.id },
        veq::ColumnView{ t0_.age },
        veq::ColumnView{ t0_.occupation_id }
    };

    std::vector<std::size_t> selected_indexes{ 0, 1, 2, 3, 5, 6, 7 };

    // veq::SelectedBatch sb0_{ .columns = column_views_,
    //                          .selection = selected_indexes,
    //                          .size = selected_indexes.size() };
    veq::Batch sb0_ { .col_views = column_views_, .selection = selected_indexes };

    veq::Scan scan_{ t0_, 1024 };
    auto res { scan_.fetchData() };
    auto cb0_ = scan_.getColumnViews();;

    veq::CountAggregation aggregation0_{ 2 };
};

class CountHashTableTest : public testing::Test {
  protected:
    veq::CountHashTable ht0_{};
};

// CountAggregation Tests

TEST_F(CountAggregationTest, FinalizeCalledBeforeConsumeMaterializesSizeZeroResult) {
    aggregation0_.finalize();
    auto [col_views, selection]{ aggregation0_.getResult() };

    EXPECT_EQ(col_views.size(), 2);
    ASSERT_EQ(col_views[0].size(), 0);
    ASSERT_EQ(col_views[1].size(), 0);
}

TEST_F(CountAggregationTest, FinalizeIsIdempotent) {
    aggregation0_.reset();
    aggregation0_.consume(sb0_);
    aggregation0_.consume(cb0_);
    aggregation0_.finalize();
    const auto first_res{ aggregation0_.getResult() };

    EXPECT_EQ(first_res.col_views.size(), 2);
    ASSERT_EQ(first_res.col_views[0].size(), first_res.col_views[1].size());
    std::size_t first_finalize_size{ first_res.col_views[0].size() };

    aggregation0_.finalize();

    const auto second_res{ aggregation0_.getResult() };

    EXPECT_EQ(second_res.col_views.size(), 2);
    ASSERT_EQ(first_finalize_size, second_res.col_views[0].size());
    ASSERT_EQ(first_finalize_size, second_res.col_views[1].size());
}

TEST_F(CountAggregationTest, NoDuplicateKeys) {
    aggregation0_.consume(sb0_);
    aggregation0_.consume(cb0_);
    aggregation0_.finalize();

    std::unordered_map<std::uint64_t, std::uint64_t> seen_key_tracker{};

    const auto result{ aggregation0_.getResult() };
    EXPECT_EQ(result.col_views.size(), 2);

    for (std::size_t i{}; i < result.col_views[0].size(); ++i) {
        auto key{ result.col_views[0][i] };
        ASSERT_EQ(seen_key_tracker.find(key), seen_key_tracker.end());
        seen_key_tracker.emplace(key, result.col_views[1][i]);
    }
}

TEST_F(CountAggregationTest, CorrectConsumeUsageDoesntThrow) {
    EXPECT_NO_THROW(aggregation0_.consume(sb0_));
}

TEST_F(CountAggregationTest, CorrectlySumsFromSelectedBatch) {
    aggregation0_.consume(sb0_);
    aggregation0_.finalize();
    const auto result{ aggregation0_.getResult() };

    EXPECT_EQ(result.col_views.size(), 2);
    auto keys { result.col_views[0] };
    auto counts { result.col_views[1] };
    ASSERT_EQ(keys.size(), counts.size());

    std::unordered_map<std::uint64_t, std::uint64_t> expected_output = {
        { 100, 3 }, { 200, 1 }, { 300, 2 }, { 400, 1 }
    };

    ASSERT_EQ(expected_output.size(), keys.size());

    for (std::size_t i{}; i < keys.size(); ++i) {

        const auto& expected_count{ expected_output.find(keys[i]) };
        if (expected_count == expected_output.end())
            GTEST_FAIL();

        ASSERT_EQ(expected_count->second, counts[i]);
    }
}

TEST_F(CountAggregationTest, CorrectlySumsFromColumnBatch) {
    aggregation0_.consume(cb0_, 2);
    aggregation0_.finalize();
    const auto result{ aggregation0_.getResult() };

    EXPECT_EQ(result.col_views.size(), 2);
    auto keys { result.col_views[0] };
    auto counts { result.col_views[1] };

    ASSERT_EQ(keys.size(), counts.size());

    std::unordered_map<std::uint64_t, std::uint64_t> expected_output = {
        { 100, 4 }, { 200, 3 }, { 300, 2 }, { 400, 1 }
    };

    ASSERT_EQ(expected_output.size(), keys.size());

    for (std::size_t i{}; i < keys.size(); ++i) {

        const auto& expected_count{ expected_output.find(keys[i]) };
        if (expected_count == expected_output.end())
            GTEST_FAIL();

        ASSERT_EQ(expected_count->second, counts[i]);
    }
}

// CountHashTable Tests

TEST_F(CountHashTableTest, ResetSetsOccupiedCountToZeroAndBoolsToFalse) {
    for (std::size_t i{}; i < 50; ++i) {
        ht0_.insert(i);
    }

    ht0_.reset();

    ASSERT_EQ(ht0_.getOccupiedCount(), 0);

    const auto& buckets{ ht0_.getBuckets() };
    for (const auto& bucket : buckets) {
        ASSERT_FALSE(bucket.occupied_);
    }
}

TEST_F(CountHashTableTest, RehashPreservesElements) {
    for (std::size_t i{ 1 }; i <= 1000; ++i) {
        ht0_.insert(i);
    }

    const auto& buckets{ ht0_.getBuckets() };

    std::unordered_map<uint64_t, uint64_t> unique_tracker{};
    std::size_t occupied_count{};
    std::size_t unoccupied_count{};
    for (const auto& bucket : buckets) {
        if (bucket.occupied_) {
            ASSERT_GE(bucket.key_, 1);
            ASSERT_LE(bucket.key_, 1000);
            ASSERT_EQ(bucket.count_, 1);
            unique_tracker.emplace(bucket.key_, 1);
            ++occupied_count;
        } else {
            ++unoccupied_count;
        }
    }
    ASSERT_EQ(occupied_count, ht0_.getOccupiedCount());
    ASSERT_EQ(unique_tracker.size(), 1000);
    ASSERT_TRUE(static_cast<double>(1000) / static_cast<double>(1000 + unoccupied_count) <= 0.70);
}

TEST_F(CountHashTableTest, RehashHandlesCollisions) {
    const auto [key1, key2]{ findCollision(2048) };
    ASSERT_EQ(ht0_.getBuckets().size(), 1024);

    std::unordered_set<std::uint64_t> expected_keys{};

    for (std::uint64_t key{}; expected_keys.size() < 715; ++key) {
        if (key != key1 && key != key2) {
            ht0_.insert(key);
            expected_keys.insert(key);
        }
    }

    ht0_.insert(key1);
    expected_keys.insert(key1);

    ASSERT_EQ(ht0_.getBuckets().size(), 1024);

    ht0_.insert(key2); // Resize triggered
    expected_keys.insert(key2);

    ASSERT_GT(ht0_.getBuckets().size(), 1024);

    for (const auto& bucket : ht0_.getBuckets()) {
        if (bucket.occupied_) {
            ASSERT_EQ(expected_keys.erase(bucket.key_), 1);
        }
    }

    ASSERT_TRUE(expected_keys.empty());
}

TEST_F(CountAggregationTest, CountsAcrossManyBatchesIsCorrect) {
    std::size_t row_count{ 1 << 16 };
    std::size_t cardinality{ 16 };

    veq::Table table{ veq::bench::buildVariableCardinalityOccupationTable(row_count, cardinality) };
    veq::Scan scan{ table, 1024 };

    auto batches{ veq::bench::buildBatches(scan) };

    std::size_t rows_consumed{};
    for (const auto& batch : batches) {
        rows_consumed += batch.col_views.size();
        aggregation0_.consume(batch);
    }
    ASSERT_EQ(rows_consumed, row_count);

    aggregation0_.finalize();

    auto col_views = aggregation0_.getResult().col_views;
    auto keys { col_views[0] };
    auto counts { col_views[1] };

    std::uint64_t total{};
    for (auto count : counts) {
        total += count;
    }

    ASSERT_EQ(row_count, total);
    ASSERT_EQ(std::min(row_count, cardinality), keys.size());
}

// TEST(CountHashTableTest, HappyPath) {
//     veq::Table tiny_table { veq::test::makeTinyTable() };
//     veq::CountHashTable hash_table {};
//
//     for (std::size_t i {}; i < tiny_table.id.size(); ++i) {
//         hash_table.insert(tiny_table.occupation_id[i]);
//     }
//     const auto& buckets { hash_table.getBuckets() };
//
//     for (const auto& bucket : buckets) {
//         if (bucket.occupied_) {
//             ASSERT_GT(bucket.count_, 0);
//         }
//     }
//
// }
