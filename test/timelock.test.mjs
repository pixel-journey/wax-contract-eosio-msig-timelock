import test from "node:test";
import assert from "node:assert/strict";
import { EOSIO_MSIG_ACTIONS, buildMsigProposeAction, queueOp, cancelOp, executeOp } from "../src/timelock.mjs";

test("verified eosio.msig action set matches WAX mainnet ABI", () => {
  assert.deepEqual(EOSIO_MSIG_ACTIONS, ["propose", "approve", "unapprove", "cancel", "exec", "invalidate"]);
  const act = buildMsigProposeAction({
    proposer: "alice.wax",
    proposalName: "setfee1",
    requested: [{ actor: "alice.wax", permission: "active" }, { actor: "bob.wax", permission: "active" }],
    trx: { actions: [] },
  });
  assert.equal(act.account, "eosio.msig");
  assert.equal(act.name, "propose");
});

test("timelock enforces delay, allows permissionless execution at ETA, and supports guardian veto", () => {
  const state = { council: "council.wax", guardian: "guard.wax", minDelaySec: 86400, feeBps: 100, ops: new Map() };
  queueOp(state, { opId: 1, caller: "council.wax", newFeeBps: 250, nowSec: 1000 });
  assert.throws(() => executeOp(state, { opId: 1, nowSec: 1000 + 86399 }), /timelock delay not elapsed/);

  executeOp(state, { opId: 1, nowSec: 1000 + 86400 });
  assert.equal(state.feeBps, 250);
  assert.equal(state.ops.size, 0);

  queueOp(state, { opId: 2, caller: "council.wax", newFeeBps: 900, nowSec: 2000 });
  assert.throws(() => cancelOp(state, { opId: 2, caller: "stranger" }), /unauthorized cancel/);
  cancelOp(state, { opId: 2, caller: "guard.wax" });
  assert.equal(state.ops.size, 0);
});
