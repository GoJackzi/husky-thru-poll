// Headless live check: same gRPC-web code path as the web page.
import { getHeight, getAccount, decodePoll, buildVoteInstructionHex } from "../web/thru.js";

const POLL = "tarO2q-PhQJ2FRmpATWwE6_MclUmt-c2eieKb2ZsOwLNO6";
const HUSKY = "tagxZM0C0t4Ta4wr3H7bUM11FU7VUi2CBlltWm2uRxJ17U";

console.log("height:", await getHeight());
const acct = await getAccount(POLL);
console.log("poll slot:", acct.slot, "data bytes:", acct.data.length);
const poll = decodePoll(acct.data);
console.log("poll:", JSON.stringify(poll, null, 2));
if (!poll) throw new Error("poll decode failed");
if (poll.creator !== HUSKY) throw new Error("creator mismatch");
if (poll.totalVotes < 1) throw new Error("expected at least husky vote");
if (!poll.voters.some((v) => v.address === HUSKY)) throw new Error("husky voter missing");
const sum = poll.options.reduce((s, o) => s + o.votes, 0);
if (sum !== poll.totalVotes) throw new Error(`votes sum ${sum} != total ${poll.totalVotes}`);
// Husky voted choice 2 on-chain; builder must reproduce that exact hex.
const hex = buildVoteInstructionHex(2);
console.log("vote instr (choice 2):", hex);
if (hex !== "01000000020002") throw new Error("vote instruction hex mismatch");
console.log("verify-live OK");
