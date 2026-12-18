#include "stats.h"
#include <math.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "attribute_defs.h"
#include <stdbool.h>
static int can_read(void *ptr, size_t n) {
    MEMORY_BASIC_INFORMATION m;
    return ptr && VirtualQuery(ptr, &m, sizeof(m)) && m.State == MEM_COMMIT &&
           !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) &&
           (uintptr_t)ptr - (uintptr_t)m.BaseAddress <= m.RegionSize &&
           n <= m.RegionSize - ((uintptr_t)ptr - (uintptr_t)m.BaseAddress);
}
static void *load(void *ptr) {
    void *o = NULL;
    if (can_read(ptr, sizeof(o)))
        memcpy(&o, ptr, sizeof(o));
    return can_read(o, 40) ? o : NULL;
}
typedef void *(*ByName)(void *, const wchar_t *);
typedef void *(*Ref)(void *);
typedef void *(*First)(const wchar_t *);
typedef bool (*OnGameThread)(void);
typedef void (*Action)(void *, void *);
typedef const wchar_t *(*Import)(void *, const wchar_t *, void *, void *, int, void *);
typedef void (*Event)(void *, void *, void *);
static ByName value, property, function;
static Ref outer, offset, element, parms, cls, world;
static First first;
static OnGameThread game_thread;
static Action init, destroy;
static Import import;
static Event event;
#define BIND(target, symbol)                                                                                 \
    do {                                                                                                     \
        FARPROC a = GetProcAddress(ue, symbol);                                                              \
        if (!a) {                                                                                            \
            return 0;                                                                                        \
        }                                                                                                    \
        memcpy(&target, &a, sizeof(a));                                                                      \
    } while (0)
static int bind(void) {
    HMODULE ue = GetModuleHandleW(L"UE4SS.dll");
    if (!ue)
        return 0;
    BIND(game_thread, "?IsInGameThread@Unreal@RC@@YA_NXZ");
    BIND(first, "?FindFirstOf@UObjectGlobals@Unreal@RC@@YAPEAVUObject@23@PEB_W@Z");
    BIND(value, "?GetValuePtrByPropertyNameInChain@UObject@Unreal@RC@@QEAAPEAXPEB_W@Z");
    BIND(property, "?GetPropertyByNameInChain@UObject@Unreal@RC@@QEAAPEAVFProperty@23@PEB_W@Z");
    BIND(function, "?GetFunctionByNameInChain@UObject@Unreal@RC@@QEAAPEAVUFunction@23@PEB_W@Z");
    BIND(world, "?GetWorld@AActor@Unreal@RC@@QEAAPEAVUWorld@23@XZ");
    BIND(outer, "?GetOuterPrivate@UObjectBase@Unreal@RC@@QEBAAEAPEBVUObject@23@XZ");
    BIND(cls, "?GetClassPrivate@UObjectBase@Unreal@RC@@QEBAAEAPEBVUClass@23@XZ");
    BIND(offset, "?GetOffset_Internal@FProperty@Unreal@RC@@QEBAAEBHXZ");
    BIND(element, "?GetElementSize@FProperty@Unreal@RC@@QEBAAEBHXZ");
    BIND(parms, "?GetParmsSize@UFunction@Unreal@RC@@QEBAAEBGXZ");
    BIND(init, "?InitializeValue@FProperty@Unreal@RC@@QEBAXPEAX@Z");
    BIND(destroy, "?DestroyValue@FProperty@Unreal@RC@@QEBAXPEAX@Z");
    BIND(import,
         "?ImportText_Direct@FProperty@Unreal@RC@@QEBAPEB_WPEB_WPEAXPEAVUObject@23@HPEAVFOutputDevice@23@@Z");
    BIND(event, "?ProcessEvent@UObject@Unreal@RC@@QEAAXPEAVUFunction@23@PEAX@Z");
    return 1;
}
static int num(void *ptr, int size) {
    int val = 0;
    if (!can_read(ptr, size))
        return -1;
    memcpy(&val, ptr, size);
    return val;
}
static void *obj(void *parent, const wchar_t *key) { return parent ? load(value(parent, key)) : NULL; }
static int call_stat(void *core, void *set, const wchar_t *setname, const wchar_t *field, float *amount,
                     int write) {
    void *prop = property(set, field);
    void *fn = function(core, write ? L"SetAttributeValue" : L"GetCurrentAttributeValue");
    if (!prop || !fn || num(element(prop), 4) != 16 || num(parms(fn), 2) != 60)
        return 0;
    void *a = property(fn, L"Attribute");
    void *v = property(fn, write ? L"NewValue" : L"ReturnValue");
    if (!a || !v || num(offset(a), 4) != 0 || num(element(a), 4) != 56 || num(offset(v), 4) != 56 ||
        num(element(v), 4) != 4)
        return 0;
    wchar_t text[512];
    swprintf(text, 512,
             L"(AttributeName=\"%ls\",Attribute=\"/Script/MinotaurCore.%ls:%ls\",AttributeOwner=\"/Script/"
             L"MinotaurCore.%ls\")",
             field, setname, field, setname);
    _Alignas(16) unsigned char params[64] = {0};
    init(a, params);
    const wchar_t *end = import(a, text, params, core, 0, NULL);
    void *owner = load(cls(set));
    int valid = end && owner && load(params + 16) == prop && load(params + 48) == owner;
    if (valid) {
        if (write)
            memcpy(params + 56, amount, 4);
        event(core, fn, params);
        if (!write)
            memcpy(amount, params + 56, 4);
    }
    destroy(a, params);
    return valid;
}
typedef struct {
    void **data;
    int count, capacity;
} Objects;

typedef struct {
    void *pawn, *core, *flasks, *progression;
} Target;

static int list(void *parent, const wchar_t *key, int max, Objects *out) {
    if (!parent)
        return 0;
    void *field = property(parent, key);
    if (!field || num(element(field), 4) != (int)sizeof(*out))
        return 0;
    void *ptr = value(parent, key);
    if (!can_read(ptr, sizeof(*out)))
        return 0;
    memcpy(out, ptr, sizeof(*out));
    return out->count > 0 && out->count <= max && out->capacity >= out->count &&
           can_read(out->data, (size_t)out->count * sizeof(void *));
}

static void *possessed(void *pc) {
    void *pawn = obj(pc, L"Pawn");
    return pawn && obj(pc, L"AcknowledgedPawn") == pawn && obj(pawn, L"Controller") == pc ? pawn : NULL;
}

static void *resolve(Player role) {
    void *player = first(L"LocalPlayer");
    void *pc = obj(player, L"PlayerController"), *local = possessed(pc);
    if (!local)
        return NULL;
    if (role == VM_LOCAL)
        return local;
    void *w = world(local);
    void *driver = obj(w, L"NetDriver");
    Objects connections;
    if (!driver || obj(driver, L"ServerConnection") || !list(driver, L"ClientConnections", 1, &connections))
        return NULL;
    void *remote = obj(load(connections.data), L"OwningActor");
    if (!remote || remote == pc)
        return NULL;
    void *pawn = possessed(remote);
    return pawn && pawn != local && world(pawn) == w ? pawn : NULL;
}

static int target(Player role, Target *dest) {
    if (!bind() || !game_thread())
        return 0;
    void *pawn = resolve(role);
    void *core = obj(pawn, L"GSCCoreComponent");
    void *asc = obj(pawn, L"AbilitySystemComponent");
    if (!core || !asc || load(outer(core)) != pawn || load(outer(asc)) != pawn)
        return 0;
    Objects sets;
    if (!list(asc, L"SpawnedAttributes", 64, &sets))
        return 0;
    *dest = (Target){.pawn = pawn, .core = core};
    for (int i = 0; i < sets.count; i++) {
        void *set = load(sets.data + i);
        if (!set || load(outer(set)) != pawn)
            continue;
        if (property(set, L"HealingFlasks")) {
            if (dest->flasks)
                return 0;
            dest->flasks = set;
        }
        if (property(set, L"VigorLevel")) {
            if (dest->progression)
                return 0;
            dest->progression = set;
        }
    }
    return dest->flasks && dest->progression;
}

static int get(Target *t, Stats *stats) {
    return call_stat(t->core, t->flasks, L"FlasksAttributeSet", L"HealingFlasks", &stats->flasks, 0) &&
           call_stat(t->core, t->progression, L"CharacterProgressionAttributeSet", L"VigorLevel",
                     &stats->vigor, 0);
}

int read_stats(Player role, Stats *out, void **identity) {
    Target t;
    if (!out || !identity || !target(role, &t) || !get(&t, out))
        return 0;
    *identity = t.pawn;
    return 1;
}

static int valid(const Stats *s) {
    return isfinite(s->flasks) && s->flasks >= 0 && s->flasks <= 99 && s->flasks == (int)s->flasks &&
           isfinite(s->vigor) && s->vigor >= 1 && s->vigor <= 999 && s->vigor == (int)s->vigor;
}

int decode_stats(const uint8_t *bytes, uint32_t length, Stats *out) {
    Stats s;
    if (!out || !snapshot_value(bytes, length, "FlasksAttributeSet::HealingFlasks", &s.flasks) ||
        !snapshot_value(bytes, length, "CharacterProgressionAttributeSet::VigorLevel", &s.vigor) ||
        !valid(&s))
        return 0;
    *out = s;
    return 1;
}

static int set_one(Player role, void *expected, int vigor, float amount) {
    Target t;
    if (!target(role, &t) || t.pawn != expected)
        return 0;
    if (vigor)
        return call_stat(t.core, t.progression, L"CharacterProgressionAttributeSet", L"VigorLevel", &amount,
                         1);
    return call_stat(t.core, t.flasks, L"FlasksAttributeSet", L"HealingFlasks", &amount, 1);
}

int apply_stats(Player role, void *expected, const Stats *desired) {
    Stats original, actual;
    void *current;
    if (!expected || !desired || !valid(desired) || !read_stats(role, &original, &current) ||
        current != expected)
        return 0;
    int flask = original.flasks != desired->flasks;
    int vigor = original.vigor != desired->vigor;
    if ((!flask || set_one(role, expected, 0, desired->flasks)) &&
        (!vigor || set_one(role, expected, 1, desired->vigor)) && read_stats(role, &actual, &current) &&
        current == expected && actual.flasks == desired->flasks && actual.vigor == desired->vigor)
        return 1;
    /* A gameplay rule may clamp the result. Attempt rollback only while
     * the same controller still owns this target. Report any mismatch. */
    if (vigor)
        set_one(role, expected, 1, original.vigor);
    if (flask)
        set_one(role, expected, 0, original.flasks);
    return 0;
}

/* Set selection is by exact class and outer. The same probe instance may
 * belong to either player, so only its class is used to match the ASC list. */
static int capture_pairs(void *pawn, AttrValue *values, uint32_t *count) {
    Objects sets;
    if (!list(obj(pawn, L"AbilitySystemComponent"), L"SpawnedAttributes", 64, &sets))
        return 0;
    *count = 0;
    for (int i = 0; i < ATTR_SET_COUNT; ++i) {
        const AttrSetSpec *type = &g_attr_sets[i];
        void *example = first(type->class_wide);
        if (!example)
            continue;
        void *owner = load(cls(example)), *match = NULL;
        if (!owner)
            return 0;
        for (int j = 0; j < sets.count; ++j) {
            void *s = load(sets.data + j);
            if (!s || load(outer(s)) != pawn || load(cls(s)) != owner)
                continue;
            if (match)
                return 0;
            match = s;
        }
        if (!match)
            continue;
        for (int k = 0; k < type->field_count; ++k) {
            const char *key = type->fields[k].name;
            wchar_t wide[96];
            if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, key, -1, wide, ARRAYSIZE(wide)))
                return 0;
            void *prop = property(match, wide);
            void *data = prop ? value(match, wide) : NULL;
            if (!data || num(element(prop), 4) != 16 || !can_read(data, 16) || *count >= ATTR_MAX_VALUES)
                return 0;
            AttrValue *pair = &values[(*count)++];
            int n = snprintf(pair->key, sizeof(pair->key), "%s.%s", type->class_name, key);
            if (n <= 0 || (size_t)n >= sizeof(pair->key))
                return 0;
            memcpy(&pair->base, (uint8_t *)data + 8, 4);
            memcpy(&pair->current, (uint8_t *)data + 12, 4);
            if (!isfinite(pair->base) || !isfinite(pair->current))
                return 0;
        }
    }
    return *count > 0;
}

/* Consume the engine-owned result before destroying it. No map, transform
 * pointer, or other reference into the result escapes to a later tick. */
static uint8_t *encode_result(const uint8_t *data, const AttrValue *attrs, uint32_t count, uint32_t *size,
                              uint32_t *crc) {
    Objects actor, components, effects;
    memcpy(&actor, data + 0x78, sizeof(actor));
    memcpy(&components, data + 0x88, sizeof(components));
    memcpy(&effects, data + 0xE8, sizeof(effects));
    if (!data[0xF8] || data[0x71] || components.count || effects.count || actor.count < 100 ||
        (uint32_t)actor.count > VMSY_MAX_ACTOR_BYTES || actor.capacity < actor.count ||
        !can_read(actor.data, (size_t)actor.count))
        return NULL;
    SnapshotView view = {.guid = data,
                         .transform = data + 16,
                         .saved_permanently = !!data[0x70],
                         .actor_data = (const uint8_t *)actor.data,
                         .actor_size = (uint32_t)actor.count,
                         .attribute_count = count};
    return encode_character(&view, attrs, size, crc);
}

uint8_t *capture_player(Player role, void *expected, uint32_t *size, uint32_t *crc) {
    Target t;
    if (!size || !crc || !expected || !target(role, &t) || t.pawn != expected)
        return NULL;
    void *sub = first(L"SaveSubsystem");
    void *handler = obj(t.pawn, L"SaveHandlerComponent");
    if (!sub || !handler || load(outer(handler)) != t.pawn || load(outer(sub)) != world(t.pawn))
        return NULL;
    void *fn = function(sub, L"GetObjectSaveData");
    if (!fn)
        return NULL;
    void *component = property(fn, L"SaveComponent");
    void *data = property(fn, L"Data");
    void *ret = property(fn, L"ReturnValue");
    int n = num(parms(fn), 2);
    if (!component || !data || !ret || num(offset(component), 4) != 0 || num(element(component), 4) != 8 ||
        num(offset(data), 4) != 16 || num(element(data), 4) != 256 || num(offset(ret), 4) != 272 ||
        num(element(ret), 4) != 1 || n < 273 || n > BLOB_SIZE)
        return NULL;
    AttrValue attrs[ATTR_MAX_VALUES];
    uint32_t count;
    if (!capture_pairs(t.pawn, attrs, &count) || resolve(role) != expected)
        return NULL;
    _Alignas(16) uint8_t params[BLOB_SIZE] = {0};
    init(data, params + 16);
    memcpy(params, &handler, sizeof(handler));
    event(sub, fn, params);
    uint8_t *encoded = params[272] ? encode_result(params + 16, attrs, count, size, crc) : NULL;
    destroy(data, params + 16);
    return encoded;
}
