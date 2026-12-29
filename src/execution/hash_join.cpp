
#include <veq/execution/hash_join.hpp>

#include <functional>

namespace veq {

void HashJoin::consume(const Batch& input) {
    // Key: join attribute, value: RecordId / global row index
    auto& [ col_views, selection ] = input;
    const ColumnView join_key_col{ col_views[build_col_join_idx_] };

    auto operating_selection { selection.value_or(std::views::iota(std::size_t{0}, std::size_t{batch_size_})) };

    const auto build_id_col { col_views[table_build_id_idx_] };
    for (std::size_t i : operating_selection) {
        hash_table_[join_key_col[i]].emplace_back(build_id_col[i]);
    }
    auto new_size { build_columns_buffer_[table_build_id_idx_].size() + col_views[0].size() };
    build_columns_buffer_[table_build_id_idx_] = std::span { build_columns_buffer_[table_build_id_idx_].data(), new_size };
}

OperatorResult HashJoin::execute(const Batch& batch) {
    auto probe_selection { batch.selection.value_or(
        std::views::iota(std::size_t{0}, std::size_t{batch_size_})) };
    const auto probe_col_views { batch.col_views };
    if (finished_last_batch_) {
        assert(last_probe_selection_idx_ == 0);
        assert(last_build_match_idx_ == 0);
    }

    const ColumnView probe_join_key_col{ probe_col_views[probe_col_join_idx_] };

    std::size_t output_buffer_idx{};
    assert(last_probe_selection_idx_ < probe_selection.size());
    for (std::size_t probe_i{ last_probe_selection_idx_ };
         probe_i < probe_selection.size(); ++probe_i) {

        std::size_t probe_selection_idx{ probe_selection[probe_i] };
        last_probe_selection_idx_ = 0; // TODO: Wasteful to run every time.

        const auto it{ hash_table_.find(probe_join_key_col[probe_selection_idx]) };

        if (it != hash_table_.end()) {
            const auto& matched_ids{ it->second };

            assert(last_build_match_idx_ < matched_ids.size());
            for (std::size_t build_matched_idx{ last_build_match_idx_ };
                 build_matched_idx < matched_ids.size(); ++build_matched_idx) {
                last_build_match_idx_ = 0; // TODO: Wasteful to run every time

                if (output_buffer_idx == batch_size_) {
                    output_column_views_[0] = std::span { joined_ids_buffers_.first }.first(output_buffer_idx);
                    output_column_views_[1] = std::span { joined_ids_buffers_.second }.first(output_buffer_idx);

                    // Resumption tracking indices
                    last_build_match_idx_ = build_matched_idx;
                    last_probe_selection_idx_ = probe_i;
                    finished_last_batch_ = false;
                    return OperatorResult::HAS_MORE_OUTPUT;
                }

                auto global_build_row_id{ matched_ids[build_matched_idx] };
                auto global_probe_row_id { probe_col_views[table_probe_id_idx_][probe_selection_idx] };

                // Output buffer assignment
                assert(it->first == probe_join_key_col[probe_selection_idx]);

                joined_ids_buffers_.first[output_buffer_idx] = global_build_row_id;
                joined_ids_buffers_.first[output_buffer_idx] = global_probe_row_id;

                ++output_buffer_idx;
            }
        }
    }

    output_column_views_[0] = std::span { joined_ids_buffers_.first }.first(output_buffer_idx);
    output_column_views_[1] = std::span { joined_ids_buffers_.second }.first(output_buffer_idx);

    // No resumption needed
    last_build_match_idx_ = 0;
    last_probe_selection_idx_ = 0;
    finished_last_batch_ = true;
    return OperatorResult::NEED_MORE_INPUT;
}
#ifndef NDEBUG
std::size_t HashJoin::getHashTableRecordIdCount() {
    std::size_t count{};
    for (const auto& record_ids : hash_table_ | std::views::values) {
        count += record_ids.size();
    }
    return count;
}
#endif
} // namespace veq
