#pragma once
#include <cstddef>
#include <vector>
#include <span>
#include <veq/execution/shared_types.hpp>

namespace veq {
class Sink {
public:
    virtual void consume(const Batch& input) = 0;
    virtual void finalize() = 0;
    virtual ~Sink() = default;
protected:
    bool finalized_ { false }; // For checking correct interface usage, results shouldn't be accessed until finalize is called
    std::array<ColumnView, TABLE_COLUMN_COUNT> output_column_views_ {};
    std::size_t output_column_views_size_ {};
};
}