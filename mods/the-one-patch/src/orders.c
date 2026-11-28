/*
 * Responsive orders: in single player an order is carried out at the next turn boundary,
 * 0-200 ms after it is given, instead of 400-600 ms.
 *
 * The game runs its lockstep turns in single player too (see ORDERS.md). Orders collect in a
 * buffer; every 200 ms a turn boundary gathers the next turn from every machine and carries it
 * out (CARRY_OUT_TURN), then sends the buffer as the next turns until the last turn sent
 * reaches the next turn plus the latency (1 in single player). That keeps two turns on the
 * way, so the buffer sent at a boundary is carried out two boundaries later.
 *
 * With no network and no replay playing, nobody waits for this machine's turns, so from the
 * moment the turn timer starts the game the patch sends the buffer as the very turn that is
 * about to be carried out:
 *
 *   PREFILL_SITE      the empty turns sent when a game starts: not sent;
 *   CARRY_OUT_SITE    before the next turn is gathered: the buffer is sent as that turn, if it
 *                     has not been sent;
 *   SEND_LOOP_SITE    the send loop's "last turn sent": reported as done, so it sends nothing;
 *   SENT_BEFORE_SITE  "last turn sent" before the loop: one less, because the game lets the
 *                     simulation run a turn's ticks only when it sent a turn at that boundary.
 *
 * Orders still land on a turn boundary, between the same ticks, and a replay keeps the orders
 * of each turn as they were carried out, so the simulation and replays are unchanged.
 *
 * [Debug] LogOrders also watches the turn update (TURN_UPDATE, before and after) and logs how
 * long each batch of orders took from the buffer to being carried out, with or without the fix.
 */
#include "one_patch.h"

#define TURN_SENDER 0xB4F698        /* ecx for SEND_TURN; its session is at +0x8C */
#define SESSION 0xB4F724            /* +0 state (3 in a game), +8 next turn to carry out, +0x10 last turn sent */
#define ORDER_BUFFER 0xB5070C       /* +4 bytes used */
#define NET_MODE 0xB6B0C0           /* 0 no network, 1 host, 2 client */
#define REPLAY 0xBC24C8             /* ecx for REPLAY_PLAYING */
#define SESSIONS_STARTED 0x80E7E0   /* counted when a session enters a game (0x601177) */

#define SEND_TURN 0x510D4E          /* ecx = TURN_SENDER: sends the order buffer as the next turn */
#define CARRY_OUT_TURN 0x510AB0     /* [esp+4] = TURN_SENDER: gathers the next turn, carries it out */
#define LAST_SENT 0x6016B2          /* eax = SESSION: the last turn sent */
#define REPLAY_PLAYING 0x404CBA     /* ecx = REPLAY: 1 while a replay plays */
#define TURN_UPDATE 0x410F1C        /* ecx = the turn timer, [esp+4] = now; ret 4 */

#define PREFILL_SITE 0x410E88       /* in the turn timer's start, 0x410D9D */
#define CARRY_OUT_SITE 0x410FD6     /* in TURN_UPDATE */
#define SENT_BEFORE_SITE 0x411166
#define SEND_LOOP_SITE 0x4111B3
#define TURN_UPDATE_SITE 0x408306   /* in 0x4082ED, every frame and before every tick */

/* Single player and not a replay: no other machine waits for this one's turns. */
int __cdecl op_orders_on(void)
{
    if (*(volatile int *)NET_MODE != 0)
        return 0;
    DWORD replay = REPLAY, fn = REPLAY_PLAYING;
    int playing;
    __asm__ volatile("call *%2" : "=a"(playing), "+c"(replay) : "r"(fn) : "edx", "memory", "cc");
    return (playing & 0xFF) == 0;
}

/*
 * The session enters a game before the map loads, and the turn update runs while it loads; its
 * turns fail then because none has been sent, until the turn timer starts the game and sends the
 * first ones (PREFILL_SITE). Carrying a turn out sooner reads players that do not exist yet. So
 * the patch takes over at the timer's start, and only for that session.
 */
static int active;
static DWORD active_session;

int __cdecl op_orders_active(void)
{
    return active && *(volatile DWORD *)SESSIONS_STARTED == active_session &&
           *(const volatile int *)SESSION == 3 && op_orders_on();
}

/* The start's empty turns: 1 to skip sending them. Called once for each, in a row. */
int __cdecl op_orders_prefill(void)
{
    int on = op_orders_on() && *(const volatile int *)SESSION == 3;
    active = on;
    active_session = *(volatile DWORD *)SESSIONS_STARTED;
    static DWORD logged;
    DWORD now = GetTickCount();
    if (!logged || now - logged > 1000) {
        logged = now ? now : 1;
        op_log(on ? "orders: a single player game; orders are carried out at the next turn"
                  : "orders: a multiplayer game or a replay; the game's own turns");
    }
    return on;
}

/* Before a turn is gathered: send the buffer as that turn, if it is not on the way yet. */
void __cdecl op_orders_before_turn(void)
{
    const volatile int *session = (const volatile int *)SESSION;
    if (session[2] - session[4] <= 0 || !op_orders_active())
        return;
    DWORD sender = TURN_SENDER, fn = SEND_TURN;
    __asm__ volatile("call *%1" : "+c"(sender) : "r"(fn) : "eax", "edx", "memory", "cc");
}

/* [Debug] LogOrders: how long orders take from the buffer to being carried out. */
#define MAX_FLIGHT 16
static struct {
    int turn;
    DWORD given;
} flight[MAX_FLIGHT];
static int flights, watching, prev_next, prev_last, has_pending;
static DWORD pending, ticks_per_ms;
static int batches, total_ms, least_ms, most_ms;

static DWORD now_ticks(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.LowPart;
}

static void log_summary(void)
{
    if (batches)
        op_log("orders: %d batches, carried out %d ms after they were given on average (%d to %d ms)",
               batches, total_ms / batches, least_ms, most_ms);
}

static void carried_out(int ms, int turn)
{
    op_log("orders: carried out %d ms after they were given (turn %d)", ms, turn);
    if (!batches || ms < least_ms)
        least_ms = ms;
    if (!batches || ms > most_ms)
        most_ms = ms;
    batches++;
    total_ms += ms;
    if (batches % 20 == 0)
        log_summary();
}

void __cdecl op_orders_watch(void)
{
    const volatile int *session = (const volatile int *)SESSION;
    if (session[0] != 3) {
        if (watching)
            log_summary();
        watching = 0;
        return;
    }
    DWORD now = now_ticks();
    int next = session[2], last = session[4], used = ((const volatile int *)ORDER_BUFFER)[1];
    if (!watching) {
        watching = 1;
        flights = has_pending = batches = total_ms = 0;
        prev_next = next;
        prev_last = last;
        op_log("orders: watching a game (next turn %d, last sent %d)", next, last);
    }
    /* The buffer went out as the first of the turns sent since the last look. */
    if (last != prev_last && has_pending) {
        if (flights < MAX_FLIGHT) {
            flight[flights].turn = prev_last + 1;
            flight[flights].given = pending;
            flights++;
        }
        has_pending = 0;
    }
    if (used > 0 && !has_pending) {
        has_pending = 1;
        pending = now;
    }
    if (next != prev_next)
        for (int i = 0; i < flights;) {
            if (flight[i].turn - next < 0) {
                carried_out((int)((now - flight[i].given) / ticks_per_ms), flight[i].turn);
                flight[i] = flight[--flights];
            } else {
                i++;
            }
        }
    prev_next = next;
    prev_last = last;
}

DWORD op_send_turn = SEND_TURN, op_carry_out_turn = CARRY_OUT_TURN, op_last_sent = LAST_SENT,
      op_turn_update = TURN_UPDATE;
extern void op_prefill_stub(void), op_carry_out_stub(void), op_sent_before_stub(void),
    op_send_loop_stub(void), op_turn_update_stub(void);

__asm__(
    ".intel_syntax noprefix\n"
    ".text\n"
    /* Replaces "call SEND_TURN" for the start's empty turns (ecx = TURN_SENDER). */
    ".globl _op_prefill_stub\n"
    "_op_prefill_stub:\n"
    "    push ecx\n"
    "    call _op_orders_prefill\n"
    "    pop ecx\n"
    "    test eax, eax\n"
    "    jnz op_prefill_skip\n"
    "    jmp dword ptr [_op_send_turn]\n"
    "op_prefill_skip:\n"
    "    mov eax, 1\n"
    "    ret\n"
    /* Replaces "call CARRY_OUT_TURN" (its argument stays on the stack). */
    ".globl _op_carry_out_stub\n"
    "_op_carry_out_stub:\n"
    "    pushad\n"
    "    call _op_orders_before_turn\n"
    "    popad\n"
    "    jmp dword ptr [_op_carry_out_turn]\n"
    /* Replaces "call LAST_SENT" (eax = SESSION) before the send loop: one less when active. */
    ".globl _op_sent_before_stub\n"
    "_op_sent_before_stub:\n"
    "    push ecx\n"
    "    push edx\n"
    "    push eax\n"
    "    call _op_orders_active\n"
    "    mov ecx, eax\n"
    "    pop eax\n"
    "    call dword ptr [_op_last_sent]\n"
    "    sub eax, ecx\n"
    "    pop edx\n"
    "    pop ecx\n"
    "    ret\n"
    /* Replaces "call LAST_SENT" in the send loop's test: everything is sent when active. */
    ".globl _op_send_loop_stub\n"
    "_op_send_loop_stub:\n"
    "    push ecx\n"
    "    push edx\n"
    "    push eax\n"
    "    call _op_orders_active\n"
    "    test eax, eax\n"
    "    pop eax\n"
    "    pop edx\n"
    "    pop ecx\n"
    "    jnz op_send_loop_done\n"
    "    jmp dword ptr [_op_last_sent]\n"
    "op_send_loop_done:\n"
    "    or eax, -1\n"
    "    ret\n"
    /* Replaces "call TURN_UPDATE" (ecx = timer, one argument, ret 4): watched before and after. */
    ".globl _op_turn_update_stub\n"
    "_op_turn_update_stub:\n"
    "    pushad\n"
    "    call _op_orders_watch\n"
    "    popad\n"
    "    push dword ptr [esp+4]\n"
    "    call dword ptr [_op_turn_update]\n"
    "    pushad\n"
    "    call _op_orders_watch\n"
    "    popad\n"
    "    ret 4\n"
    ".att_syntax prefix\n");

static int calls(DWORD site, DWORD target)
{
    const BYTE *code = (const BYTE *)site;
    return code[0] == 0xE8 && *(const DWORD *)(code + 1) == target - (site + 5);
}

void op_orders_install(void)
{
    if (op_config.log_orders) {
        LARGE_INTEGER freq;
        QueryPerformanceFrequency(&freq);
        ticks_per_ms = freq.HighPart ? 0 : freq.LowPart / 1000;
        if (ticks_per_ms && op_patch_call(TURN_UPDATE_SITE, TURN_UPDATE, op_turn_update_stub, "orders watch"))
            op_log("orders: logging how long orders take ([Debug] LogOrders=1)");
    }
    if (!op_config.responsive_orders) {
        op_log("orders: the game's own turns ([Game] ResponsiveOrders=0)");
        return;
    }
    /* All four or none: the send loop stopped without the send before a turn would stop the game. */
    if (!calls(PREFILL_SITE, SEND_TURN) || !calls(CARRY_OUT_SITE, CARRY_OUT_TURN) ||
        !calls(SENT_BEFORE_SITE, LAST_SENT) || !calls(SEND_LOOP_SITE, LAST_SENT)) {
        op_log("orders: skipped, the turn code is not the expected one; the game's own turns");
        return;
    }
    op_patch_call(PREFILL_SITE, SEND_TURN, op_prefill_stub, "start's empty turns");
    op_patch_call(CARRY_OUT_SITE, CARRY_OUT_TURN, op_carry_out_stub, "send before carrying out");
    op_patch_call(SENT_BEFORE_SITE, LAST_SENT, op_sent_before_stub, "turn sent before the loop");
    op_patch_call(SEND_LOOP_SITE, LAST_SENT, op_send_loop_stub, "send loop");
    op_log("orders: 4 of 4 sites patched; in single player orders are carried out at the next turn");
}
