# Reading an order update

[decode](../engine/feed/itch.hpp) takes one TotalView-ITCH 5.0 payload,
starting with its message type. Strip transport headers and any length prefix
before calling it. The returned value owns its fields.

| Type | Bytes | Update |
| --- | ---: | --- |
| A | 36 | Add without attribution |
| F | 40 | Add with four-byte participant ID |
| X | 23 | Cancel a quantity |
| D | 19 | Remove the remaining order |
| E | 31 | Execution at the displayed price |
| C | 36 | Execution with explicit price and print flag |
| U | 35 | Replace the reference, size and price |

The decoder preserves the eight stock bytes, nanoseconds since midnight
and the integer price in ten-thousandths of a dollar. It checks size and
the side and print flags. Non-printable executions still reduce resting size. Other types return Unsupported. A consumer reconstructing depth
must account for unsupported messages and sequence gaps before trusting
the book. Feed executions describe past trades and must never be submitted
as new orders to the matching engine.

[Wire specification, sections 4.3–4.4](https://www.nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/NQTVITCHSpecification_5.0.pdf)
· [Synthetic byte fixtures](../tests/test_itch.cpp)

For recordings with two-byte big-endian lengths, pass a span to `decode_next`.
It advances past a complete record even if decoding returns an error.
An empty optional leaves the span unchanged. Keep those bytes for the next
read, or report truncation if the file ends with bytes left over.

## Check a sell limit against StrataDB snapshots

This example takes a separate TSV input, independent of the ITCH decoder.
With the two repositories checked out side by side, run from Mercury:

```sh
cmake -S . -B build
cmake --build build --target mercury_quote_replay
python3 scripts/check_quote_replay.py build/mercury_quote_replay ../StrataDB
build/mercury_quote_replay 43 < ../StrataDB/bids.tsv
```

The last command uses the [quote export](https://github.com/Ekanshthegreat/StrataDB/tree/snapshot-bounds/examples/quotes).
Each row starts a fresh book with one unit at the visible bid. A one-unit
immediate-or-cancel sell at 43 ticks matches bids of 43 and 44, skips 42,
and reports a missing bid separately. The fixture has no depth, queue
position or latency data. This checks price eligibility only.

For a batch, `visit_records(buffer, callback)` calls `callback(offset, result)`
for each complete frame, including errors. The offset points to the length
prefix. Copy the returned suffix before reusing the buffer. The result
reference is valid only during the call.

For a reusable socket buffer, keep one [RecordStream](../engine/feed/itch_stream.hpp)
per connection. Call `stream.push(chunk, callback)` with new bytes only.
Offsets count from the start of the stream. Only split frames need copying
(at most a two-byte prefix and 65,535 payload bytes). At EOF, a nonzero
`pending_bytes()` means a truncated frame starts at `next_offset()`.
