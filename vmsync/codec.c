#include "codec.h"
#include <string.h>

static void put_u16(uint8_t** cursor, uint16_t value) {
    (*cursor)[0] = (uint8_t)value;
    (*cursor)[1] = (uint8_t)(value >> 8);
    *cursor += 2;
}

static void put_u32(uint8_t** cursor, uint32_t value) {
    (*cursor)[0] = (uint8_t)value;
    (*cursor)[1] = (uint8_t)(value >> 8);
    (*cursor)[2] = (uint8_t)(value >> 16);
    (*cursor)[3] = (uint8_t)(value >> 24);
    *cursor += 4;
}

static uint16_t get_u16(const uint8_t* p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t get_u32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

uint32_t crc32_bytes(const uint8_t* data, size_t size) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1u));
    }
    return ~crc;
}

static int take_bytes(const uint8_t** cursor, const uint8_t* end,
                      size_t size, const uint8_t** result) {
    if (*cursor > end || size > (size_t)(end - *cursor)) return 0;
    *result = *cursor;
    *cursor += size;
    return 1;
}

static int take_u16(const uint8_t** cursor, const uint8_t* end, uint16_t* value) {
    const uint8_t* p;
    if (!take_bytes(cursor, end, 2, &p)) return 0;
    *value = get_u16(p);
    return 1;
}

static int take_u32(const uint8_t** cursor, const uint8_t* end, uint32_t* value) {
    const uint8_t* p;
    if (!take_bytes(cursor, end, 4, &p)) return 0;
    *value = get_u32(p);
    return 1;
}

static int finite_float_bits(uint32_t bits) {
    return (bits & 0x7F800000u) != 0x7F800000u;
}

static int make_wire_name(const char* key, char* output, size_t capacity,
                          uint16_t* output_size) {
    const char* separator = key ? strchr(key, '.') : 0;
    if (!separator || separator == key || !separator[1]) return 0;
    size_t set_size = (size_t)(separator - key);
    size_t field_size = strlen(separator + 1);
    size_t size = set_size + 2 + field_size;
    if (size == 0 || size > VMSY_MAX_ATTRIBUTE_NAME || size + 1 > capacity) return 0;
    memcpy(output, key, set_size);
    output[set_size] = ':';
    output[set_size + 1] = ':';
    memcpy(output + set_size + 2, separator + 1, field_size);
    output[size] = 0;
    *output_size = (uint16_t)size;
    return 1;
}

int decode_snapshot(const uint8_t* data, uint32_t size, SnapshotView* view,
                           uint32_t* checksum) {
    if (!data || !view || size < VMSY_HEADER_SIZE + VMSY_TRAILER_SIZE) return 0;
    if (memcmp(data, "VMSY", 4) != 0 || get_u16(data + 4) != VMSY_VERSION ||
        data[6] != VMSY_TYPE_CHARACTER) return 0;

    uint32_t payload_size = get_u32(data + 7);
    if (payload_size > size - VMSY_HEADER_SIZE - VMSY_TRAILER_SIZE ||
        size != VMSY_HEADER_SIZE + payload_size + VMSY_TRAILER_SIZE) return 0;
    uint32_t expected_crc = get_u32(data + size - VMSY_TRAILER_SIZE);
    uint32_t actual_crc = crc32_bytes(data, size - VMSY_TRAILER_SIZE);
    if (expected_crc != actual_crc) return 0;

    const uint8_t* cursor = data + VMSY_HEADER_SIZE;
    const uint8_t* end = cursor + payload_size;
    const uint8_t* bytes;
    uint32_t length;
    memset(view, 0, sizeof(*view));
    if (!take_bytes(&cursor, end, 16, &view->guid) ||
        !take_bytes(&cursor, end, 0x60, &view->transform) ||
        !take_bytes(&cursor, end, 1, &bytes)) return 0;
    view->saved_permanently = bytes[0];
    if (view->saved_permanently > 1 ||
        !take_u32(&cursor, end, &length) || length > VMSY_MAX_ACTOR_BYTES ||
        !take_bytes(&cursor, end, length, &view->actor_data)) return 0;
    view->actor_size = length;
    if (!take_u32(&cursor, end, &view->attribute_count) ||
        view->attribute_count > VMSY_MAX_ATTRIBUTES) return 0;
    view->attribute_records = cursor;
    for (uint32_t i = 0; i < view->attribute_count; ++i) {
        uint16_t name_size;
        if (!take_u16(&cursor, end, &name_size) || name_size == 0 ||
            name_size > VMSY_MAX_ATTRIBUTE_NAME ||
            !take_bytes(&cursor, end, name_size, &bytes) ||
            !take_u32(&cursor, end, &length) || !finite_float_bits(length)) return 0;
    }
    if (!take_u32(&cursor, end, &view->effect_size) ||
        view->effect_size > VMSY_MAX_EFFECT_BYTES ||
        !take_bytes(&cursor, end, view->effect_size, &view->effect_data) ||
        cursor != end) return 0;
    if (checksum) *checksum = actual_crc;
    return 1;
}

/* Resolve a single unambiguous record from a caller-owned VMSY file. */
int snapshot_value(const uint8_t* data, uint32_t size, const char* key, float* value) {
    SnapshotView view;
    if (!key || !value || !decode_snapshot(data, size, &view, NULL) || view.actor_size < 100) return 0;
    const uint8_t* cursor = view.attribute_records;
    const uint8_t* end = data + size - VMSY_TRAILER_SIZE;
    size_t length = strlen(key);
    int found = 0;
    float result = 0;
    for (uint32_t i = 0; i < view.attribute_count; ++i) {
        const uint8_t *name;
        uint16_t n;
        uint32_t bits;
        if (!take_u16(&cursor, end, &n) || !take_bytes(&cursor, end, n, &name) ||
            !take_u32(&cursor, end, &bits) || memchr(name, 0, n)) return 0;
        if (n != length || memcmp(name, key, n)) continue;
        if (found) return 0;
        found = 1;
        memcpy(&result, &bits, sizeof(result));
    }
    if (found) *value = result;
    return found;
}

static int validate_round_trip(const uint8_t* data, uint32_t size,
                               const SnapshotView* source, const AttrValue* attributes,
                               uint32_t* checksum) {
    SnapshotView view;
    if (!decode_snapshot(data, size, &view, checksum)) return 0;
    if (view.actor_size != source->actor_size || view.effect_size != source->effect_size ||
        view.attribute_count != source->attribute_count ||
        memcmp(view.guid, source->guid, 16) != 0 ||
        memcmp(view.transform, source->transform, 0x60) != 0 ||
        view.saved_permanently != source->saved_permanently) return 0;
    const uint8_t* actor_data = source->actor_data;
    const uint8_t* effect_data = source->effect_data;
    int attribute_count = (int)source->attribute_count;
    if ((view.actor_size && (!actor_data || memcmp(view.actor_data, actor_data, view.actor_size) != 0)) ||
        (view.effect_size && (!effect_data || memcmp(view.effect_data, effect_data, view.effect_size) != 0)))
        return 0;

    const uint8_t* cursor = view.attribute_records;
    const uint8_t* end = data + size - VMSY_TRAILER_SIZE;
    for (int i = 0; i < attribute_count; ++i) {
        char expected_name[VMSY_MAX_ATTRIBUTE_NAME + 1];
        uint16_t expected_size, actual_size;
        uint32_t value_bits, expected_bits;
        const uint8_t* actual_name;
        if (!make_wire_name(attributes[i].key, expected_name, sizeof(expected_name), &expected_size) ||
            !take_u16(&cursor, end, &actual_size) || actual_size != expected_size ||
            !take_bytes(&cursor, end, actual_size, &actual_name) ||
            !take_u32(&cursor, end, &value_bits)) return 0;
        memcpy(&expected_bits, &attributes[i].current, sizeof(expected_bits));
        if (memcmp(actual_name, expected_name, actual_size) != 0 || value_bits != expected_bits)
            return 0;
    }
    return 1;
}

static int calculate_payload_size(const AttrValue* attributes, int attribute_count,
                                  uint32_t actor_size, uint32_t effect_size,
                                  uint32_t* payload_size) {
    size_t size = 16 + 0x60 + 1 + 4 + (size_t)actor_size + 4 + 4 + (size_t)effect_size;
    for (int i = 0; i < attribute_count; ++i) {
        char name[VMSY_MAX_ATTRIBUTE_NAME + 1];
        uint16_t name_size;
        if (!make_wire_name(attributes[i].key, name, sizeof(name), &name_size)) return 0;
        size += 2 + name_size + 4;
    }
    if (size > UINT32_MAX || size + VMSY_HEADER_SIZE + VMSY_TRAILER_SIZE > UINT32_MAX)
        return 0;
    *payload_size = (uint32_t)size;
    return 1;
}

uint8_t* encode_character(const SnapshotView* source, const AttrValue* attributes,
                          uint32_t* total_size, uint32_t* checksum) {
    if (!source || !source->guid || !source->transform || !total_size || !checksum ||
        !source->actor_data || !source->actor_size || source->actor_size > VMSY_MAX_ACTOR_BYTES ||
        source->effect_size > VMSY_MAX_EFFECT_BYTES || (source->effect_size && !source->effect_data) ||
        source->saved_permanently > 1 || !attributes || source->attribute_count > VMSY_MAX_ATTRIBUTES)
        return NULL;
    const uint8_t* actor_data = source->actor_data;
    const uint8_t* effect_data = source->effect_data;
    uint32_t actor_size = source->actor_size, effect_size = source->effect_size;
    int attribute_count = (int)source->attribute_count;
    uint32_t payload_size;
    if (!calculate_payload_size(attributes, attribute_count, actor_size, effect_size,
                                &payload_size)) return 0;
    *total_size = VMSY_HEADER_SIZE + payload_size + VMSY_TRAILER_SIZE;
    uint8_t* encoded = (uint8_t*)HeapAlloc(GetProcessHeap(), 0, *total_size);
    if (!encoded) return 0;
    memcpy(encoded, "VMSY", 4);
    encoded[4] = (uint8_t)VMSY_VERSION;
    encoded[5] = (uint8_t)(VMSY_VERSION >> 8);
    encoded[6] = VMSY_TYPE_CHARACTER;
    uint8_t* cursor = encoded + 7;
    put_u32(&cursor, payload_size);
    memcpy(cursor, source->guid, 16); cursor += 16;
    memcpy(cursor, source->transform, 0x60); cursor += 0x60;
    *cursor++ = source->saved_permanently;
    put_u32(&cursor, actor_size);
    memcpy(cursor, actor_data, actor_size); cursor += actor_size;
    put_u32(&cursor, (uint32_t)attribute_count);
    for (int i = 0; i < attribute_count; ++i) {
        char name[VMSY_MAX_ATTRIBUTE_NAME + 1];
        uint16_t name_size;
        if (!make_wire_name(attributes[i].key, name, sizeof(name), &name_size)) {
            HeapFree(GetProcessHeap(), 0, encoded);
            return 0;
        }
        put_u16(&cursor, name_size);
        memcpy(cursor, name, name_size); cursor += name_size;
        uint32_t value_bits;
        memcpy(&value_bits, &attributes[i].current, sizeof(value_bits));
        put_u32(&cursor, value_bits);
    }
    put_u32(&cursor, effect_size);
    if (effect_size) { memcpy(cursor, effect_data, effect_size); cursor += effect_size; }
    if (cursor != encoded + *total_size - VMSY_TRAILER_SIZE) {
        HeapFree(GetProcessHeap(), 0, encoded);
        return 0;
    }
    *checksum = crc32_bytes(encoded, *total_size - VMSY_TRAILER_SIZE);
    put_u32(&cursor, *checksum);
    if (cursor != encoded + *total_size ||
        !validate_round_trip(encoded, *total_size, source, attributes, checksum)) {
        HeapFree(GetProcessHeap(), 0, encoded);
        return 0;
    }
    return encoded;
}
