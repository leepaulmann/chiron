// The network set-up window's pure parts (src/ui/netsetup.c): the options' bits by spot id and the players menu's count, worked
// out from the click handler (0x47b760) and the players menu (0x47e010).
#include <stdio.h>

#include "../src/ui/netsetup.h"

static int failures;
#define CHECK(c)                                                                                                           \
    do {                                                                                                                   \
        if (!(c)) {                                                                                                        \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                                            \
            failures++;                                                                                                    \
        }                                                                                                                  \
    } while (0)

int main(void) {
    int w;
    CHECK(netsetup_option_bit(0, &w) == 0x800 && w == NETSETUP_RULES);
    CHECK(netsetup_option_bit(5, &w) == 1 && w == NETSETUP_RULES);
    CHECK(netsetup_option_bit(11, &w) == 0x100 && w == NETSETUP_RULES);
    CHECK(netsetup_option_bit(14, &w) == 0x80 && w == NETSETUP_RULES);
    CHECK(netsetup_option_bit(15, &w) == 0);
    CHECK(netsetup_option_bit(16, &w) == 0x800000 && w == NETSETUP_RULES2);
    CHECK(netsetup_option_bit(17, &w) == 0x1000000 && w == NETSETUP_RULES2);
    CHECK(netsetup_option_bit(0x64, &w) == 0x10 && w == NETSETUP_FLAGS);
    CHECK(netsetup_option_bit(18, &w) == 0);
    CHECK(netsetup_option_bit(-1, &w) == 0);
    CHECK(netsetup_players_pick(0, 2) == 2);
    CHECK(netsetup_players_pick(3, 2) == 5);
    CHECK(netsetup_players_pick(9, 2) == 7);
    CHECK(netsetup_players_pick(0, 4) == 4);
    if (failures) return 1;
    printf("ui_netsetup: ok\n");
    return 0;
}
