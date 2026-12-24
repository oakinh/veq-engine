#pragma once
#include <vector>
#include <optional>
#include <cstdint>
#include <span>
#include <veq/execution/shared_types.hpp>

#include "veq/storage/batch.hpp"
#include "veq/storage/table/schema.hpp"

namespace veq {

template <typename Compare>
struct CompareOperation {
    Compare cmp;
    std::optional<std::uint64_t> val;
};

template <typename Compare>
struct ExecutionContext {
    CompareOperation<Compare> cmp_op;
    std::vector<ColumnView> target_cols; // To support projection
    std::optional<std::size_t> target_col_idx; // For filtering, probing
};

template <typename Compare>
class Operator {
public:
    //Operator(ExecutionContext<Compare>& context); // TODO: look into initializing context in constructor call vs separate method
    virtual void initializeExecutionContext(ExecutionContext<Compare>& context) = 0;
    virtual OperatorResult execute(const Batch& batch) = 0;

    SelectionView getSelectionView() const;
    std::span<ColumnView> getColumnViews() const;

    virtual ~Operator() = 0;
protected:
    std::array<std::size_t, MAX_BATCH_SIZE> selection_ {};
    std::size_t selection_size_ {};

    std::array<std::span<std::uint64_t>, TABLE_COLUMN_COUNT> column_views_ {};
    std::size_t column_views_size_ {};
};
}
