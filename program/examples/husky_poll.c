/* husky-poll - on-chain polls for Thru Betanet. Anyone can create a poll
 * (question + 2-4 options) in a program-derived account; anyone can vote
 * once per wallet (fee-payer pubkey recorded in the poll account).
 * Results are readable straight from account data. Based on the official
 * Thru C SDK counter quickstart pattern, like husky-guestbook. */
#include <stddef.h>
#include <thru-sdk/c/tn_sdk.h>
#include <thru-sdk/c/tn_sdk_syscall.h>
#include "husky_poll.h"

static int valid_text(uchar const *s, uint len, uint max_len) {
    if (len < 1 || len > max_len) return 0;
    for (uint i = 0; i < len; i++) if (s[i] < 0x20 || s[i] > 0x7e) return 0;
    return 1;
}

static void handle_create_poll(uchar const *instruction_data) {
    husky_poll_create_args_t const *args =
        (husky_poll_create_args_t const *)instruction_data;
    ushort account_idx = args->account_index;
    uchar const *proof_data = args->proof_size > 0
        ? instruction_data + sizeof(husky_poll_create_args_t) : NULL;
    uchar const *question = instruction_data +
        sizeof(husky_poll_create_args_t) + args->proof_size;
    if (args->option_count < 2 || args->option_count > HUSKY_POLL_MAX_OPTIONS ||
        !valid_text(question, args->question_len, HUSKY_POLL_MAX_QUESTION_LEN))
        tsdk_revert(HUSKY_POLL_ERR_INVALID_POLL_FIELD);
    uchar const *opt = question + args->question_len;
    for (uint i = 0; i < HUSKY_POLL_MAX_OPTIONS; i++) {
        if (i < args->option_count) {
            if (!valid_text(opt, args->option_lens[i], HUSKY_POLL_MAX_OPTION_LEN))
                tsdk_revert(HUSKY_POLL_ERR_INVALID_POLL_FIELD);
            opt += args->option_lens[i];
        } else if (args->option_lens[i] != 0) {
            tsdk_revert(HUSKY_POLL_ERR_INVALID_POLL_FIELD);
        }
    }
    if (tsys_account_create(account_idx, args->poll_program_seed,
                            proof_data, args->proof_size) != TSDK_SUCCESS)
        tsdk_revert(HUSKY_POLL_ERR_ACCOUNT_CREATE_FAILED);
    if (tsys_set_account_data_writable(account_idx) != TSDK_SUCCESS)
        tsdk_revert(HUSKY_POLL_ERR_ACCOUNT_SET_WRITABLE_FAILED);
    if (tsys_account_resize(account_idx, sizeof(husky_poll_t)) != TSDK_SUCCESS)
        tsdk_revert(HUSKY_POLL_ERR_ACCOUNT_RESIZE_FAILED);
    void *data = tsdk_get_account_data_ptr(account_idx);
    if (data == NULL) tsdk_revert(HUSKY_POLL_ERR_ACCOUNT_DATA_ACCESS_FAILED);
    husky_poll_t *poll = (husky_poll_t *)data;
    memset(poll, 0, sizeof(husky_poll_t));
    poll->account_type = HUSKY_POLL_ACCOUNT_TYPE_POLL_V1;
    memcpy(&poll->creator_pubkey,
           tsdk_txn_get_acct_addrs(tsdk_get_txn()), sizeof(tn_pubkey_t));
    poll->question_len = args->question_len;
    memcpy(poll->question, question, args->question_len);
    poll->option_count = args->option_count;
    opt = question + args->question_len;
    for (uint i = 0; i < args->option_count; i++) {
        poll->options[i].len = args->option_lens[i];
        memcpy(poll->options[i].text, opt, args->option_lens[i]);
        opt += args->option_lens[i];
    }
    tsdk_return(TSDK_SUCCESS);
}

static void handle_vote(uchar const *instruction_data) {
    husky_poll_vote_args_t const *args =
        (husky_poll_vote_args_t const *)instruction_data;
    ushort account_idx = args->account_index;
    void *data = tsdk_get_account_data_ptr(account_idx);
    if (data == NULL) tsdk_revert(HUSKY_POLL_ERR_ACCOUNT_DATA_ACCESS_FAILED);
    tsdk_account_meta_t const *meta = tsdk_get_account_meta(account_idx);
    if (!tsdk_is_account_owned_by_current_program(account_idx) ||
        meta->data_sz != sizeof(husky_poll_t) ||
        ((uchar const *)data)[0] != HUSKY_POLL_ACCOUNT_TYPE_POLL_V1)
        tsdk_revert(HUSKY_POLL_ERR_INVALID_POLL_ACCOUNT);
    husky_poll_t *poll = (husky_poll_t *)data;
    if (args->choice >= poll->option_count)
        tsdk_revert(HUSKY_POLL_ERR_INVALID_CHOICE);
    if (poll->total_votes >= HUSKY_POLL_MAX_VOTERS)
        tsdk_revert(HUSKY_POLL_ERR_POLL_FULL);
    tn_pubkey_t const *voter = tsdk_txn_get_acct_addrs(tsdk_get_txn());
    for (ulong i = 0; i < poll->total_votes; i++) {
        if (memcmp(&poll->voters[i].voter_pubkey, voter, sizeof(tn_pubkey_t)) == 0)
            tsdk_revert(HUSKY_POLL_ERR_ALREADY_VOTED);
    }
    if (tsys_set_account_data_writable(account_idx) != TSDK_SUCCESS)
        tsdk_revert(HUSKY_POLL_ERR_ACCOUNT_SET_WRITABLE_FAILED);
    memcpy(&poll->voters[poll->total_votes].voter_pubkey, voter, sizeof(tn_pubkey_t));
    poll->voters[poll->total_votes].choice = args->choice;
    poll->votes[args->choice]++;
    poll->total_votes++;
    /* Emit the new total so indexers can follow votes. */
    tsys_emit_event((uchar const *)&poll->total_votes, sizeof(ulong));
    tsdk_return(TSDK_SUCCESS);
}

TSDK_ENTRYPOINT_FN void start(void) {
    tsdk_txn_t const *txn = tsdk_get_txn();
    uchar const *instruction_data = tsdk_txn_get_instr_data(txn);
    ulong sz = tsdk_txn_get_instr_data_sz(txn);
    if (sz < sizeof(uint)) tsdk_revert(HUSKY_POLL_ERR_INVALID_INSTRUCTION_DATA_SIZE);
    switch (*(uint const *)instruction_data) {
        case HUSKY_POLL_INSTRUCTION_CREATE_POLL: {
            if (sz < sizeof(husky_poll_create_args_t))
                tsdk_revert(HUSKY_POLL_ERR_INVALID_INSTRUCTION_DATA_SIZE);
            husky_poll_create_args_t const *a =
                (husky_poll_create_args_t const *)instruction_data;
            ulong expected = sizeof(husky_poll_create_args_t) + a->proof_size +
                             a->question_len;
            for (uint i = 0; i < HUSKY_POLL_MAX_OPTIONS; i++)
                expected += a->option_lens[i];
            if (sz != expected)
                tsdk_revert(HUSKY_POLL_ERR_INVALID_INSTRUCTION_DATA_SIZE);
            handle_create_poll(instruction_data);
            break;
        }
        case HUSKY_POLL_INSTRUCTION_VOTE: {
            if (sz != sizeof(husky_poll_vote_args_t))
                tsdk_revert(HUSKY_POLL_ERR_INVALID_INSTRUCTION_DATA_SIZE);
            handle_vote(instruction_data);
            break;
        }
        default:
            tsdk_revert(HUSKY_POLL_ERR_INVALID_INSTRUCTION_TYPE);
    }
    tsdk_revert(HUSKY_POLL_ERR_INVALID_INSTRUCTION_TYPE);
}
