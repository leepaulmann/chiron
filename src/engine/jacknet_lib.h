// The Jackal network library's checkable parts (see jacknet_lib.c): the message queue, zlib's compress and
// uncompress, the thin DirectPlay wrappers, the player-record helpers, the ticks and the send.
#pragma once

#include <stdint.h>

#include "shadow.h"

void *THISCALL jq_init(void *queue);                                                               // 0x6339c0
void THISCALL jq_close(void *queue);                                                               // 0x6339e0
void THISCALL jq_empty(void *queue);                                                               // 0x633a50
int THISCALL jq_put(void *queue, const void *data, int size, int b, int a, int c);                 // 0x633ab0
int THISCALL jq_put_front(void *queue, const void *data, int size, int b, int a, int c);           // 0x633ba0
int THISCALL jq_take_both(void *queue, void *dst, int b, int a, int32_t *size_out);                // 0x633c90
int THISCALL jq_take_b(void *queue, void *dst, int b, int32_t *a_out, int32_t *size_out);          // 0x633d90
int THISCALL jq_take_a(void *queue, void *dst, int32_t *b_out, int a, int32_t *size_out);          // 0x633e80
int THISCALL jq_take_first(void *queue, void *dst, int32_t *b_out, int32_t *a_out, int32_t *size_out);  // 0x633f70
int THISCALL jq_peek_both(void *queue, void *dst, int b, int a, int32_t *size_out);                // 0x634020
int THISCALL jq_peek_b(void *queue, void *dst, int b, int32_t *a_out, int32_t *size_out);          // 0x6340c0
int THISCALL jq_peek_a(void *queue, void *dst, int32_t *b_out, int a, int32_t *size_out);          // 0x634160
int THISCALL jq_peek_first(void *queue, void *dst, int32_t *b_out, int32_t *a_out, int32_t *size_out);  // 0x634200
int jn_compress(uint8_t *dest, uint32_t *dest_len, const uint8_t *source, uint32_t source_len);    // 0x634280
int jn_uncompress(uint8_t *dest, uint32_t *dest_len, const uint8_t *source, uint32_t source_len);  // 0x634330
int __attribute__((stdcall)) jn_dp_create_group(int name);                    // 0x62ed40
int __attribute__((stdcall)) jn_dp_destroy_group(int group);                  // 0x62edb0
int __attribute__((stdcall)) jn_dp_add_to_group(int group, int player);       // 0x62edd0
int __attribute__((stdcall)) jn_dp_remove_from_group(int group, int player);  // 0x62ee00
int __attribute__((stdcall)) jn_player_mark(int player, int a, int b, int c, int d);  // 0x62ee20
void THISCALL jn_session_lock(void *net);             // 0x631b30
void THISCALL jn_session_unlock(void *net);           // 0x632070
void THISCALL jn_players_reset(void *net, int on);    // 0x632300
char *THISCALL jn_player_name(void *net, int player);  // 0x631a20
int THISCALL jn_enum_services(void *net, int what);   // 0x62e250
void THISCALL jn_tick(void *net);                                       // 0x631a60
void THISCALL jn_tick_2(void *net);                                     // 0x6320e0
void THISCALL jn_player_host_bit(void *net, int on);                    // 0x632290
void THISCALL jn_send_players(void *net);                               // 0x62d5f0
void THISCALL jn_player_add(void *net, const char *name, int id, int flags);  // 0x632cc0
int THISCALL jn_player_drop(void *net, int id, int quiet);              // 0x632350
int THISCALL jn_enum_sessions(void *net, void *list, const char *password);  // 0x62e420
int THISCALL jn_send(void *net, const void *data, int size, int to, int flags, int wait);  // 0x62f8a0
int THISCALL jn_send_group(void *net, const void *data, int size, int group, int flags, int wait);  // 0x62f390
int THISCALL jn_send_group4(void *net, const void *data, int size, int group, int wait);           // 0x62eea0
int THISCALL jn_send_raw(void *net, const void *data, int size, int to, int wait);                 // 0x630080
uint32_t jn_dp_error_text(int32_t hr);  // the message text's address for a code, or 0
int THISCALL jn_dp_error(void *net, int32_t hr);                                   // 0x631ba0
void *THISCALL jn_poll(void *net, int32_t *from, int32_t *size);                   // 0x630a00
void *THISCALL jn_poll_peek(void *net, int32_t *from, int32_t *size);              // 0x630980
void *THISCALL jn_poll_peek_from(void *net, int from, int32_t *size);              // 0x6309c0
void *THISCALL jn_poll_from(void *net, int from, int32_t *size);                   // 0x630a40
void *THISCALL jn_poll_wait(void *net, int32_t *from, int32_t *size);              // 0x630a80
void *THISCALL jn_poll_wait_from(void *net, int from, int32_t *size);              // 0x630b00
void THISCALL jn_drain(void *net, int from);                                       // 0x630b80
int THISCALL jn_seen(void *net, int player, uint32_t seq);                         // 0x632fa0
int __attribute__((stdcall)) jn_service_found(const void *guid, const char *name, int a, int b, int c);  // 0x630bf0
int __attribute__((stdcall)) jn_session_found(const int32_t *desc, void *timeout, int flags, void *ctx);  // 0x630c30
int __attribute__((stdcall)) jn_player_found(int id, int type, const int32_t *name, int flags, void *ctx);  // 0x630c80
int THISCALL jn_service_open(void *net, const uint8_t *service);                   // 0x62e2a0
int jn_version_check(const char *version);                                         // 0x62d570
