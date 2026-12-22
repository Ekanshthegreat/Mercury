# Reading an order update

[decode](../engine/feed/itch.hpp) takes one TotalView-ITCH 5.0 payload,
starting with its message type. Strip transport headers and any length prefix
before calling it. The returned value owns its fields.

| Type | Bytes | Update |
| --- | ---: | --- |
| A | 36 | Add without attribution |
| X | 23 | Cancel a quantity |
| D | 19 | Remove the remaining order |
| E | 31 | Execution at the displayed price |
| U | 35 | Replace the reference, size and price |

The decoder preserves the eight stock bytes, nanoseconds since midnight
and the integer price in ten-thousandths of a dollar. It checks size and
add side. Other types return Unsupported. A consumer reconstructing depth
must account for unsupported messages and sequence gaps before trusting
the book. Feed executions describe past trades and must never be submitted
as new orders to the matching engine.

[Wire specification, sections 4.3–4.4](https://www.nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/NQTVITCHSpecification_5.0.pdf)
· [Synthetic byte fixtures](../tests/test_itch.cpp)
