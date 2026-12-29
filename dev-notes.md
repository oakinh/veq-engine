# First-pass reflection


# Testing
## Tests that could still be written
### Scan
- With a max batch size
- With a large table
### Filter
- Other types of Compare operations
- 50% pass filter
- 75% pass filter
- 100% pass filter
### Pipeline
- Large table

# DB 7.2 Execution Model Engineering Log
- What did I originally assume?
- What problem exposed a flaw in that assumption?
- How did I resolve it?
- What trade-offs did my solution introduce?

HashJoin::buildColumnsBuffer
- I thought that it would be best to accept the entire buildColumn view at construction
- Issue: This requires that all build columns to be stored externally before the hashJoin can even be constructed, much less consume called and finalized
- Resolution: Not require it at construction, and instead increasingly expand the span size/view