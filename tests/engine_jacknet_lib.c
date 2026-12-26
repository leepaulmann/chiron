// Unit test for jacknet_lib.c: the message queue (put, take, peek, empty, close, with the original's quirks: the tail
// is never moved back by a take, and a failed data block leaves its node linked but uncounted), the DirectPlay
// wrappers without DirectPlay, the send's local and single paths, the group and raw sends' single paths and message
// boxes, the DirectPlay error text and the poll. The game's functions are stand-ins reached by
// a jmp written at their addresses in an executable image; the import slots hold stand-ins.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "../src/engine/game.h"
#include "../src/engine/jacknet_lib.h"

static int failures;
#define EXPECT(expr, want)                                                    \
    do {                                                                      \
        int got_ = (int)(expr);                                               \
        if (got_ != (int)(want)) {                                            \
            printf("FAIL %s = %d, expected %d\n", #expr, got_, (int)(want)); \
            failures++;                                                       \
        }                                                                     \
    } while (0)

#define STD __attribute__((stdcall))
enum {
    DPLAY = 0x9be600, FN_MEM_GET = 0x5d4510, FN_FREE = 0x644ef2, FN_MEMCPY = 0x645930,
    IMP_INIT_CS = 0x669168, IMP_DELETE_CS = 0x669170, IMP_LEAVE_CS = 0x669174, IMP_ENTER_CS = 0x66917c,
    IMP_TIME_GET_TIME = 0x669368,
};
static uint8_t *image;  // the game's memory from 0x400000
static uint8_t *at(uint32_t addr) { return image + (addr - 0x400000); }
static int32_t *word(uint32_t addr) { return (int32_t *)at(addr); }
static void jmp_to(uint32_t addr, void *fn) {
    uint8_t *p = at(addr);
    p[0] = 0xe9;
    int32_t rel = (int32_t)((uintptr_t)fn - (uintptr_t)(p + 5));
    memcpy(p + 1, &rel, 4);
}
static void slot(uint32_t addr, void *fn) { *(void **)at(addr) = fn; }

// The stand-ins: a bump allocator that can be told to fail, free that counts, memcpy, the critical sections.
static uint8_t pool[0x4000];
static int pool_used, gets, frees, fail_at, cs_inits, cs_deletes, cs_depth;
static void *mem_get(int size) {
    gets++;
    if (fail_at && gets == fail_at) return NULL;
    void *p = pool + pool_used;
    memset(p, 0xcc, (size_t)size);  // as a fresh block's leftovers
    pool_used += (size + 7) & ~7;
    return p;
}
static void mem_free(void *p) { (void)p, frees++; }
static void *mem_copy(void *d, const void *s, int n) { return memcpy(d, s, (size_t)n); }
static void STD init_cs(void *cs) { (void)cs, cs_inits++; }
static void STD delete_cs(void *cs) { (void)cs, cs_deletes++; }
static void STD enter_cs(void *cs) { (void)cs, cs_depth++; }
static void STD leave_cs(void *cs) { (void)cs, cs_depth--; }
static uint32_t STD clock_now(void) { return 5000; }

// The send's callees.
static int ticks, puts_, put_args[6];
static void THISCALL tick_2(void *o) { (void)o, ticks++; }
static int THISCALL queue_put(void *q, const void *d, int size, int b, int a, int c) {
    puts_++;
    int v[6] = {(int)(intptr_t)q, (int)(intptr_t)d, size, b, a, c};
    memcpy(put_args, v, sizeof v);
    return 0;
}
static int dp_sends, dp_args[5], dp_answer;
static uint8_t dp_packet[0x100];
static int STD dp_send(void *t, int from, int to, int flags, void *p, int size) {
    (void)t;
    dp_sends++;
    int v[5] = {from, to, flags, size, 0};
    memcpy(dp_args, v, sizeof v);
    memcpy(dp_packet, p, (size_t)size);
    return dp_answer;
}
static void *dp_vt[40];
static void *dp_obj[1] = {dp_vt};

struct node {
    int32_t a, b, c;
    uint8_t *data;
    int32_t size;
    struct node *next;
};
struct queue {
    struct node *head, *tail;
    int32_t count;
    uint8_t cs[0x18];
};

static void test_queue(void) {
    struct queue q;
    memset(&q, 0x5a, sizeof q);
    EXPECT(jq_init(&q) == &q, 1);
    EXPECT(q.head == NULL && q.tail == NULL && q.count == 0, 1);
    EXPECT(cs_inits, 1);

    // Three puts: b (from) 7, 8, 7; c is the answer of a take or peek.
    EXPECT(jq_put(&q, "abc", 3, 7, 1, 100), 0);
    EXPECT(jq_put(&q, "defg", 4, 8, 2, 200), 0);
    EXPECT(jq_put(&q, NULL, 0, 7, 3, 300), 0);
    EXPECT(q.count, 3);
    EXPECT(q.tail == q.head->next->next, 1);
    // A size of 0 leaves the node's data and size as mem_get gave them.
    EXPECT(q.tail->size, (int32_t)0xcccccccc);
    EXPECT(cs_depth, 0);

    char buf[8] = {0};
    int32_t a = -1, b = -1, size = -1;
    EXPECT(jq_peek_b(&q, buf, 8, &a, &size), 200);
    EXPECT(a, 2);
    EXPECT(size, 4);
    EXPECT(memcmp(buf, "defg", 4), 0);
    EXPECT(q.count, 3);

    // take_b takes the first from 8: the middle node, unlinked.
    memset(buf, 0, sizeof buf);
    frees = 0;
    EXPECT(jq_take_b(&q, buf, 8, &a, &size), 200);
    EXPECT(memcmp(buf, "defg", 4), 0);
    EXPECT(frees, 2);  // data and node
    EXPECT(q.count, 2);
    EXPECT(q.head->next->c, 300);

    // take_first with no destination keeps the data block (only the node is freed).
    frees = 0;
    EXPECT(jq_take_first(&q, NULL, &b, &a, &size), 100);
    EXPECT(b, 7);
    EXPECT(a, 1);
    EXPECT(size, 3);
    EXPECT(frees, 1);
    EXPECT(q.count, 1);
    EXPECT(jq_peek_first(&q, NULL, &b, &a, NULL), 300);
    EXPECT(jq_take_b(&q, NULL, 9, NULL, NULL), 0);  // none from 9

    // The last take leaves the tail pointing at the freed node: the original never moves it back.
    struct node *last = q.tail;
    EXPECT(jq_take_first(&q, NULL, NULL, NULL, NULL), 300);
    EXPECT(q.head == NULL && q.count == 0, 1);
    EXPECT(q.tail == last, 1);
    EXPECT(jq_take_first(&q, buf, NULL, NULL, NULL), 0);

    // A failed data block: the node stays linked, uncounted, and the put answers 4.
    gets = 0, fail_at = 2;
    EXPECT(jq_put(&q, "xy", 2, 1, 1, 1), 4);
    fail_at = 0;
    EXPECT(q.head != NULL, 1);
    EXPECT(q.count, 0);
    EXPECT(cs_depth, 0);

    // Empty frees every node and clears the words; close also deletes the critical section.
    EXPECT(jq_put(&q, "z", 1, 2, 2, 2), 0);
    jq_empty(&q);
    EXPECT(q.head == NULL && q.tail == NULL && q.count == 0, 1);
    jq_close(&q);
    EXPECT(cs_deletes, 1);
    EXPECT(cs_depth, 0);
}

static void test_dp_wrappers(void) {
    *word(DPLAY) = 0;
    EXPECT(jn_dp_add_to_group(1, 2), 7);  // no DirectPlay
}

static void test_send(void) {
    static uint8_t net[0x800];
    memset(net, 0, sizeof net);
    *(int32_t *)(net + 0x6e4) = 0x40;  // the largest message
    *(int32_t *)(net + 0x760) = 5;     // our id
    *(int32_t *)(net + 0xe4) = 41;     // the sequence number
    *word(DPLAY) = 0;
    EXPECT(jn_send(net, "hi", 2, 0, 0, 1), 0);  // no DirectPlay: nothing sent
    *word(DPLAY) = (int32_t)(intptr_t)dp_obj;
    EXPECT(jn_send(net, "hi", 0x41, 0, 0, 1), 0);  // too large
    EXPECT(ticks, 0);

    // A local message to ourselves goes on the queue at 0x10c only, and answers the sequence number unchanged.
    EXPECT(jn_send(net, "hi", 2, 5, 3, 4), 41);
    EXPECT(ticks, 1);
    EXPECT(puts_, 1);
    EXPECT(put_args[0] == (int)(intptr_t)(net + 0x10c), 1);
    EXPECT(put_args[2], 2);
    EXPECT(put_args[3], 5);
    EXPECT(put_args[5], -1);
    EXPECT(dp_sends, 0);

    // Without wait bit 1: one send of flags, sequence 0 and the data, not guaranteed.
    frees = 0;
    EXPECT(jn_send(net, "hey", 3, 2, 0x22, 0), 41);
    EXPECT(dp_sends, 1);
    EXPECT(dp_args[0], 5);
    EXPECT(dp_args[1], 2);
    EXPECT(dp_args[2], 0);
    EXPECT(dp_args[3], 3 + 0xc);
    EXPECT(*(uint16_t *)dp_packet, 0x22);
    EXPECT(*(int32_t *)(dp_packet + 4), 0);
    EXPECT(memcmp(dp_packet + 8, "hey", 3), 0);
    EXPECT(frees, 1);

    // With wait bit 1 and the object's flag 0x10000000: guaranteed, with the next sequence number.
    *(int32_t *)(net + 0xd8) = 0x10000000;
    EXPECT(jn_send(net, "hey", 3, 2, 0x22, 1), 42);
    EXPECT(dp_args[2], 1);
    EXPECT(*(int32_t *)(dp_packet + 4), 42);
    // A failed send answers 0, the sequence number kept.
    dp_answer = (int)0x88770000;
    EXPECT(jn_send(net, "hey", 3, 2, 0x22, 1), 0);
    EXPECT(*(int32_t *)(net + 0xe4), 43);
    dp_answer = 0;

    // Waiting for an answer from a player with no record that is to answer: sent nowhere, answers the number.
    *(int32_t *)(net + 0xd8) = 0;
    int before = dp_sends;
    EXPECT(jn_send(net, "hey", 3, 9, 0x22, 1), 44);
    EXPECT(dp_sends, before);
}

// The message box, says, the error popup and the set-up search; the queue's take.
static int boxes, box_text, says_text, pop7_answer = -1, dx_calls, takes;
static int STD message_box(void *w, const char *text, const char *caption, unsigned flags) {
    (void)w, (void)caption, (void)flags;
    boxes++;
    box_text = (int)(intptr_t)text;
    return 1;
}
static int says(int slot, const char *text, int a, int b) {
    (void)slot, (void)a, (void)b;
    says_text = (int)(intptr_t)text;
    return 0;
}
static int popup_7(const char *a, const char *b, int c, int d) {
    (void)a, (void)b, (void)c, (void)d;
    return pop7_answer;
}
static int dx_setup(void) { return ++dx_calls * 10; }
static int THISCALL queue_take(void *q, void *dst, int32_t *b_out, int32_t *a_out, int32_t *size_out) {
    (void)q, (void)dst, (void)a_out;
    takes++;
    *b_out = 3;
    if (size_out) *size_out = 9;
    return takes == 1 ? 77 : 0;
}

static void test_raw_and_group(void) {
    static uint8_t net[0x800];
    memset(net, 0, sizeof net);
    *(int32_t *)(net + 0x6e4) = 0x40;
    *(int32_t *)(net + 0x760) = 5;
    *(int32_t *)(net + 0xe4) = 7;
    // The raw send without DirectPlay, or without data, or with a size of 0: a message box, nothing sent.
    *word(DPLAY) = 0;
    boxes = 0;
    EXPECT(jn_send_raw(net, "hi", 2, 2, 0), 0);
    EXPECT(boxes, 1);
    EXPECT(box_text, (int)(intptr_t)at(0x697854));
    *word(DPLAY) = (int32_t)(intptr_t)dp_obj;
    EXPECT(jn_send_raw(net, NULL, 2, 2, 0), 0);
    EXPECT(jn_send_raw(net, "hi", 0, 2, 0), 0);
    EXPECT(boxes, 3);
    EXPECT(box_text, (int)(intptr_t)at(0x697878));
    // Its single send: flags word 1.
    int before = dp_sends;
    EXPECT(jn_send_raw(net, "hey", 3, 2, 0), 7);
    EXPECT(dp_sends, before + 1);
    EXPECT(*(uint16_t *)dp_packet, 1);
    EXPECT(dp_args[1], 2);
    // A failed single send shows a message box.
    dp_answer = (int)0x88770000;
    EXPECT(jn_send_raw(net, "hey", 3, 2, 0), 0);
    EXPECT(box_text, (int)(intptr_t)at(0x6978b4));
    dp_answer = 0;
    // The group sends' single sends: the flags word given, or 1; to the group.
    EXPECT(jn_send_group(net, "ab", 2, 0x77, 0x22, 0), 7);
    EXPECT(*(uint16_t *)dp_packet, 0x22);
    EXPECT(dp_args[1], 0x77);
    EXPECT(jn_send_group4(net, "ab", 2, 0x78, 0), 7);
    EXPECT(*(uint16_t *)dp_packet, 1);
    EXPECT(dp_args[1], 0x78);
    // The flags test keeps a flags word over 0xf from the local path.
    puts_ = 0;
    EXPECT(jn_send_group(net, "ab", 2, 5, 0, 4), 7);
    EXPECT(puts_, 1);
    EXPECT(jn_send_group(net, "ab", 2, 5, 0x10, 4), 7);
    EXPECT(puts_, 1);
}

static void test_dp_error(void) {
    EXPECT(jn_dp_error_text((int32_t)0x8877000a), 0x697b50);
    EXPECT(jn_dp_error_text((int32_t)0x88770406), 0x697e04);
    EXPECT(jn_dp_error_text(0x1234), 0);
    says_text = 0, pop7_answer = -1;
    EXPECT(jn_dp_error(NULL, (int32_t)0x80070057), 0);
    EXPECT(says_text, (int)(intptr_t)at(0x697c50));
    EXPECT(dx_calls, 0);
    says_text = 0, pop7_answer = 1;
    EXPECT(jn_dp_error(NULL, 0x1234), 10);  // an unknown code says nothing; the set-up search answers
    EXPECT(says_text, 0);
}

static void test_poll(void) {
    static uint8_t net[0x800];
    int32_t from = 0, size = 0;
    *word(DPLAY) = 0;
    EXPECT(jn_poll(net, &from, &size) == NULL, 1);
    *word(DPLAY) = (int32_t)(intptr_t)dp_obj;
    EXPECT(jn_poll(net, NULL, &size) == NULL, 1);
    EXPECT(takes, 0);
    EXPECT(jn_poll(net, &from, &size) == at(0x9bc4bc), 1);
    EXPECT(from, 3);
    EXPECT(size, 9);
    EXPECT(jn_poll(net, &from, NULL) == NULL, 1);
    // The packet check: a sequence not above the record's last is seen; a later one is kept.
    memset(net, 0, sizeof net);
    *(int32_t *)(net + 0x154 + 0x58) = 4;
    *(uint32_t *)(net + 0x158 + 0x58) = 10;
    EXPECT(jn_seen(net, 4, 10), 1);
    EXPECT(jn_seen(net, 4, 11), 0);
    EXPECT(*(uint32_t *)(net + 0x158 + 0x58), 11);
    EXPECT(jn_seen(net, 9, 1), 0);
    EXPECT(jn_service_open(net, NULL), 0x10);  // no service block
}

int main(void) {
    image = mmap(NULL, 0x600000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (image == MAP_FAILED) return 1;
    game_test_image = image;
    jmp_to(FN_MEM_GET, (void *)mem_get);
    jmp_to(FN_FREE, (void *)mem_free);
    jmp_to(FN_MEMCPY, (void *)mem_copy);
    jmp_to(0x6320e0, (void *)tick_2);
    jmp_to(0x633ab0, (void *)queue_put);
    slot(IMP_INIT_CS, (void *)init_cs);
    slot(IMP_DELETE_CS, (void *)delete_cs);
    slot(IMP_ENTER_CS, (void *)enter_cs);
    slot(IMP_LEAVE_CS, (void *)leave_cs);
    slot(IMP_TIME_GET_TIME, (void *)clock_now);
    dp_vt[26] = (void *)dp_send;
    slot(0x669318, (void *)message_box);
    jmp_to(0x625ec0, (void *)says);
    jmp_to(0x627260, (void *)popup_7);
    jmp_to(0x628f30, (void *)dx_setup);
    jmp_to(0x633f70, (void *)queue_take);
    test_queue();
    test_dp_wrappers();
    test_send();
    test_raw_and_group();
    test_dp_error();
    test_poll();
    if (failures) printf("%d failures\n", failures);
    else printf("engine_jacknet_lib: ok\n");
    return failures != 0;
}
