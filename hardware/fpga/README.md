# Mercury pre-trade filter

The first milestone is a simulation in which your hardware and the C++ reference
agree on whether to admit a single limit order. A rejection must also give
the same reason. No board or exchange connection is needed to start.

**Current state:** only the C++ reference exists. It is separate from the TCP
gateway. No order passes through this filter in the running engine.

## First hour together

1. Read [the wire format](../../docs/PRETRADE.md), then find `golden()` in
   [the tests](../../tests/test_pretrade.cpp). Decode the bytes on paper.
2. Predict the four answers below before opening
   [evaluate()](../../engine/risk/pretrade.hpp). Trace its checks in order.
3. From the repository root, run the existing software tests.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target test_pretrade
ctest --test-dir build -R '^test_pretrade$' --output-on-failure
```

Use the test limits. Prices range from 50 through 200 ticks, quantity from
1 through 100, and price times quantity cannot exceed 5,000 tick-shares.
All other fields are valid unless specified.

| Price | Quantity | Expected result | Why |
|---:|---:|---|---|
| 100 | 50 | Accept (0) | Exactly at the notional limit |
| 100 | 51 | Notional (10) | Both fields pass separately, but the product is 5,100 |
| 201 | 101 | Price (8) | Price wins over quantity when both fail |
| 100 | 50 | OrderId (7) | Change the ID to zero |

A tick is a price increment. The product is in tick-shares, not dollars.
Ten acceptable orders can still create excessive exposure in aggregate.
This filter has no account balances, outstanding positions or market view.

## Interface to agree on before writing code

```text
normalized order + limits ──┬── C++ evaluate() ──── expected decision
                            └── proposed FPGA ──── observed decision
```

The input is already normalized. TCP parsing, exchange protocols, matching
and position accounting are outside this exercise. The 28 bytes are in
network order. A C++ struct's memory layout is not the wire format.

Write down these decisions together and keep them with your first change.

- Which bits carry the first byte? How does a fixed-width interface handle
  incorrect lengths? If framing rejects them upstream, test that boundary separately.
- When is an input accepted? When is an output consumed? What happens to an
  unconsumed result if the receiver stalls?
- Which limits apply if configuration changes while an order is in flight?
  The reference uses one consistent set per order.
- Does reset flush pending work or drain it? How will the test identify
  missing, repeated or reordered decisions? IDs alone can repeat.
- How will you detect an excessive product without first losing high bits?
  Explain why the software checks quantity before dividing.

## Suggested split

One person owns the SystemVerilog module in `rtl/`. The other owns independent
test inputs and result comparison in `sim/`. Create those directories when
there is code to put in them. Review each other's assumptions, then swap roles
for the first failing case. Keep generated waveforms and build files local.

## Evidence for the first review

- Reproducible simulator command and tool versions. Keep CPU-only builds working.
- Compare exact decision codes for boundaries, multiple simultaneous errors,
  very large operands and back-to-back requests. Save a failing input and seed.
- Show a trace with a stalled receiver, a reset and a limits change. Account
  for every accepted input according to your reset contract.
- Report unloaded latency in cycles separately from sustained orders per cycle.
  Three cycles is an experiment goal. A clock frequency needs timing evidence
  for a named device. Simulation alone gives no measured board latency.

Only propose gateway integration after agreeing what an unavailable filter
means for order acceptance, retries and journal replay.
