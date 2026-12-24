#include <cassert>
#include <veq/execution/projection.hpp>

namespace veq {

OperatorResult Projection::execute(const Batch& batch) {
    output_column_views_size_ = batch.col_views.size();
    auto [col_views, selection] = batch;

    std::size_t retained_idx {};
    for (std::size_t i {}; i < col_views.size(); ++i) {
        assert(retained_idx < retained_column_indices_.size());
        if (this->retained_column_indices_[retained_idx] == i) {
            output_column_views_[retained_idx] = col_views[i];
            ++retained_idx;
        }
    }
    assert(retained_idx == retained_column_indices_.size());

    assert(output_column_views_size_ == retained_idx);
    if (selection.has_value()) {
        for (std::size_t i {}; i < selection.size(); ++i) {
            output_selection_[i] = selection[i];
        }
        output_selection_size_ = selection.size();
    }

    return OperatorResult::NEED_MORE_INPUT;
}
} // namespace veq