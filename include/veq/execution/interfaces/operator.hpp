#pragma once
#include <vector>
#include <optional>
#include <cstdint>
#include <span>
#include <veq/execution/shared_types.hpp>

#include "veq/storage/batch.hpp"
#include "veq/storage/table/schema.hpp"

namespace veq {

// template <typename Compare>
// struct CompareOperation {
//     Compare cmp;
//     std::optional<std::uint64_t> val;
// };
//
// template <typename Compare>
// struct ExecutionContext {
//     CompareOperation<Compare> cmp_op;
//     std::vector<ColumnView> target_cols; // To support projection
//     std::optional<std::size_t> target_col_idx; // For filtering, probing
// };

class Operator {
public:
    virtual OperatorResult execute(const Batch& batch) = 0;

    // SelectionView getSelectionView() const;
    // //SelectionView getSelectionView() const { return std::span{ output_selection_ }.first(output_selection_size_); }
    // BatchView getBatchView() const { return std::span{ output_column_views_ }.first(output_column_views_size_); }
    Batch getBatch() const;

    virtual ~Operator() = default;
protected:
    std::array<std::size_t, MAX_BATCH_SIZE> output_selection_ {};
    std::size_t output_selection_size_ {};

    std::array<ColumnView, TABLE_COLUMN_COUNT> output_column_views_ {};
    std::size_t output_column_views_size_ {};
};


inline Batch Operator::getBatch() const {
    return {
        std::span { output_column_views_ }.first(output_column_views_size_),
        output_selection_size_ > 0
        ? std::optional { std::span { output_selection_ }.first(output_selection_size_) }
        : std::nullopt
    };
}
}
