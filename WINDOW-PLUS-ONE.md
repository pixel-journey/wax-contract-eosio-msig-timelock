# The grace is 259200 seconds. The executable window is 259201.

`executeOp` allows `eta <= now <= expires`. Both ends are inside.

Queue at second `1000` with a delay of `86400`. Eta is `87400`. Expires is eta plus `86400 * 3`, which is `259200` seconds later.

| Now | Result |
| --- | --- |
| `expires` | executes |
| `expires + 1` | refused |

The stored span `expires - eta` is `259200`. The count of seconds that execute is that span plus one, `259201`, because the expiry second itself still runs.

A fee of `1000` bps queues. `1001` does not. The cap is inclusive.

This file does not submit an `eosio.msig` proposal.
