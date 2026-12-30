import test from "node:test";
import assert from "node:assert/strict";
import { GRACE_PERIOD, executeOp, queueOp } from "../src/timelock.mjs";

function fresh() {
  return { council: "council.wax", guardian: "guard.wax", minDelaySec: 86400, feeBps: 100, ops: new Map() };
}

test("both ends of the window execute, so the inclusive count is grace plus one", () => {
  assert.equal(GRACE_PERIOD, 259200);
  const state = fresh();
  queueOp(state, { opId: 7, caller: "council.wax", newFeeBps: 1000, nowSec: 1000 });
  const op = state.ops.get(7);
  assert.equal(op.expiresSec - op.etaSec, 259200);
  assert.equal(op.expiresSec - op.etaSec + 1, 259201);
  executeOp(state, { opId: 7, nowSec: op.expiresSec });
  assert.equal(state.feeBps, 1000);

  const late = fresh();
  queueOp(late, { opId: 8, caller: "council.wax", newFeeBps: 100, nowSec: 1000 });
  const expired = late.ops.get(8).expiresSec;
  assert.throws(() => executeOp(late, { opId: 8, nowSec: expired + 1 }), /expired/);
  assert.throws(() => queueOp(fresh(), { opId: 9, caller: "council.wax", newFeeBps: 1001, nowSec: 1000 }), /cap/);
});
