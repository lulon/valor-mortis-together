#ifndef VMSYNC_CODEC_H
#define VMSYNC_CODEC_H
#include "mod.h"

typedef struct SnapshotView {
    const uint8_t* guid;
    const uint8_t* transform;
    uint8_t saved_permanently;
    const uint8_t* actor_data;
    uint32_t actor_size;
    uint32_t attribute_count;
    const uint8_t* attribute_records;
    const uint8_t* effect_data;
    uint32_t effect_size;
} SnapshotView;

uint32_t crc32_bytes(const uint8_t* data, size_t size);
int decode_snapshot(const uint8_t* data, uint32_t size, SnapshotView* view, uint32_t* checksum);
int snapshot_value(const uint8_t* data, uint32_t size, const char* key, float* value);
/* The returned buffer belongs to the caller and uses GetProcessHeap(). */
uint8_t* encode_character(const SnapshotView* source, const AttrValue* attributes,
                          uint32_t* total_size, uint32_t* checksum);
#endif
