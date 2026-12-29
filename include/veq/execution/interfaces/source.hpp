#pragma once
#include <cstddef>
#include <array>
#include <span>
#include <cstdint>
#include <optional>

#include <veq/storage/table/schema.hpp>
#include <veq/storage/table/table.hpp>
#include <veq/execution/shared_types.hpp>

namespace veq {
struct SourceContext {
    const Table* table_;
    std::size_t batch_size_;
};

class Source {
public:
    Source(std::size_t batch_size)
        : batch_size_(batch_size)
    {}

    // Used to save the information that doesn't change call-to-call
    //virtual void initializeSourceContext(SourceContext& context) = 0;
    virtual OperatorResult fetchData() = 0; // Does the actual scanning
    virtual BatchView getColumnViews() const = 0;
    virtual Batch getBatch() const = 0;
    virtual ~Source() = default;
protected:
    std::size_t next_to_scan_idx_ {};
    std::array<ColumnView, TABLE_COLUMN_COUNT> column_views_ {};
    std::size_t column_views_size_ {};

    // Source context
    const Table* table_ { nullptr };
    std::size_t batch_size_{};
};
}