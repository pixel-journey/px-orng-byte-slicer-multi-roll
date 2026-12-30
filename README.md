# Byte slicer — up to 8 uint32 rolls from one checksum

Educational non-overlapping windows + rejection sampling. Pure TypeScript.

| Doc | Role |
| --- | --- |
| [EDUCATION.md](EDUCATION.md) | Windows + isolation |
| [WORKED-EXAMPLES.md](WORKED-EXAMPLES.md) | FULL checksum table |
| [TIPS.md](TIPS.md) | Multi-bet design |
| [SECURITY.md](SECURITY.md) | Gaps |
| [SOURCES.md](SOURCES.md) | Links |

```bash
npm test
```

MIT — Pixel Journey


## C++ Smart Contract (`contracts/src/px_byte_slicer.cpp`)

This repository now includes a compiling Antelope / WAX C++17 contract (`px_byte_slicer`) built deterministically in CI via `waxteam/cdt:v5.0.3wax02-v4.1.0`.

- **Status**: Educational example — not deployed on WAX mainnet and not audited.
- **Root seed from `orng.wax` VRF**: The root seed MUST come from `orng.wax` VRF (`requestrand` -> `receiverand` / `orng.wax::randnotify`). Chained `eosio::sha256` does **not** create new entropy — it only deterministically expands the VRF root seed into additional 32-bit sub-seeds when more than 8 windows (or extra rejection-sampling lanes) are needed.
- **Modulo bias & rejection sampling**: Because `2^32 = 4,294,967,296` is not evenly divisible by most die sizes (e.g. `6` or `20`), taking `candidate % sides` directly makes lower faces slightly more likely. Rejecting `candidate < (2^32 - sides) % sides` discards the uneven remainder so every face has identical probability.

### Read More

- [WAX RNG (`orng.wax`) Tutorial](https://docs.wax.io/build/tutorials/create-wax-rng-smart-contract/rng_sample)
- [Antelope Crypto Intrinsics (`eosio::sha256`)](https://docs.antelope.io/)
