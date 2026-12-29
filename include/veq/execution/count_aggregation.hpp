#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include <stdexcept>
#include <optional>

#include <veq/storage/column.hpp>
#include <veq/execution/shared_types.hpp>
#include <veq/execution/interfaces/sink.hpp>



namespace veq {
class CountHashTable {
  public:
    using Key = std::uint64_t;

    void insert(Key key);

    void reset();

    struct Bucket {
        Key key_{};
        std::uint64_t count_{};
        bool occupied_ = false;
    };

    const std::vector<Bucket>& getBuckets() const {
        return buckets_;
    }
    std::size_t getOccupiedCount() const {
        return occupied_count_;
    }

  private:
    static constexpr double MAX_LOAD_FACTOR_{ 0.70 };
    static constexpr std::size_t GROWTH_FACTOR_{ 2 };
    static constexpr std::size_t INITIAL_CAPACITY_{ 1024 };

    std::vector<Bucket> buckets_{ INITIAL_CAPACITY_ };
    std::size_t occupied_count_{};
    using Hasher = std::hash<Key>;

    static std::size_t hashKey(Key key, std::size_t bucket_size);

    void rehash(std::size_t new_capacity);

    bool exceedsLoadFactor() const;
};


class CountAggregation final : public Sink {
public:
    explicit CountAggregation(std::size_t key_column_idx)
        : Sink(),
        key_column_idx_{ key_column_idx } {
        output_column_views_size_ = 2;
    }

    void consume(const Batch& input) override;
    void finalize() override;

    Batch getResult() {
        if (!finalized_) throw new std::logic_error("Cannot retrieve results before finalize() has been called");
        output_column_views_[0] = std::span { result_.keys_ };
        output_column_views_[1] = std::span { result_.counts_ };

        return {
            .col_views = std::span { output_column_views_ }.first(output_column_views_size_),
            .selection = std::nullopt
        };
    }

    void reset();

private:
    struct CountAggregationResult {
        Column keys_;
        Column counts_;
    };

    std::size_t key_column_idx_ {};

    CountAggregationResult result_ {};
    CountHashTable hash_table_ {};
};

// class CountAggregation {
//   public:
//     // TODO: Reconsider this interface. Look into modifying the view, or...
//     // ...holding the target column in a buffer like we do for filter and projection
//     void consume(const SelectedBatch& batch, std::size_t key_column_idx);
//     void consume(const ColumnBatch& batch, std::size_t key_column_idx);
//
//     void finalize();
//     const CountAggregationResult& result() const {
//         return result_;
//     }
//
//     void reset();
//
//   private:
//     CountHashTable hash_table_{};
//     CountAggregationResult result_{};
// };
} // namespace veq
