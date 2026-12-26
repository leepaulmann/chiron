// CHIRON_SOAK=1: report game progress and Chiron's resource use every 30
// seconds during long unattended runs. CHIRON_SOAK=ai additionally hands the
// player's faction to the AI once a game is under way, so turns keep coming
// with nobody at the keyboard.
//
// With no human left, the game still gives the player's console a pass over
// its units after each round (Console::human_turn, for watching), and offers
// any unit the AI left with moves and no orders. Nobody gives it orders, so
// the game would wait there for good, at "TURN COMPLETE" with the unit
// selected. When the console's pass has gone on for a while without a new
// turn, such units are skipped, as the space bar would, and the scripted
// Return then ends the turn.
//
// After a game ends, the scripted Returns go on through the score screens
// and the title menu into a new game, and there the console can wait in a
// way that neither a skip nor Return ends. The game's run_game doesn't clear
// ControlTurnMove (0x9b2070) between games, and the old game's end leaves it
// set (1, with --original too), so the new game starts as a restarted round:
// its first round skips turn_phase (the turn stays 0) and, with the human
// bit already handed over, control_turn gives the console its restarted-
// round pass first (human_turn with ControlTurnMove set and the player not
// human), in view mode and with 0x93a938 still set from the old game's last
// round. veh_turn then waits for a player in view mode, Return there opens
// the base screen under the cursor, and end_my_turn (Ctrl+Return) does
// nothing while 0x93a938 is set. So when the pass still hasn't ended and
// there is no unit left to skip, the console's pass is ended as end_my_turn
// ends it (its turn_state and turn_active words cleared), and the AI's
// rounds go on.
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

#include "../loader/modules.h"
#include "hooks.h"

// terranx.exe 2.0 globals (names from Thinker).
#define CURRENT_TURN 0x9a64d4
#define VEH_COUNT 0x9a64c8
#define FACTION_STATUS 0x9a64e8  // [0]: bitmask of human factions
#define VEH_READY 0x5c1b70       // int veh_ready(int veh): the player's console would offer it
#define VEH_SKIP 0x5c1d20        // void veh_skip(int veh): no more moves this turn
// The Console's (0x9156b0) words of the turn flow, src/ui/turnflow.c's struct console_turn.
#define CON_TURN_STATE 0x939294   // 0x23be4: veh_turn or the end-of-turn wait is running
#define CON_TURN_ACTIVE 0x939298  // 0x23be8: the player's turn goes on
enum { STALL_MS = 30000 };

static void *game_addr(uint32_t addr) {
    char *exe = modules_get_handle(NULL);
    return exe ? exe + (addr - 0x400000) : NULL;
}

static long rss_kb(void) {
    FILE *f = fopen("/proc/self/statm", "r");
    long pages = 0, resident = 0;
    if (f) {
        if (fscanf(f, "%ld %ld", &pages, &resident) != 2) resident = 0;
        fclose(f);
    }
    return resident * (sysconf(_SC_PAGESIZE) / 1024);
}

static double cpu_seconds(void) {
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    return ru.ru_utime.tv_sec + ru.ru_stime.tv_sec + (ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1e6;
}

// Called from the game thread's message pump, so the game's own functions
// can be called.
static void skip_waiting_units(void) {
    static int turn_seen;
    static Uint32 since;
    // Not while shadow mode has state protected: the game's words are a sweep's made-up copies then.
    if (!game_addr(CURRENT_TURN) || hooks_protecting()) return;
    int turn = *(volatile int *)game_addr(CURRENT_TURN);
    Uint32 now = SDL_GetTicks();
    // The clock runs only while the player's console has its pass (turn_active) with no human left, and starts
    // again at each new turn: the AI's own turns, slow in shadow mode, never count, and units are skipped only
    // once the AI has had its go at them.
    if (turn != turn_seen || !since || *(volatile uint8_t *)game_addr(FACTION_STATUS) ||
        !*(volatile int32_t *)game_addr(CON_TURN_ACTIVE)) {
        turn_seen = turn, since = now;
        return;
    }
    if (turn < 0 || now - since < STALL_MS) return;
    since = now;
    int (*veh_ready)(int) = game_addr(VEH_READY);
    void (*veh_skip)(int) = game_addr(VEH_SKIP);
    int count = *(volatile int *)game_addr(VEH_COUNT), skipped = 0;
    for (int v = 0; v < count; v++)
        if (veh_ready(v)) veh_skip(v), skipped++;
    if (skipped) fprintf(stderr, "[soak] turn %d stuck: skipped %d unit(s) left waiting for orders\n", turn, skipped);
    if (!skipped) {
        fprintf(stderr, "[soak] turn %d stuck with no unit to skip: ending the player's turn\n", turn);
        *(volatile int32_t *)game_addr(CON_TURN_STATE) = 0;
        *(volatile int32_t *)game_addr(CON_TURN_ACTIVE) = 0;
    }
}

void soak_report(void) {
    static int mode = -1;  // 0 off, 1 report, 2 report and AI autoplay
    static Uint32 last;
    static double last_cpu;
    if (mode < 0) {
        const char *env = getenv("CHIRON_SOAK");
        mode = !env ? 0 : !strcmp(env, "ai") ? 2 : *env == '1';
    }
    if (!mode) return;
    volatile uint8_t *humans = game_addr(FACTION_STATUS);
    // Not while shadow mode has state protected: a sweep makes factions
    // human in its copies of the game, which are put back afterwards.
    if (mode == 2 && humans && *humans && *(volatile int *)game_addr(VEH_COUNT) > 0 && !hooks_protecting()) {
        fprintf(stderr, "[soak] t=%us turn=%d: handing human factions 0x%02x to the AI\n", SDL_GetTicks() / 1000,
                *(volatile int *)game_addr(CURRENT_TURN), *humans);
        *humans = 0;
    }
    if (mode == 2) skip_waiting_units();
    if (SDL_GetTicks() - last < 30000) return;
    double cpu = cpu_seconds();
    int turn = *(volatile int *)game_addr(CURRENT_TURN);
    fprintf(stderr, "[soak] t=%us turn=%d rss=%ldMB cpu=%.0f%%\n", SDL_GetTicks() / 1000, turn, rss_kb() / 1024,
            last ? 100.0 * (cpu - last_cpu) / ((SDL_GetTicks() - last) / 1000.0) : 0.0);
    last = SDL_GetTicks();
    last_cpu = cpu;
}
