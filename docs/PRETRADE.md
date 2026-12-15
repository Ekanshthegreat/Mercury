# Normalized pre-trade reference

`engine/risk/pretrade.hpp` is a stateless C++ oracle for the proposed RTL risk
filter. It is not connected to the gateway, an exchange protocol or an FPGA.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 1 | Version, exactly 1 |
| 1 | 1 | Opcode, exactly 1 (limit order) |
| 2 | 1 | Side, 0 buy / 1 sell |
| 3 | 1 | Reserved, zero |
| 4 | 8 | Nonzero order ID, unsigned big-endian |
| 12 | 8 | Positive integer tick price, unsigned big-endian |
| 20 | 8 | Positive quantity, unsigned big-endian |

Frames are exactly 28 bytes. The configured price/quantity maxima fit the
engine's signed 64-bit types. Notional is tick-price times quantity, not a
currency value. `price > max_notional / quantity` rejects excess notional
without overflowing a multiplication. Quantity is checked before division.

`Decision` numeric codes and rejection order are part of this experimental
contract: limits, length, version, opcode, side, reserved, ID, price, quantity,
notional. One immutable limit snapshot applies to each evaluation.

Tests include a literal network-order frame, invalid fields, rejection priority,
near-int64-max products and 10,000 price/quantity combinations checked against
direct arithmetic in a safe small domain. No timing result follows from them.

Next: a shared golden-vector export, then a SystemVerilog ready/valid pipeline
and Verilator equivalence tests including stalls, reset and configuration
changes. Position/exposure reservation and persistent session sequencing remain
separate responsibilities. No hardware tool/runtime was installed in this step.
