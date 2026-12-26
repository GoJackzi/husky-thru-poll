#ifndef HUSKY_POLL_H
#define HUSKY_POLL_H
#include <thru-sdk/c/tn_sdk.h>

#define HUSKY_POLL_ERR_INVALID_INSTRUCTION_DATA_SIZE (0x2200UL)
#define HUSKY_POLL_ERR_INVALID_INSTRUCTION_TYPE      (0x2201UL)
#define HUSKY_POLL_ERR_ACCOUNT_CREATE_FAILED         (0x2202UL)
#define HUSKY_POLL_ERR_ACCOUNT_SET_WRITABLE_FAILED   (0x2203UL)
#define HUSKY_POLL_ERR_ACCOUNT_RESIZE_FAILED         (0x2204UL)
#define HUSKY_POLL_ERR_ACCOUNT_DATA_ACCESS_FAILED    (0x2205UL)
#define HUSKY_POLL_ERR_INVALID_POLL_ACCOUNT          (0x2206UL)
#define HUSKY_POLL_ERR_INVALID_POLL_FIELD            (0x2207UL)
#define HUSKY_POLL_ERR_INVALID_CHOICE                (0x2208UL)
#define HUSKY_POLL_ERR_ALREADY_VOTED                 (0x2209UL)
#define HUSKY_POLL_ERR_POLL_FULL                     (0x220aUL)

#define HUSKY_POLL_INSTRUCTION_CREATE_POLL (0U)
#define HUSKY_POLL_INSTRUCTION_VOTE        (1U)

#define HUSKY_POLL_MAX_QUESTION_LEN (96U)
#define HUSKY_POLL_MAX_OPTION_LEN   (32U)
#define HUSKY_POLL_MAX_OPTIONS      (4U)
#define HUSKY_POLL_MAX_VOTERS       (64U)

/* Create-poll args. After this fixed header come proof_size proof bytes,
 * then the question bytes, then each option's bytes in order. */
typedef struct __attribute__((packed)) {
    uint instruction_type;
    ushort account_index;
    uchar poll_program_seed[TN_SEED_SIZE];
    uint proof_size;
    uchar question_len;
    uchar option_count;
    uchar option_lens[HUSKY_POLL_MAX_OPTIONS];
} husky_poll_create_args_t;

/* Vote args: choice is 0..option_count-1. Voter = fee payer pubkey. */
typedef struct __attribute__((packed)) {
    uint instruction_type;
    ushort account_index;
    uchar choice;
} husky_poll_vote_args_t;

#define HUSKY_POLL_ACCOUNT_TYPE_POLL_V1 ((uchar)1)

typedef struct __attribute__((packed)) {
    uchar len;
    uchar text[HUSKY_POLL_MAX_OPTION_LEN];
} husky_poll_option_t;

typedef struct __attribute__((packed)) {
    tn_pubkey_t voter_pubkey;
    uchar choice;
} husky_poll_voter_t;

/* Poll account (2415 bytes): type, creator, question, options, vote
 * counts, total, and the voter list that enforces one vote per wallet. */
typedef struct __attribute__((packed)) {
    uchar account_type;
    tn_pubkey_t creator_pubkey;
    uchar question_len;
    uchar question[HUSKY_POLL_MAX_QUESTION_LEN];
    uchar option_count;
    husky_poll_option_t options[HUSKY_POLL_MAX_OPTIONS];
    ulong votes[HUSKY_POLL_MAX_OPTIONS];
    ulong total_votes;
    husky_poll_voter_t voters[HUSKY_POLL_MAX_VOTERS];
} husky_poll_t;
#endif
