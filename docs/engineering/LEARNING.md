# Mercury: learning the core

Read this alongside the source. It records implemented concepts and the current
increment; the longer backlog is in [the audit](AUDIT.md).

## The book's three data structures

An order book must answer three different questions. A `std::map` finds the best
price and keeps levels sorted. Each level's `std::list<Order>` keeps equal-price
orders in arrival order. An `unordered_map<OrderId, OrderLocator>` finds a
specific list node for cancellation. The list owns its nodes; it is not an
intrusive list despite the older header wording.

Let L be occupied prices and K matched resting orders. Inserting/finding a
price costs O(log L). ID lookup is average O(1), worst-case O(N). Cancel also
looks up its level, so the whole operation is O(log L) on average, not O(1).
Matching visits price levels and passive orders until quantity or crossing ends;
it also emits K trade structs. Container nodes and the trade vector allocate.

A flat vector could improve locality but make arbitrary erasure expensive. A
pool plus intrusive links could avoid node allocation but introduces capacity,
handle validity and lifetime rules. Measure a defined workload before choosing.

**Exercise:** draw both levels and the ID index for two sells at 101 and one
at 102. Cancel the second 101 order, then buy across both prices. Which pointers
or iterators become invalid after each step?

## Integer prices are necessary, not sufficient

Prices are integer ticks, quantities signed 64-bit shares. This removes floating
rounding from price comparisons, but arithmetic can still overflow. Signed C++
overflow is undefined behavior. `a + b` followed by a bounds test is too late;
for nonnegative quantities, compare `b > max - a` before adding.

The intended invariant for this increment is that each entire side fits in
`Quantity`. That bounds individual levels and any partial depth sum as well.
Maintained side totals make admission and total-volume queries O(1), but every
match, cancel and reduction must update them. Independent invariant checks must
recompute totals from orders to detect bookkeeping drift.

Admission has to consider the **unfilled remainder**, not blindly reject every
large incoming order. An immediately executable IOC/FOK cannot increase resting
quantity. A GTC may partially match before resting; if its remainder exceeds
capacity, reject before executing any trades. This is Mercury's representability
policy, not an assertion about a particular venue's risk rules.

**Interview question:** why is a smaller per-order quantity limit insufficient
to bound total liquidity if the number of orders is unlimited?

## Ownership, moves and a single writer

The ID index stores list iterators. Copying containers would leave the copied
index pointing at another book, so copying is disabled. Moving must preserve
node ownership and keep cached totals consistent. Once extra scalar totals are
introduced, default moves leave scalar values in the moved-from object. A swap
with an empty book can transfer all state and make the source reusable.

A single writer avoids locking around matching. The experiment workers instead
own independent books. Their atomic run counter only allocates unique indices;
relaxed ordering does not publish order-book state. Disjoint result slots and
thread joins provide the completion boundary. That is not a lock-free matching
engine.

**Exercise:** explain why adding a second thread calling `cancel` on the same
book is unsafe even if the ID counter is atomic.

## Persistence and timing boundaries

The gateway writes and fsyncs a command before applying it. A response lost
after execution is still uncertain to the client. A same-connection retry cache
helps only within that session; it does not create an exactly-once reconnect
protocol. The WAL replays commands and cancels orphaned sessions on restart.

The in-process benchmark excludes TCP and fsync. TCP round trips include Python,
framing, OS scheduling and book work. Durable requests additionally wait for
storage. Never substitute one number for another. Clock granularity and warmup
matter when observations are tens of nanoseconds; a small changed percentile
can be noise rather than an optimization.

Next reading: `order_book.cpp`, its unit/reference tests, `session.cpp`, then
`journal.cpp`. Before memory pools or ring buffers, explain their capacity,
ownership, failure and measurement contracts.

## Exception safety: insertion is a small transaction

Resting an order touches a price map, a FIFO list and an ID index. Each can
allocate. Updating a volume total first is unsafe: a later `bad_alloc` can leave
volume without an order, or an order without an index entry.

`rest()` now creates the level, appends its order, then inserts the index entry.
If the index fails, it removes the appended order. If this call created a level,
any insertion failure removes that now-empty level too. Only after all allocating
operations succeed are side/level totals increased. Cleanup uses iterator erase
and list pop, which need no fresh allocation for these value types.

The separate allocation test executable replaces ordinary global `new` only in
that binary. It fails allocation 0, then 1, and so on until insertion succeeds;
it checks the real book after each exception and tries another insertion.
The engine's production allocator is untouched. This verifies insertion rollback,
not a whole aggressive submission: matching may already have changed resting
orders before a later result-vector or remainder allocation fails.

**Exercise:** if three passive orders have already traded before storing the
fourth trade throws, what would you need to promise atomic submission? Compare
preallocation with an undo log, including their capacity and latency costs.

## Measuring matching rather than only insertion

A submit/cancel loop misses the work of consuming an opposite-side FIFO and
creating trade results. The mixed benchmark introduces known partial fills while
returning the book to the same baseline after each cycle. That controls book
growth, but also limits realism: only one passive order is consumed per match.

The command tape is a contiguous vector prepared before timing, removing random
input generation from each sample. Sample storage is reserved in advance and
CSV output happens afterward. The returned trade vector still allocates as part
of matching; excluding it would hide a real engine cost. Every raw sample is
saved so the Python collector can recompute tails. At nanosecond scales the
clock itself matters; these quantized results do not justify a speedup claim.

## Counting allocations before introducing a pool

The allocation probe enables a thread-local counter only during one operation.
Fixture construction and stream formatting happen outside it, so they cannot
be mistaken for engine allocations. It intercepts ordinary C++ new/new[]; aligned
new and direct malloc remain outside its scope. The ten-level sweep allocates
while growing its trade-result vector. Replacing resting-order nodes alone would
therefore not establish allocation-free matching. Requested bytes also do not
equal retained memory, RSS or elapsed time.

## Software oracle before RTL

A normalized frame has fixed byte offsets and explicit byte order; C++ struct
layout would introduce host padding and endianness. The oracle specifies reject
priority as well as acceptance, so software and hardware agree when several
fields are invalid. Integer multiplication can wrap before a limit comparison;
checking division after rejecting zero quantity avoids that overflow. A stateless
quantity/notional filter does not reserve positions or replace session controls.
