# husky-poll 🐺

An on-chain poll service on the [Thru](https://thru.org) Betanet: a C program
anyone can create polls with (question + 2–4 options), one vote per wallet
enforced on-chain, plus a dependency-free static web page (dark glass card, gradient glow,
animated result bars, phone-first) that reads live results straight from
the poll account.

**Live frontend: https://gojackzi.github.io/husky-thru-poll/**

## Deployed on Betanet

- Program: `tabkb7NSiCnUactTjnveUtGGeEBz79NhnYlPm1gtlckM90`
  ([explorer](https://scan.thru.org/address/tabkb7NSiCnUactTjnveUtGGeEBz79NhnYlPm1gtlckM90?network=betanet))
- ABI account: `tafrFPEbZawBRzfolTWBCrrr4ln8UvIZnKQbXkxOOwnnA6` (revision 0)
- First poll: `tarO2q-PhQJ2FRmpATWwE6_MclUmt-c2eieKb2ZsOwLNO6`
  ([explorer](https://scan.thru.org/address/tarO2q-PhQJ2FRmpATWwE6_MclUmt-c2eieKb2ZsOwLNO6?network=betanet))
  — "What should husky build next on Thru Betanet?"
- Creator / first voter: `tagxZM0C0t4Ta4wr3H7bUM11FU7VUi2CBlltWm2uRxJ17U`

Deploy tx: `tsle_rgXJf-ASCxjs4E2TEq18F2tbEq2t4mHCrO1sx6FY0_0EfIHTTbCjQlmO6h1f2tm-LlOl255-xvviGfTugBSHU`
· Poll create tx: `ts5e7rx5-r6bWiBm6kqAArgJ6z0g-VEntMY8D-l30NITa3SpPoi-lnzZLM4gLU1I4mzJARhdD-URDpOPExWO64DCLj`
· First vote tx: `tstGIBmqCzKp3M-w34VNCugs-9piWAYpOx1OtaFchxxzzDMTHVEK67graKdr8gPN2MhoRbjOU_MmeR12KdmbFKDyG5`

## Vote

**In the browser:** open the live frontend, tap **Connect wallet** (a popup
opens right there), pick an option, tap **Vote**, and approve in Thru's
wallet window. Signing uses the official `@thru/wallet@0.5.6` BrowserSDK,
loaded as a single bundled file (`esm.sh/@thru/wallet@0.5.6?bundle`) and
preloaded on page open, with Thru's hosted wallet iframe
(`https://app.tid.sh/embedded`). The browser wallet creates its own passkey
account, separate from any CLI wallet. This page never sees keys or
passkeys, has no backend, and stores nothing.

**Via CLI:** you need the [Thru CLI](https://thru.org/docs) and a Betanet
key funded with test THRU from the
[Developers faucet](https://dev.thru.org/faucet). The web page also
generates this command for the option you pick; by hand (choice 2 =
"Social apps"):

```bash
# instruction = 01000000 0200 <choice:u8>
thru txn execute --fee 0 --compute-units 1000000 --state-units 1000 --memory-units 1000 \
  --fee-payer <your-key> \
  --readwrite-accounts tarO2q-PhQJ2FRmpATWwE6_MclUmt-c2eieKb2ZsOwLNO6 \
  tabkb7NSiCnUactTjnveUtGGeEBz79NhnYlPm1gtlckM90 01000000020002
```

Note: `txn execute` needs explicit resource units — the 0 defaults fail in
the VM. Your fee-payer pubkey is recorded on-chain as the voter; voting
twice from the same wallet reverts (`ALREADY_VOTED`, 0x2209).

## Program

| Type | Name | Args |
| --- | --- | --- |
| 0 | create_poll | `account_index: u16`, `seed: [u8; 32]`, `proof_size: u32`, `question_len: u8`, `option_count: u8`, `option_lens: [u8; 4]`, then proof, question and option bytes |
| 1 | vote | `account_index: u16`, `choice: u8` |

Limits: question ≤ 96 bytes, each option ≤ 32 bytes, 2–4 options, up to 64
voters per poll, printable ASCII only (validated on-chain).

Poll account (2415 bytes): `account_type` (1), `creator_pubkey` (32),
`question_len` + `question` (96), `option_count`, 4 × (`len` + 32-byte
option), 4 × `votes` (u64), `total_votes` (u64), then 64 voter records
(pubkey + choice) that enforce one vote per wallet. Each vote emits an
event with the new `total_votes` (u64 LE). Full layout in
`program/poll.abi.yaml` and `program/examples/husky_poll.h`.

### Build

Prerequisites: Thru CLI, C SDK at `~/.thru/sdk/c/`, toolchain at
`~/.thru/sdk/toolchain/`.

```bash
thru dev toolchain install
thru dev sdk install c
cd program
thru abi analyze --files poll.abi.yaml   # validate the ABI
make -j                                  # -> build/thruvm/bin/husky_poll_c.bin
```

### Deploy your own

```bash
cd program
thru program create <your-seed> ./build/thruvm/bin/husky_poll_c.bin \
  --abi poll.abi.yaml --fee-payer <your-key>

thru program derive-address <program> <poll-seed>
thru txn make-state-proof creating <poll-account>
# create instruction = 00000000 0200 <seed-hex-32> <proof-size-le-u32>
#   <question-len:u8> <option-count:u8> <option-lens:u8x4>
#   <proof-hex> <question bytes> <option bytes...>
```

## Web app

`web/` is a static site — no build step, no dependencies, hosted on GitHub
Pages from `docs/` (a copy of `web/`; GitHub Actions is unavailable on
this account due to a billing lock, so the Pages workflow in
`.github/workflows/pages.yml` is kept for later — keep `docs/` in sync
with `web/` when editing). Serve it anywhere:

```bash
cd web && python3 -m http.server 8000   # then open http://localhost:8000
```

It reads Betanet directly from the browser over gRPC-web+proto (Connect
JSON returns 415 on the public RPC), hand-encoding the two
`thru.services.v1.QueryService` calls it needs — `GetHeight` and
`GetAccount` — in `web/thru.js`. Thru addresses are `ta` +
base64url(pubkey ‖ checksum), checksum = sum of pubkey bytes mod 256.

Verify the live reads headlessly (same code path as the page):

```bash
node tools/verify-live.mjs
```

## Layout

```
program/   C program (examples/husky_poll.c/.h), ABI yaml, makefiles
web/       index.html + styles.css + thru.js (gRPC-web read client) + wallet.js (@thru/wallet signing)
tools/     verify-live.mjs headless live-data check
```

Based on the official Thru C SDK counter quickstart. Betanet is a test
network — tokens have no value.

## License

MIT — see [LICENSE](LICENSE).
