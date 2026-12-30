#include <eosio/action.hpp>
#include <eosio/crypto.hpp>
#include <eosio/eosio.hpp>
#include <array>
#include <string>
#include <tuple>
#include <vector>

using namespace eosio;

/**
 * Educational multi-roll byte slicer with rejection sampling using an orng.wax VRF root seed.
 *
 * Teaches:
 * - Obtaining the root seed strictly from orng.wax VRF (requestrand -> receiverand / randnotify)
 * - Slicing one 32-byte checksum256 into independent non-overlapping 4-byte (uint32_t) windows
 * - Expanding the VRF root seed via chained eosio::sha256 ONLY when more 32-bit windows are needed
 * - Rejection sampling to eliminate modulo bias for arbitrary die sizes (e.g. d6, d20, d100)
 *
 * Educational example — not deployed on mainnet and not audited.
 */
CONTRACT px_byte_slicer : public contract {
public:
    using contract::contract;

    static constexpr name ORNG_CONTRACT = "orng.wax"_n;
    static constexpr uint32_t MAX_ROLLS = 16;
    static constexpr uint32_t MAX_REHASHES = 8;

    struct [[eosio::table]] multi_job {
        uint64_t assoc_id = 0;
        name player;
        uint32_t count = 0;
        uint32_t sides = 6;
        bool resolved = false;
        std::vector<uint32_t> rolls;

        uint64_t primary_key() const { return assoc_id; }
    };

    using jobs_table = multi_index<"multijobs"_n, multi_job>;

    [[eosio::action]]
    void requestrolls(uint64_t assoc_id, const name& player, uint32_t count, uint32_t sides, uint64_t signing_value) {
        require_auth(player);
        check(count >= 1 && count <= MAX_ROLLS, "count must be 1..16");
        check(sides >= 2 && sides <= 1000000U, "sides must be 2..1000000");
        check(signing_value > 0, "signing_value must be non-zero");

        jobs_table jobs(get_self(), get_self().value);
        check(jobs.find(assoc_id) == jobs.end(), "assoc_id already exists");

        jobs.emplace(player, [&](auto& j) {
            j.assoc_id = assoc_id;
            j.player = player;
            j.count = count;
            j.sides = sides;
            j.resolved = false;
        });

        action(
            permission_level{get_self(), "active"_n},
            ORNG_CONTRACT,
            "requestrand"_n,
            std::make_tuple(assoc_id, signing_value, get_self())
        ).send();
    }

    [[eosio::action]]
    void receiverand(uint64_t assoc_id, const checksum256& random_value) {
        require_auth(ORNG_CONTRACT);
        resolve(assoc_id, random_value);
    }

    [[eosio::on_notify("orng.wax::randnotify")]]
    void on_randnotify(const name& dapp, uint64_t assoc_id, const checksum256& random_value) {
        check(get_first_receiver() == ORNG_CONTRACT, "unexpected oracle contract");
        if (dapp != get_self()) return;
        resolve(assoc_id, random_value);
    }

    [[eosio::action]]
    void clearjob(uint64_t assoc_id) {
        jobs_table jobs(get_self(), get_self().value);
        auto it = jobs.find(assoc_id);
        check(it != jobs.end() && it->resolved, "resolved job not found");
        check(has_auth(it->player) || has_auth(get_self()), "missing authority");
        jobs.erase(it);
    }

private:
    static uint32_t read_le32(const std::array<uint8_t, 32>& b, size_t off) {
        return static_cast<uint32_t>(b[off]) |
               (static_cast<uint32_t>(b[off + 1]) << 8) |
               (static_cast<uint32_t>(b[off + 2]) << 16) |
               (static_cast<uint32_t>(b[off + 3]) << 24);
    }

    void resolve(uint64_t assoc_id, const checksum256& vrf_root) {
        jobs_table jobs(get_self(), get_self().value);
        auto it = jobs.find(assoc_id);
        check(it != jobs.end() && !it->resolved, "unresolved job not found");

        const uint32_t sides = it->sides;
        // Rejection threshold: values < threshold are rejected so remaining space is an exact multiple of sides.
        const uint32_t threshold = (UINT32_MAX - sides + 1U) % sides;

        std::vector<uint32_t> out;
        out.reserve(it->count);

        checksum256 block = vrf_root;
        uint32_t rehashes = 0;
        size_t offset = 0;

        while (out.size() < it->count) {
            if (offset >= 32) {
                check(rehashes < MAX_REHASHES, "rehash cap exceeded");
                const auto prev = block.extract_as_byte_array();
                block = sha256(reinterpret_cast<const char*>(prev.data()), 32);
                ++rehashes;
                offset = 0;
            }
            const auto bytes = block.extract_as_byte_array();
            const uint32_t candidate = read_le32(bytes, offset);
            offset += 4;
            if (candidate >= threshold) {
                out.push_back((candidate % sides) + 1U); // 1-indexed die roll
            }
        }

        jobs.modify(it, same_payer, [&](auto& j) {
            j.resolved = true;
            j.rolls = out;
        });
    }
};
