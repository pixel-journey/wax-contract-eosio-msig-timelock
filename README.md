# WAX / Antelope `eosio.msig` Timelock Governance Contract

An educational WAX / Antelope C++17 smart contract demonstrating **two-step timelocked governance** paired with WAX's native `eosio.msig` multisig contract.

- **Status**: Educational example — **not deployed on WAX mainnet and not audited**.
- **Existing WAX primitives first**: Never re-implement multisig signature aggregation inside a custom contract. Use WAX's native `eosio.msig` system contract and gate your contract's admin actions with a multisig-controlled `council` account.

The stored grace is `259200` seconds. Because both ends execute, the inclusive count is `259201`. A fee of `1000` bps queues and `1001` does not. [WINDOW-PLUS-ONE.md](WINDOW-PLUS-ONE.md).

## Verified WAX Mainnet `eosio.msig` Actions

Verified directly against the live `eosio.msig` ABI on WAX mainnet:

| Action | Fields | Role |
| --- | --- | --- |
| `propose` | `proposer, proposal_name, requested, trx` | Submit an unsigned transaction for multisig sign-off |
| `approve` | `proposer, proposal_name, level, proposal_hash` | Record a signer's approval (optionally pinned by `proposal_hash`) |
| `unapprove` | `proposer, proposal_name, level` | Revoke an approval before execution |
| `exec` | `proposer, proposal_name, executer` | Execute once threshold weight is met |
| `cancel` | `proposer, proposal_name, canceler` | Cancel a pending proposal and free RAM |
| `invalidate` | `account` | Invalidate all prior approvals by `account` |

## Two-Step Timelock Lifecycle

1. **Multisig Sign-Off**: Signers run `eosio.msig::propose` -> `approve` -> `exec` targeting `wax_msig_timelock::queueop(op_id, new_fee_bps, rationale_hash)`.
2. **Public Delay Window**: The queued change sits visibly in `queuedops` for at least `min_delay_sec` (1 hour to 14 days). Users can inspect the change or exit; `guardian` or `council` can call `cancelop(op_id)` to veto.
3. **Permissionless Execution**: Once `eta_sec <= now <= expires_sec`, anyone may call `executeop(op_id)` (replacing deprecated deferred transactions) and reclaim the row's RAM.

## Running Tests & Compilation

```bash
npm test
```

CI compiles `contracts/src/wax_msig_timelock.cpp` deterministically with `waxteam/cdt:v5.0.3wax02-v4.1.0`.

## Common Misconceptions

- **"A custom contract should verify M-of-N signer accounts in its own table."** Unnecessary and risky. Antelope's native account permissions + `eosio.msig` already enforce weighted thresholds at the protocol level.
- **"A timelock without an expiry window is harmless."** Stale queued proposals from months ago can be executed unexpectedly later if there is no `expires_sec` grace deadline.

## Read More

- [WAX Developer Docs — Multisig (`eosio.msig`)](https://docs.wax.io/build/dapp-development/smart-contract-quickstart/)
- [Antelope Authorization & Multisig](https://docs.antelope.io/)

MIT — Pixel Journey
