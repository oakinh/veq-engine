# Push Based Execution Model
## Questions to answer
1. What is the minimum information a downstream operator needs to process a batch?

2. Does an operator need to know which original table its input came from?

3. How should a second filter operate on the selection produced by a first filter?

4. What does a batch look like after a hash join or aggregation?
5. Can the same batch interface represent both borrowed table memory and newly computed data?

6. When may an operator safely overwrite or reuse its selection buffer?

## Decisions
Decisions: 
- Maintain the model of objects owning internal buffers for output. Access is granted with a std::span resized for the length of the output
- Switch selection indices to be local to the batch rather than global against the source table
## Batch, and Views
```c++
using ColumnView = std::span<const std::uint64_t>;
using SelectionView = std::span<const std::size_t>; // Holds LOCAL indices
struct Batch {
    std::span<ColumnView> col_views; // View into an operator buffer holding an array of ColumnViews into table data
    std::optional<SelectionView> selection;
};
```
## Operator Result
```c++
enum class OperatorResult : std::uint8_t {
    NEED_MORE_INPUT,
    HAS_MORE_OUTPUT,
    FINISHED
};
```
## Sources
For now, must just work with `Scan`
```c++
class Source {
public:
    // Used to save the information that doesn't change call-to-call
    void initializeSourceContext(SourceContext& context) = 0; 
    OperatorResult fetchData() = 0; // Does the actual scanning
    std::span<ColumnView> getColumnViews() const = 0;
protected:
    std::size_t last_scanned_idx;
    std::array<std::span<std::uint64_t>, MAX_COL_COUNT> column_views;
    std::size_t column_views_size;
};
```
### Source Context
```c++
struct SourceContext {
    const Table& table_;
};
```

## Operators
Must work for things like HashJoin::probe, Filter, Projection
```c++
class Operator {
public:
    Operator(ExecutionContext& context) = 0; // TODO: look into initializing context in constructor call vs separate method
    OperatorResult execute(const Batch& batch) = 0;
    
    SelectionView getSelectionView() const;
    std::span<ColumnView> getColumnViews() const;
protected:
    std::array<std::size_t, MAX_BATCH_SIZE> selection_;
    std::size_t selection_size_;
    
    std::array<std::span<std::uint64_t>, MAX_COL_COUNT> column_views_;
    std::size_t column_views_size_;
};
```
### Execution Context
This has to satisfy things like `Filter`, `Projection`, and `HashJoin::probe`.
```c++
struct CompareOperation {
    Compare cmp;
    std::optional<std::uint64_t> val;
};

struct ExecutionContext {
    CompareOperation cmp_op;
    std::vector<ColumnView> target_cols; // To support projection
    std::optional<std::size_t> target_col_idx; // For filtering, probing
};
```
## Sink Context
```c++
struct SinkContext {
    std::size_t target_col_idx; // Can be the build_join_key_col or CA's key_col_idx
    
};
```
## Sinks
This has to satisfy things like `HashJoin::build` and `CountAggregation`
```c++
class Sink {
public:
    Sink(const SinkContext&) = 0;
    
    void consume(const Batch& input) = 0;
    void finalize() = 0;
    
protected:
    bool finalized { false }; // For checking correct interface usage, results shouldn't be accessed until finalize is called
    
    std::vector<std::size_t> selection_;
    std::vector<std::span<std::uint64_t>> column_views_;
};
```

## Pipeline
Every pipeline consists of:
- 1 Source, 
- 0 or more Operators
- 1 Sink
```c++
class Pipeline {
    Pipeline(Source source, std::vector<Operator> operators, Sink sink);
    /* Fundamentally the loop is something like:
     * bool resume { true };
     * while (true) {
 *          
     *      if (has_more_output.empty() && scan.fetchData() != HAS_MORE_OUTPUT) resume = false;
     *      
     *      for loop over operators
     *      i initialized to has_more_output.top() OR if empty, 0
     *    
     *          call .execute on first stack element
     *          pop stack element if res != HAS_MORE_OUTPUT
     *          
     *          We add to stack if result is HAS_MORE_OUTPUT
     *      
     *      We break the loop and move to drain the pipeline if one returns FINISHED
     *      
     *      sink.consume()
     * }
     * End of pipeline, we call sink.finalize(). Then maybe we store the results in a buffer for another pipeline to use or something
     * We'd probably want to std::move from the sink's own buffer rather than copy it
     * 
     * 
     * 
     */ 
    
private:
    Source source;
    std::vector<Operator> operators;
    Sink sink;
    
    std::stack<std::size_t> has_more_output; // Dictates the operators idx we initialize the loop to
};
```

Meta pipeline should understand dependencies between pipelines. We'll use a DAG represented  by an adjacency list
```c++
class MetaPipeline {
public:
    MetaPipeline(std::vector<Pipeline> pipelines, std::vector<std::vector<std::size_t>> adj);
    void runPipeline(); // TODO: Should just 
private:
    using Pipeline_Idx = std::size_t;
    std::vector<Pipeline> pipelines_;
    std::vector<std::vector<Pipeline_Idx>> adj_;
};
```

## TODOs
1. Design a safety mechanism with OperatorResult::HAS_MORE_OUTPUT
    - It should detect when it is incorrectly given more input after returning this