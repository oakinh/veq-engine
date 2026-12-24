#include <fixtures/table_fixtures.hpp>
#include <gtest/gtest.h>
#include <veq/execution/scan.hpp>
#include <veq/storage/batch.hpp>
#include <veq/storage/table/table.hpp>

class ScanTest : public testing::Test {
  protected:
    veq::Table t0_{ veq::test::makeTinyTable() };
    veq::Table t1_{}; // Empty table
    veq::Table t2_{ veq::test::makeSizeOneTable() };
    veq::Scan s0_{ t0_, 4 };
    veq::Scan s1_{ t0_, 1 };
};

TEST_F(ScanTest, NextBatchIteratesThroughColumns) {
    s0_.fetchData();
    auto batch0 = s0_.getColumnViews();;
    EXPECT_EQ(batch0[0].size(), 4);
    EXPECT_EQ(batch0.size(), 3);

    s0_.fetchData();
    auto batch1 = s0_.getColumnViews();;
    EXPECT_EQ(batch1[0].size(), 4);
    EXPECT_EQ(batch1.size(), 3);

    s0_.fetchData();
    auto batch2 = s0_.getColumnViews();;
    EXPECT_EQ(batch2[0].size(), 2);
    EXPECT_EQ(batch2.size(), 3);
}

TEST_F(ScanTest, ReturnsBatchOfOneWithSizeOneBatch) {
    // std::size_t i{};
    // for (; s1_.hasNextBatch(); ++i) {
    //
    //     auto batch = s1_.getColumnViews();;
    //     EXPECT_EQ(batch.size, 1);
    //     EXPECT_EQ(t0_.id[i], batch.columns[0].data[i]);
    //     EXPECT_EQ(batch.start_row, i);
    // }
    s1_.fetchData();
    auto batch = s1_.getColumnViews();;
    EXPECT_EQ(batch[0].size(), 1);
    EXPECT_EQ(t0_.id[0], batch[0][0]);
}

TEST_F(ScanTest, ReturnsBatchWithEntireTableWhenBatchSizeIsGreaterThanTableSize) {
    veq::Scan scan{ t0_, 11 };
    scan.fetchData();
    auto batch = scan.getColumnViews();
    EXPECT_EQ(batch[0].size(), t0_.id.size());
}