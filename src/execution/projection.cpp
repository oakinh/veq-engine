#include <cassert>
#include <veq/execution/projection.hpp>

namespace veq {

OperatorResult Projection::execute(const Batch& batch) {
    output_column_views_size_ = batch.col_views.size();

    std::size_t retained_idx {};
    for (std::size_t i {}; i < batch.col_views.size(); ++i) {
        assert(retained_idx < retained_column_indices_.size());
        if (this->retained_column_indices_[retained_idx] == i) {
            output_column_views_[retained_idx] = batch.col_views[i];
            ++retained_idx;
        }
    }
    assert(retained_idx == retained_column_indices_.size());

    output_selection_size_ = retained_idx;

    return OperatorResult::NEED_MORE_INPUT;
}
} // namespace veq