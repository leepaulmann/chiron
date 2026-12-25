// The Jackal network object's single-player paths (see jackalnet.c): its reset, Alpha's close in front of it, the
// pump's two ticks, the system-message handler and the talk keys.
#pragma once

#include <stdint.h>

#include "shadow.h"

void THISCALL alpha_net_close(void *daemon);  // 0x4e25b0
void THISCALL jackal_reset(void *net);        // 0x62e010
int jackal_tick(void);                        // 0x62d5b0
int jackal_tick_2(void);                      // 0x62d5d0
int THISCALL jackal_system_messages(void *net);  // 0x632db0
int THISCALL jackal_talk_start(void *net, int to);   // 0x62df20
int THISCALL jackal_talk_start_2(void *net, int to); // 0x62df70
void THISCALL jackal_talk_stop(void *net);           // 0x62dfc0
