export const EOSIO_MSIG_ACTIONS = Object.freeze([
  "propose",
  "approve",
  "unapprove",
  "cancel",
  "exec",
  "invalidate",
]);

export const GRACE_PERIOD = 86400 * 3;

export function buildMsigProposeAction({ proposer, proposalName, requested, trx }) {
  if (!requested?.length) throw new Error("requested signers required");
  return {
    account: "eosio.msig",
    name: "propose",
    data: { proposer, proposal_name: proposalName, requested, trx },
  };
}

export function queueOp(state, { opId, caller, newFeeBps, nowSec }) {
  if (caller !== state.council) throw new Error("requires council authority");
  if (newFeeBps < 0 || newFeeBps > 1000) throw new Error("fee_bps exceeds cap");
  if (state.ops.has(opId)) throw new Error("op_id already queued");
  const etaSec = nowSec + state.minDelaySec;
  state.ops.set(opId, { opId, newFeeBps, queuedAt: nowSec, etaSec, expiresSec: etaSec + GRACE_PERIOD });
}

export function cancelOp(state, { opId, caller }) {
  if (caller !== state.council && caller !== state.guardian) throw new Error("unauthorized cancel");
  if (!state.ops.has(opId)) throw new Error("op not found");
  state.ops.delete(opId);
}

export function executeOp(state, { opId, nowSec }) {
  const op = state.ops.get(opId);
  if (!op) throw new Error("op not found");
  if (nowSec < op.etaSec) throw new Error("timelock delay not elapsed");
  if (nowSec > op.expiresSec) throw new Error("queued op expired");
  state.feeBps = op.newFeeBps;
  state.ops.delete(opId);
}
