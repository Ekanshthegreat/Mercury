# Read Mercury from the first order

The original commit already has a working order book. Start there. Git can
show the exact source without changing branches or touching local edits.

```sh
git show 8af901c:engine/core/types.hpp | nvim -R -c 'set filetype=cpp' -
```

In Neovim, type `/using Price` and press Enter. Use `n` for the next match,
`*` to find the word under the cursor and Ctrl-O to go back. Use `:q` to exit.
For any row below, substitute its revision and filename. To compare a file
with the current version use `git diff 8af901c HEAD -- engine/core/types.hpp`.

## First session: one price, two sellers

Start in [types.hpp](../engine/core/types.hpp). In C, you might write
`typedef int64_t Price;`. The C++ spelling is `using Price = std::int64_t;`.
A tick is one minimum price increment. At a tick size of $0.01, 101 ticks
means $1.01. A quantity of 100 means 100 shares. The aliases document units
but the compiler can still accept swapped quantities and prices. In contrast,
`enum class Side` distinguishes a side from an integer.

Find `time_priority_within_a_level` in [test_order_book.cpp](../tests/test_order_book.cpp).
Read the calls before the assertions. The last two arguments passed here
are the participant and order IDs. Track these separately.

| Call | Resting sellers at 101, oldest first | Total offered |
| --- | --- | ---: |
| Sell 100, ID 1 | 1 × 100 | 100 |
| Sell 100, ID 2 | 1 × 100, 2 × 100 | 200 |
| Buy 100, ID 10 | 2 × 100 | 100 |

Trace [the declaration](../engine/book/order_book.hpp) and
[implementation](../engine/book/order_book.cpp) in that order.

1. `Order` owns the original and remaining quantities. Why do we need both?
2. `LevelState` groups orders at one price. The ordered map chooses the best
   price. The list chooses the oldest order at that price. The hash index
   locates the order to cancel. Which object owns the order?
3. `submit_limit` builds an incoming order. Follow `crosses`, `match_against`
   and `rest`. Mark the first line where the book actually changes.
4. `find` returns a pointer. What happens if you save it and then cancel the
   same order? A null check after erasure cannot make an old pointer safe.
5. Change the incoming buy to 150 on paper. Predict the fills, remaining
   quantity, best ask, live IDs and result status. Verify against the code.

**Historical detail.** In the first commit, read the line that assigns an
automatic ID before validation. Does the comment about a rejected order
being a no-op cover the ID counter? Check the current implementation too.

## Continue through the history

Read one row per sitting. Use `git show --stat REV` to find tests introduced
alongside the implementation. These are selected commits, not every edit.

| Revision | File and entry point | Question |
| --- | --- | --- |
| 8af901c | tests/test_order_book_property.cpp | Which invariants should hold after every operation? |
| a43fe34 | engine/simulation/market_simulator.cpp, step | What advances virtual time? |
| 7241d74 | engine/book/order_book.hpp, SubmitResult | Why does the caller need individual fills? |
| 16d7de3 | engine/execution/execution.cpp, decide and replay_execution | What can the strategy know when it acts? |
| 711a3b0 | engine/experiments/experiment.cpp, compare_policies | Which data is shared across threads? |
| 7af9fd5 | engine/execution/execution.cpp | Who pays maker and taker fees? |
| c1fb3e2 | engine/experiments/tape_io.cpp | How does replay detect a damaged event stream? |
| 78aeb75 | engine/gateway/session.cpp, process | Which connection owns the order? |
| 86b1206 | apps/gateway/main.cpp | What if one read contains half a command? |
| 8418d6c | engine/gateway/journal.cpp | What if a process dies after sync and before its reply? |
| aaca1ad | engine/experiments/experiment.cpp | How does a worker failure reach the caller? |
| 4a709f5 | engine/risk/pretrade.hpp, evaluate | Which decision wins if two limits fail? |
| 5a45e1f | engine/book/order_pool.hpp | What protects a reused slot from a stale cancel? |

For the current checkout follow `apps/experiments/main.cpp` to the CSV files,
then `scripts/report.py` to the report. Read `benchmarks/bench_allocations.cpp`
beside `benchmarks/bench_submit_latency.cpp`. Explain why allocation counting
and timing are separate measurements. See [the cost of cancellation](engineering/LEARNING.md).

## Three separate paths

- **Live CPU path:** TCP → gateway session → optional command journal → book.
- **Offline CPU path:** generate a tape → replay each policy → aggregate trials.
  CUDA would parallelize independent trials. Within a trial, a fill changes
  the next decision. See [the batch plan](engineering/ROADMAP.md).
- **Pre-trade experiment:** normalized frame → software check → decision.
  The [hardware project](../hardware/fpga/README.md) has no live gateway connection.

For each function, explain its inputs, return value, mutable state, failure
case and one alternative design. Then predict a test before running it.
