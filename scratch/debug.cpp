#include <../include/veq/storage/table/table.hpp>
#include <optional>
#include <span>

// template <typename Compare>
// auto scratchFilter(
//     const std::vector<std::vector<std::uint64_t>,
//     std::vector<std::uint64_t>>& batch,
//     Compare cmp,
//     std::size_t elem_col_idx,
//     std::optional<std::size_t> count_col_idx
//     ) {
//     std::vector<std::vector<std::uint64_t>,
//     std::vector<std::uint64_t>> results {};
//     const auto& elem_col { batch[elem_col_idx] };
//     for (std::size_t i {}; i < elem_col.size(); ++i) {
//         if (cmp(elem_col[i])) {
//             results.push_back(batch[i]);
//         }
//     }
//
//     return results;
//
// }

struct Batch {
    std::span<std::vector<std::uint64_t>> col_view {};
    std::optional<std::vector<std::uint64_t>> selection;

};

template <typename Selection, typename Compare>
std::vector<std::uint64_t> filter(const Selection& selection, Compare cmp, std::span<const std::uint64_t> col_view) {
    std::vector<std::uint64_t> resulting_selection {};
    for (auto idx : selection) {
        if (cmp(col_view[idx])) {
            resulting_selection.push_back(idx);
        }
    }
    return resulting_selection;
}



int main() {
    veq::Table table;
    return 0;
}