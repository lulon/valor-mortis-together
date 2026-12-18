#ifndef VMCOOP_STATS_H
#define VMCOOP_STATS_H
#include "codec.h"

/* Every operation resolves possession again on the UE game thread. */
typedef enum { VM_LOCAL, VM_REMOTE } Player;
typedef struct {
    float flasks, vigor;
} Stats;
int read_stats(Player role, Stats *out, void **identity);
int apply_stats(Player role, void *expected, const Stats *desired);
int decode_stats(const uint8_t *bytes, uint32_t length, Stats *out);
/* Returns an owned VMSY frame. Release with HeapFree(GetProcessHeap(), 0, bytes). */
uint8_t *capture_player(Player role, void *expected, uint32_t *size, uint32_t *crc);
#endif
