#include "fixtures/table_fixtures.hpp"
#include <gtest/gtest.h>
#include <veq/execution/projection.hpp>

class ProjectionTest : public testing::Test {
  protected:
    veq::Table t0_{ veq::test::makeTinyTable() };
    std::vector<veq::ColumnView> column_views_{
        veq::ColumnView{ t0_.id },
        veq::ColumnView{ t0_.age },
        veq::ColumnView{ t0_.occupation_id }
    };
    std::vector<std::size_t> selected_indexes_{ 3, 6, 7 };

    veq::Batch sb0_ { .col_views = column_views_, .selection = selected_indexes_ };
};

TEST_F(ProjectionTest, PerformsZeroCopies) {
    std::vector<std::size_t> retained_col_idxs { 0 };
    veq::Projection projection { retained_col_idxs };

    projection.execute(sb0_);
    auto projected_batch { projection.getBatch() };

    EXPECT_EQ(projected_batch.selection.value_or({}).size(), sb0_.selection.value().size());
    EXPECT_EQ(projected_batch.col_views.size(), column_views_[0].size());
}

TEST_F(ProjectionTest, ProjectionReturnsOnlySelectedColumn) {
    std::vector<std::size_t> retained_col_idxs { 0 };
    veq::Projection projection { retained_col_idxs };
    projection.execute(sb0_);
    auto [col_views, selection ] = projection.getBatch();

    EXPECT_EQ(col_views.size(), 1);
    EXPECT_EQ(col_views[0][0], t0_.id.data()[0]);
}

TEST_F(ProjectionTest, ReturnsMultipleSelectedColumns) {

    std::vector<std::size_t> retained_col_idxs { 0, 1, 2 };
    veq::Projection projection { retained_col_idxs };
    projection.execute(sb0_);

    auto [col_views, selection] = projection.getBatch();
    EXPECT_EQ(col_views.size(), 3);
}

TEST_F(ProjectionTest, PreservesTargetColumnOrder) {
    std::vector<std::size_t> retained_col_idxs { 0, 1, 2 };
    std::vector<std::uint64_t> first_row_data { t0_.id[0], t0_.age[0], t0_.occupation_id[0] };
    veq::Projection projection { retained_col_idxs };
    projection.execute(sb0_);

    auto [col_views, selection] = projection.getBatch();
    EXPECT_EQ(retained_col_idxs.size(), col_views.size());
    for (std::size_t i{}; i < col_views.size(); ++i) {
        ASSERT_EQ(first_row_data, col_views[i][0]);
    }
}