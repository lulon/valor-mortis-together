#include "mod.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "attribute_defs.h"

static AttrValue g_attr_values[ATTR_MAX_VALUES];
static int g_attr_value_count = 0;

void attributes_init(void) {
    int configured = 0;
    for (int i = 0; i < ATTR_SET_COUNT; ++i) {
        g_attr_sets[i].class_id = lookup_name_id(g_attr_sets[i].class_wide);
        g_attr_sets[i].object = 0;
        g_attr_sets[i].slot = -1;
        if (g_attr_sets[i].class_id > 0) ++configured;
    }
    log_line("attributes: class IDs resolved %d/%d\n", configured, ATTR_SET_COUNT);
}

void attributes_reset(void) {
    for (int i = 0; i < ATTR_SET_COUNT; ++i) {
        g_attr_sets[i].object = 0;
        g_attr_sets[i].slot = -1;
    }
    g_attr_value_count = 0;
}

void attributes_resolve(void* object, int slot, int class_id, void* pawn) {
    if (!object || !pawn) return;
    for (int i = 0; i < ATTR_SET_COUNT; ++i) {
        AttrSetSpec* set = &g_attr_sets[i];
        if (set->class_id != class_id || set->object) continue;
        uint8_t flags = *(uint8_t*)((char*)object + 0x08);
        if (flags & 0x30) continue;
        void* outer = *(void**)((char*)object + 0x20);
        if (outer != pawn) continue;
        set->object = object;
        set->slot = slot;
        log_line("attributes: found %s @ %p slot=%d\n", set->class_name, object, slot);
        return;
    }
}

int attributes_validate(void) {
    int valid = 1;
    for (int i = 0; i < ATTR_SET_COUNT; ++i) {
        AttrSetSpec* set = &g_attr_sets[i];
        if (!set->object) continue; /* Some defined sets are not present in every build/save. */
        void* current = set->slot >= 0 ? obj_at(set->slot) : 0;
        if (current != set->object || cls_name_idx(set->object) != set->class_id ||
            *(void**)((char*)set->object + 0x20) != g_pawn) {
            log_line("attributes: stale set %s slot=%d cached=%p current=%p\n",
                     set->class_name, set->slot, set->object, current);
            valid = 0;
        }
    }
    return valid;
}

static int float_is_finite(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return (bits & 0x7F800000u) != 0x7F800000u;
}

static const AttrValue* find_attr_value(const char* set_name, const char* field_name) {
    char key[96];
    snprintf(key, sizeof(key), "%s.%s", set_name, field_name);
    for (int i = 0; i < g_attr_value_count; ++i) {
        if (strcmp(g_attr_values[i].key, key) == 0) return &g_attr_values[i];
    }
    return 0;
}

int attributes_capture(void) {
    int found_sets = 0;
    g_attr_value_count = 0;
    for (int si = 0; si < ATTR_SET_COUNT; ++si) {
        AttrSetSpec* set = &g_attr_sets[si];
        if (!set->object || set->slot < 0 || obj_at(set->slot) != set->object ||
            cls_name_idx(set->object) != set->class_id ||
            *(void**)((char*)set->object + 0x20) != g_pawn) continue;
        if (!readable(set->object, set->object_size)) continue;
        ++found_sets;
        for (int fi = 0; fi < set->field_count && g_attr_value_count < ATTR_MAX_VALUES; ++fi) {
            const AttrFieldSpec* field = &set->fields[fi];
            unsigned char* data = (unsigned char*)set->object + field->offset;
            if (!readable(data, 0x10)) continue;
            float base = *(float*)(data + 0x08);
            float current = *(float*)(data + 0x0C);
            if (!float_is_finite(base) || !float_is_finite(current)) continue;
            AttrValue* value = &g_attr_values[g_attr_value_count++];
            snprintf(value->key, sizeof(value->key), "%s.%s",
                     set->class_name, field->name);
            value->base = base;
            value->current = current;
        }
    }

    log_line("attributes: live sets=%d/%d captured values=%d\n",
             found_sets, ATTR_SET_COUNT, g_attr_value_count);
    const AttrValue* level = find_attr_value("CharacterProgressionAttributeSet", "PlayerCharacterLevel");
    const AttrValue* vigor = find_attr_value("CharacterProgressionAttributeSet", "VigorLevel");
    const AttrValue* flasks = find_attr_value("FlasksAttributeSet", "HealingFlasks");
    const AttrValue* health = find_attr_value("HealthAndResistancesAttributeSet", "Health");
    if (level && vigor && flasks && health) {
        log_line("attributes: sample Level=%.2f Vigor=%.2f Flasks=%.2f Health=%.2f\n",
                 level->current, vigor->current, flasks->current, health->current);
    }
    return g_attr_value_count;
}

const AttrValue* attributes_data(void) { return g_attr_values; }
int attributes_count(void) { return g_attr_value_count; }
