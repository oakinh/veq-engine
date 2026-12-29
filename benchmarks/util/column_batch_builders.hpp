#pragma once
#include "table_builders.hpp"
#include <vector>
#include <veq/execution/scan.hpp>
#include <veq/storage/batch.hpp>

namespace veq::bench {
inline std::vector<Batch> buildBatches(Scan& scan) {
    std::vector<Batch> batches {};

    while (scan.fetchData() == OperatorResult::HAS_MORE_OUTPUT) {
        batches.push_back(scan.getBatch());
    }

    return batches;
}
} // namespace veq::bench
