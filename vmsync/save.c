#include "mod.h"
#include <string.h>

unsigned char g_blob[BLOB_SIZE] = {0};
static unsigned char* g_actor_data_owned = 0;
static uint32_t g_actor_data_owned_size = 0;
static unsigned char* g_effect_data_owned = 0;
static uint32_t g_effect_data_owned_size = 0;
static unsigned char g_local_restore_blob[0x100] = {0};
static AttrValue g_restore_attributes[ATTR_MAX_VALUES];
static int g_restore_attribute_count = 0;
static uint32_t g_restore_attribute_map_count = 0;
static int g_local_restore_ready = 0;

static const AttrValue* find_attribute(const AttrValue* values, int count, const char* key) {
    for (int i = 0; i < count; ++i)
        if (strcmp(values[i].key, key) == 0) return &values[i];
    return 0;
}

static void save_local_restore_copy(unsigned char* serialized,
                                    int actor_data_owned, int effect_data_owned,
                                    int captured_attributes, uint32_t attribute_map_count) {
    memcpy(g_local_restore_blob, serialized, 0x100);
    *(uintptr_t*)(g_local_restore_blob + 0x78) = (uintptr_t)g_actor_data_owned;
    *(int32_t*)(g_local_restore_blob + 0x80) = (int32_t)g_actor_data_owned_size;
    *(int32_t*)(g_local_restore_blob + 0x84) = (int32_t)g_actor_data_owned_size;
    *(uintptr_t*)(g_local_restore_blob + 0xE8) = (uintptr_t)g_effect_data_owned;
    *(int32_t*)(g_local_restore_blob + 0xF0) = (int32_t)g_effect_data_owned_size;
    *(int32_t*)(g_local_restore_blob + 0xF4) = (int32_t)g_effect_data_owned_size;
    memset(g_local_restore_blob + 0x88, 0, 0x10);
    g_restore_attribute_map_count = attribute_map_count;
    g_restore_attribute_count = captured_attributes;
    if (captured_attributes > 0 && captured_attributes <= ATTR_MAX_VALUES)
        memcpy(g_restore_attributes, attributes_data(),
               (size_t)captured_attributes * sizeof(AttrValue));
    g_local_restore_ready = g_local_restore_blob[0xF8] && actor_data_owned &&
                            effect_data_owned && attribute_map_count > 0 &&
                            captured_attributes > 0 && captured_attributes <= ATTR_MAX_VALUES;
}

static void log_restore_attribute(const char* key, const AttrValue* before, int before_count,
                                 const AttrValue* after, int after_count) {
    const AttrValue* saved = find_attribute(g_restore_attributes, g_restore_attribute_count, key);
    const AttrValue* old_value = find_attribute(before, before_count, key);
    const AttrValue* new_value = find_attribute(after, after_count, key);
    if (!saved || !old_value || !new_value) return;
    log_line("apply: %s saved=%.2f before=%.2f after=%.2f\n",
             key, saved->current, old_value->current, new_value->current);
}

static int copy_tarray(unsigned char* serialized, size_t offset,
                       unsigned char** owned, uint32_t* owned_size,
                       uint32_t maximum, const char* label) {
    uintptr_t source = *(uintptr_t*)(serialized + offset);
    int32_t count = *(int32_t*)(serialized + offset + 8);
    int32_t capacity = *(int32_t*)(serialized + offset + 12);
    if (count < 0 || (uint32_t)count > maximum || capacity < count ||
        (count > 0 && (!source || !readable((void*)source, (size_t)count)))) {
        log_line("capture: invalid %s array source=%p num=%d max=%d; owned copy skipped\n",
                 label, (void*)source, count, capacity);
        return 0;
    }
    unsigned char* copy = 0;
    if (count > 0) {
        copy = (unsigned char*)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)count);
        if (!copy) {
            log_line("capture: %s allocation failed for %d bytes\n", label, count);
            return 0;
        }
        memcpy(copy, (void*)source, (size_t)count);
    }
    if (*owned) HeapFree(GetProcessHeap(), 0, *owned);
    *owned = copy;
    *owned_size = (uint32_t)count;
    log_line("capture: %s owned copy source=%p bytes=%u destination=%p\n",
             label, (void*)source, *owned_size, *owned);
    return 1;
}
/* ============================================================
 * Capture: call GetObjectSaveData on SaveSubsystem for the live pawn's handler
 * ============================================================ */
void capture() {
    if (!refresh_runtime_objects()) return;
    if (!g_savesubsys || !g_savehandler || !g_fnGetObject) {
        log_line("capture: missing subsystem, SaveHandler, or GetObjectSaveData\n");
        return;
    }
    unsigned char* params = (unsigned char*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, BLOB_SIZE);
    if (!params) {
        log_line("capture: parameter allocation failed\n");
        return;
    }
    *(void**)params = g_savehandler;
    log_line("capture: calling GetObjectSaveData ProcessEvent handler=%p function=%p params=%p\n",
             g_savehandler, g_fnGetObject, params);
    pProcessEvent(g_savesubsys, g_fnGetObject, params);
    log_line("capture: GetObjectSaveData ProcessEvent returned\n");
    memcpy(g_blob, params + 0x10, 0x100);
    log_line("capture: copied FSerializedSaveData result\n");
    int actor_data_owned = copy_tarray(params + 0x10, 0x78,
                                       &g_actor_data_owned, &g_actor_data_owned_size,
                                       VMSY_MAX_ACTOR_BYTES, "ActorData");
    int effect_data_owned = copy_tarray(params + 0x10, 0xE8,
                                        &g_effect_data_owned, &g_effect_data_owned_size,
                                        VMSY_MAX_EFFECT_BYTES, "ActiveEffectsData");
    *(uintptr_t*)(g_blob + 0x78) = (uintptr_t)g_actor_data_owned;
    *(int32_t*)(g_blob + 0x80) = (int32_t)g_actor_data_owned_size;
    *(int32_t*)(g_blob + 0x84) = (int32_t)g_actor_data_owned_size;
    *(uintptr_t*)(g_blob + 0xE8) = (uintptr_t)g_effect_data_owned;
    *(int32_t*)(g_blob + 0xF0) = (int32_t)g_effect_data_owned_size;
    *(int32_t*)(g_blob + 0xF4) = (int32_t)g_effect_data_owned_size;
    uint32_t component_data_num = *(uint32_t*)(g_blob + 0x88 + 0x08);
    uint32_t attribute_map_num = *(uint32_t*)(g_blob + 0x98 + 0x08);
    uint32_t active_effects_num = *(uint32_t*)(g_blob + 0xE8 + 0x08);
    uint8_t has = g_blob[0xF8];
    uint32_t actor_data_num = g_actor_data_owned_size;
    int captured_attributes = attributes_capture();
    save_local_restore_copy(params + 0x10, actor_data_owned, effect_data_owned,
                            captured_attributes, attribute_map_num);
    log_line("capture: GetObjectSaveData return=%u bHasSaveData=%d ActorData.Num=%u owned=%d ComponentData.Num=%u ActiveEffects.Num=%u\n",
             params[0x110], has, actor_data_num, actor_data_owned && effect_data_owned,
             component_data_num, active_effects_num);
    log_line("capture: live AttributeSet values=%d localRestoreReady=%d\n",
             captured_attributes, g_local_restore_ready);
    memset(g_blob + 0x88, 0, 0x10);
    memset(g_blob + 0x98, 0, 0x50);
    HeapFree(GetProcessHeap(), 0, params);

    log_line("capture: source AttributeData.Num=%u omitted from portable blob; live pairs=%d\n",
             attribute_map_num, captured_attributes);
    double* transform = (double*)(g_blob + 0x10);
    log_line("capture: Transform quat=(%.4f,%.4f,%.4f,%.4f) pos=(%.2f,%.2f,%.2f) scale=(%.4f,%.4f,%.4f)\n",
             transform[0], transform[1], transform[2], transform[3],
             transform[4], transform[5], transform[6],
             transform[8], transform[9], transform[10]);
    if (has && actor_data_owned && effect_data_owned && captured_attributes > 0)
        blob_capture_snapshot();
    else
        log_line("snapshot: export skipped because capture data is incomplete\n");
}

void apply() {
    if (!g_local_restore_ready || !g_fnPostLoad || !g_pawn || !g_savehandler) {
        log_line("apply skipped: no complete local restore snapshot or PostLoadActorData target\n");
        return;
    }
    if (!refresh_runtime_objects()) {
        log_line("apply skipped: runtime UObject references need worker refresh\n");
        return;
    }
    unsigned char* flags = (unsigned char*)g_savehandler + SAVE_HANDLER_FLAGS_OFFSET;
    if (!readable(flags, SAVE_HANDLER_FLAGS_SIZE)) {
        log_line("apply skipped: SaveHandler flags are unreadable\n");
        return;
    }
    uintptr_t map_elements = *(uintptr_t*)(g_local_restore_blob + 0x98);
    int32_t map_count = *(int32_t*)(g_local_restore_blob + 0xA0);
    int32_t map_capacity = *(int32_t*)(g_local_restore_blob + 0xA4);
    if (map_count <= 0 || (uint32_t)map_count != g_restore_attribute_map_count ||
        map_capacity < map_count || !map_elements || !readable((void*)map_elements, 0x10)) {
        log_line("apply skipped: retained AttributeData map failed validation count=%d max=%d data=%p\n",
                 map_count, map_capacity, (void*)map_elements);
        return;
    }

    AttrValue before[ATTR_MAX_VALUES];
    int before_count = attributes_capture();
    if (before_count > 0 && before_count <= ATTR_MAX_VALUES)
        memcpy(before, attributes_data(), (size_t)before_count * sizeof(AttrValue));
    unsigned char old_flags[SAVE_HANDLER_FLAGS_SIZE];
    memcpy(old_flags, flags, sizeof(old_flags));
    unsigned char* params = (unsigned char*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, BLOB_SIZE);
    if (!params) {
        log_line("apply skipped: parameter allocation failed\n");
        return;
    }
    memcpy(params, g_local_restore_blob, 0x100);
    flags[SAVE_HANDLER_SAVE_TRANSFORM] = 0;
    flags[SAVE_HANDLER_SAVE_ATTRIBUTES] = 1;
    flags[SAVE_HANDLER_SAVE_COMPONENTS] = 0;
    flags[SAVE_HANDLER_SAVE_EFFECTS] = 0;
    log_line("apply: calling PostLoadActorData only; Transform off, attributes on, components/effects off\n");
    pProcessEvent(g_pawn, g_fnPostLoad, params);
    log_line("apply: PostLoadActorData returned; TryLoadData was not called\n");
    memcpy(flags, old_flags, sizeof(old_flags));
    HeapFree(GetProcessHeap(), 0, params);

    int after_count = attributes_capture();
    const AttrValue* after = attributes_data();
    log_restore_attribute("CharacterProgressionAttributeSet.VigorLevel", before, before_count,
                         after, after_count);
    log_restore_attribute("FlasksAttributeSet.HealingFlasks", before, before_count,
                         after, after_count);
    log_restore_attribute("HealthAndResistancesAttributeSet.Health", before, before_count,
                         after, after_count);
}



