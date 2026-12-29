#include <veq/execution/scan.hpp>
#include <veq/storage/batch.hpp>
#include <veq/storage/table/table.hpp>

namespace veq {
// ColumnBatch Scan::nextBatch() {
//     const std::size_t size{ std::min(table_.id.size() - last_row_, batch_size_) };
//
//     std::size_t new_start_row = last_row_;
//     last_row_ += size;
//
//     return ColumnBatch{ std::span{ columns_ }, new_start_row, size };
// }

// void Scan::initializeSourceContext(SourceContext& context) {
//     batch_size_ = context.batch_size_;
//     table_ = context.table_;
// }

OperatorResult Scan::fetchData() {
    const std::int64_t size { std::min(static_cast<std::int64_t>(table_.id.size()) - next_to_scan_idx_, batch_size_) };
    if (size <= 0 ) return OperatorResult::FINISHED;
    //column_views_size_ = size;

    std::size_t new_start_row = next_to_scan_idx_;
    next_to_scan_idx_ += size;

    for (std::size_t i {}; i < TABLE_COLUMN_COUNT; ++i) {
        column_views_[i] = std::span{ columns_in_table_[i] }.subspan(new_start_row, size);
    }
    return batch_size_ + new_start_row < table_.id.size()
        ? OperatorResult::HAS_MORE_OUTPUT
        : OperatorResult::FINISHED;
}

Batch Scan::getBatch() const {
    return {
        .col_views = std::span { column_views_ }.first(column_views_size_),
        .selection = std::nullopt
    };
}

BatchView Scan::getColumnViews() const {
    return std::span { column_views_ }.first(column_views_size_);
}
} // namespace veq
