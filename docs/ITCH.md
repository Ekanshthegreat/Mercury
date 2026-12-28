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
