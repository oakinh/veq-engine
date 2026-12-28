#pragma once
#include <cstdint>
#include <span>

namespace veq {

using ColumnView = std::span<const std::uint64_t>;
using BatchView = std::span<const ColumnView>;

using SelectionView = std::span<const std::size_t>; // Holds LOCAL indices
struct Batch {
    BatchView col_views;
    //std::span<ColumnView> col_views; // View into an operator buffer holding an array of ColumnViews into table data
    std::optional<SelectionView> selection { std::nullopt };
};

enum class OperatorResult : std::uint8_t {
    NEED_MORE_INPUT,
    HAS_MORE_OUTPUT,
    FINISHED
};
}