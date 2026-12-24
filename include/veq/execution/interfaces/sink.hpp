#pragma once
#include <cstddef>
#include <vector>
#include <span>
#include <veq/execution/shared_types.hpp>

namespace veq {
struct SinkContext {
    std::size_t target_col_idx; // Can be the build_join_key_col or CA's key_col_idx
};

class Sink {
public:
    virtual void consume(const Batch& input) = 0;
    virtual void finalize() = 0;
    virtual ~Sink() = 0;
protected:
    bool finalized { false }; // For checking correct interface usage, results shouldn't be accessed until finalize is called

    std::vector<std::size_t> output_selection_ {};
    std::vector<std::span<std::uint64_t>> column_views_ {};
};
}