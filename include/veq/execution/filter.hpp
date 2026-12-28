#pragma once

#include <ranges>
#include <veq/execution/interfaces/operator.hpp>

namespace veq {
template<typename Compare>
struct FilterOperation {
    Compare compare{};
    std::uint64_t value{};
};

template <typename Compare>
class Filter final : public Operator{
public:
    Filter(FilterOperation<Compare> filter_op, std::size_t target_col_idx)
        : filter_op_{ filter_op },
        target_col_idx_{ target_col_idx } {}

    OperatorResult execute(const Batch& batch) override {
        const auto& [compare, value] = filter_op_;
        const auto& [column_views, selection] = batch;
        std::size_t batch_size { column_views[0].size() };
        auto operating_selection { selection.value_or(std::views::iota(std::size_t{0}, std::size_t{batch_size})) };
        std::size_t output_idx {};
        for (std::size_t i : operating_selection) {
            if (compare(column_views[target_col_idx_][i], value)) {
                output_selection_[output_idx] = i;
                ++output_idx;
            }
        }
        output_selection_size_ = output_idx;

        // Copy the column views and set the size
        for (std::size_t i {}; i < column_views.size(); ++i) {
            output_column_views_[i] = column_views[i];
        }
        output_column_views_size_ = batch_size;

        return OperatorResult::NEED_MORE_INPUT;
    }


private:
    FilterOperation<Compare> filter_op_;
    std::size_t target_col_idx_ {};
};
} // namespace veq
