#include <algorithm>
#include <gtest/gtest.h>
#include <ranges>
#include <veq/execution/filter.hpp>
#include <veq/execution/scan.hpp>

#include "fixtures/table_fixtures.hpp"

class FilterTest : public testing::Test {
  protected:
    veq::Table t0_{ veq::test::makeTinyTable() };
    veq::Scan s0_{ t0_, 4 };
    veq::Scan s1_{ t0_, 5 };
    veq::Scan s2_{ t0_, 1 };
    //veq::Filter f0_{};
};

TEST_F(FilterTest, FiltersDataWithNonContiguousSelection) {
    const veq::FilterOperation<std::greater<>> filter_op{ std::greater<>{}, 30 };
    veq::Filter<std::greater<>> filter { filter_op, 1 };


    { // Batch 0
        s0_.fetchData();
        const auto scan_batch { s0_.getColumnViews() };
        auto res { filter.execute({ .col_views = scan_batch }) };
        EXPECT_EQ(res, veq::OperatorResult::NEED_MORE_INPUT);
        auto batch0 { filter.getBatch() };
        // veq::SelectedBatch batch0{ f0_.apply(s0_.nextBatch(), veq::ColumnView{ t0_.age.data() },
        //                                      filter_op) };
        EXPECT_TRUE(batch0.selection.has_value());
        EXPECT_EQ(batch0.selection.value().size(), 1);
        EXPECT_TRUE(std::ranges::contains(batch0.selection.value(), 3));
    }

    { // Batch 1
        s0_.fetchData();
        const auto scan_batch { s0_.getColumnViews() };
        auto res { filter.execute({ .col_views = scan_batch }) };
        EXPECT_EQ(res, veq::OperatorResult::NEED_MORE_INPUT);
        auto batch1 { filter.getBatch() };

        EXPECT_TRUE(batch1.selection.has_value());
        auto selection { batch1.selection.value() };
        EXPECT_EQ(selection.size(), 2);
        EXPECT_TRUE(std::ranges::contains(selection, 7));
        EXPECT_TRUE(std::ranges::contains(selection, 6));
    }

    { // Batch 2
        s0_.fetchData();
        const auto scan_batch { s0_.getColumnViews() };
        auto res { filter.execute({ .col_views = scan_batch }) };
        EXPECT_EQ(res, veq::OperatorResult::NEED_MORE_INPUT);
        auto batch2 { filter.getBatch() };

        EXPECT_FALSE(batch2.selection.has_value());
    }
    EXPECT_EQ(s0_.fetchData(), veq::OperatorResult::FINISHED);
}

TEST_F(FilterTest, ReturnsFullSelectionWhenAllRowsMatchWithBatchSize5) {
    const veq::FilterOperation<std::greater<>> filter_op{ std::greater<>{}, 0 };
    veq::Filter<std::greater<>> filter { filter_op, 1 };

    int i {};
    while (s1_.fetchData() == veq::OperatorResult::HAS_MORE_OUTPUT) {
        filter.execute({ .col_views = s1_.getColumnViews() });
        auto batch { filter.getBatch() };
        EXPECT_EQ(batch.selection.value_or({}).size(), 5);
        ++i;
    }

    EXPECT_EQ(i, 2);
}

TEST_F(FilterTest, ReturnsFullSelectionWhenAllRowsMatchWithBatchSize1) {
    const veq::FilterOperation<std::greater<>> filter_op{ std::greater<>{}, 0 };
    veq::Filter<std::greater<>> filter { filter_op, 1 };

    int i {};
    while (s2_.fetchData() == veq::OperatorResult::HAS_MORE_OUTPUT) {
        filter.execute({ .col_views = s2_.getColumnViews() });
        auto batch { filter.getBatch() };
        EXPECT_EQ(batch.selection.value_or({}).size(), 1);
        ++i;
    }
    EXPECT_EQ(i, 10);
}