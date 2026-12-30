#include <eosio/crypto.hpp>
#include <eosio/eosio.hpp>
#include <eosio/singleton.hpp>
#include <eosio/system.hpp>
#include <string>

using namespace eosio;

/**
 * Educational Timelocked Governance Contract designed for WAX eosio.msig flows.
 *
 * Verified real eosio.msig actions on WAX mainnet:
 *   - eosio.msig::propose(proposer, proposal_name, requested, trx)
 *   - eosio.msig::approve(proposer, proposal_name, level, proposal_hash)
 *   - eosio.msig::unapprove(proposer, proposal_name, level)
 *   - eosio.msig::cancel(proposer, proposal_name, canceler)
 *   - eosio.msig::exec(proposer, proposal_name, executer)
 *   - eosio.msig::invalidate(account)
 *
 * Teaches:
 * - Two-step governance: an eosio.msig-controlled council account calls queueop() via
 *   eosio.msig::propose -> approve -> exec, starting a public timelock delay (min_delay_sec)
 * - Public grace/expiry window so users can inspect or exit before executeop() runs
 * - Emergency guardian cancelop() path to abort a queued operation before execution
 * - Permissionless executeop() once eta_sec is reached (deferred-transaction alternative)
 * - RAM hygiene: erasing executed or canceled operations
 *
 * Educational example — not deployed on mainnet and not audited.
 */
CONTRACT wax_msig_timelock : public contract {
public:
    using contract::contract;

    static constexpr uint32_t MIN_DELAY_FLOOR = 3600;       // 1 hour
    static constexpr uint32_t MAX_DELAY_CAP = 86400 * 14;   // 14 days
    static constexpr uint32_t GRACE_PERIOD = 86400 * 3;     // 3 days after ETA

    struct [[eosio::table]] gov_config {
        name council;         // Account whose active permission is controlled by multisig signers via eosio.msig
        name guardian;        // Separate emergency canceler account
        uint32_t min_delay_sec = 86400; // 24 hours
        uint64_t fee_bps = 100;         // Example governed parameter
    };

    struct [[eosio::table]] queued_op {
        uint64_t op_id = 0;
        uint64_t new_fee_bps = 0;
        checksum256 rationale_hash{};
        uint32_t queued_at = 0;
        uint32_t eta_sec = 0;
        uint32_t expires_sec = 0;

        uint64_t primary_key() const { return op_id; }
    };

    using config_singleton = singleton<"govcfg"_n, gov_config>;
    using ops_table = multi_index<"queuedops"_n, queued_op>;

    [[eosio::action]]
    void init(const name& council, const name& guardian, uint32_t min_delay_sec, uint64_t initial_fee_bps) {
        require_auth(get_self());
        check(is_account(council), "council account does not exist");
        check(is_account(guardian), "guardian account does not exist");
        check(council != guardian, "council and guardian must differ");
        check(min_delay_sec >= MIN_DELAY_FLOOR && min_delay_sec <= MAX_DELAY_CAP, "min_delay_sec out of bounds");
        check(initial_fee_bps <= 1000ULL, "initial_fee_bps exceeds 10% cap");

        config_singleton cs(get_self(), get_self().value);
        check(!cs.exists(), "already initialized");

        gov_config cfg{};
        cfg.council = council;
        cfg.guardian = guardian;
        cfg.min_delay_sec = min_delay_sec;
        cfg.fee_bps = initial_fee_bps;
        cs.set(cfg, get_self());
    }

    // Step 1: Council queues a parameter change (typically invoked via eosio.msig::exec after propose + approve).
    [[eosio::action]]
    void queueop(uint64_t op_id, uint64_t new_fee_bps, const checksum256& rationale_hash) {
        config_singleton cs(get_self(), get_self().value);
        check(cs.exists(), "not initialized");
        const auto cfg = cs.get();
        require_auth(cfg.council);
        check(new_fee_bps <= 1000ULL, "new_fee_bps exceeds 10% cap");

        ops_table ops(get_self(), get_self().value);
        check(ops.find(op_id) == ops.end(), "op_id already queued");

        const uint32_t now = current_time_point().sec_since_epoch();
        const uint32_t eta = now + cfg.min_delay_sec;
        ops.emplace(cfg.council, [&](auto& o) {
            o.op_id = op_id;
            o.new_fee_bps = new_fee_bps;
            o.rationale_hash = rationale_hash;
            o.queued_at = now;
            o.eta_sec = eta;
            o.expires_sec = eta + GRACE_PERIOD;
        });
    }

    // Emergency veto: either council (via eosio.msig) or guardian can cancel before execution.
    [[eosio::action]]
    void cancelop(uint64_t op_id) {
        config_singleton cs(get_self(), get_self().value);
        check(cs.exists(), "not initialized");
        const auto cfg = cs.get();
        check(has_auth(cfg.council) || has_auth(cfg.guardian), "requires council or guardian authority");

        ops_table ops(get_self(), get_self().value);
        auto it = ops.find(op_id);
        check(it != ops.end(), "queued op not found");
        ops.erase(it); // RAM hygiene
    }

    // Step 2 (permissionless once ETA passes, deferred-tx alternative): executes the queued parameter update.
    [[eosio::action]]
    void executeop(uint64_t op_id) {
        config_singleton cs(get_self(), get_self().value);
        check(cs.exists(), "not initialized");
        auto cfg = cs.get();

        ops_table ops(get_self(), get_self().value);
        auto it = ops.find(op_id);
        check(it != ops.end(), "queued op not found");

        const uint32_t now = current_time_point().sec_since_epoch();
        check(now >= it->eta_sec, "timelock delay not elapsed");
        check(now <= it->expires_sec, "queued op expired; cancel and re-propose");

        cfg.fee_bps = it->new_fee_bps;
        cs.set(cfg, get_self());
        ops.erase(it); // RAM hygiene
    }
};
