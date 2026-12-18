#include "gvas.h"
#include "../../vmsync/attribute_defs.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* UE 5.7 tagged saves. Keep every parse inside the enclosing property's size.
 * The outer save can also contain ActorData for thousands of world actors. */
typedef struct Field {
    const char *name;
    const char *type;
    const char *inner;
    Bytes data;
    uint8_t flags;
} Field;

static const uint8_t *take(Bytes *s, uint32_t n) {
    if (n > s->n) return NULL;
    const uint8_t *p = s->p;
    s->p += n;
    s->n -= n;
    return p;
}

static int number(Bytes *s, uint32_t *out) {
    const uint8_t *p = take(s, sizeof(*out));
    if (!p) return 0;
    memcpy(out, p, sizeof(*out));
    return 1;
}

static const char *name(Bytes *s) {
    uint32_t n;
    if (!number(s, &n) || n < 2 || n > 256) return NULL;
    const char *text = (const char *)take(s, n);
    if (!text || text[n - 1] || memchr(text, 0, n - 1)) return NULL;
    return text;
}

static int header(Bytes *s, const char *type, uint32_t *build) {
    static const uint8_t prefix[] = {
        'G','V','A','S',3,0,0,0,10,2,0,0,250,3,0,0,5,0,7,0,3,0
    };
    const uint8_t *p = take(s, sizeof(prefix));
    uint32_t version, count;
    if (!p || memcmp(p, prefix, sizeof(prefix)) || !number(s, build)) return 0;
    *build &= 0x7fffffffu;
    if (*build != 36765 && *build != 37147) return 0;
    if (!name(s) || !number(s, &version) || version != 3 ||
        !number(s, &count) || count > 4096 || !take(s, count * 20)) return 0;
    const char *root = name(s);
    p = take(s, 1);
    return root && !strcmp(root, type) && p && *p == 0;
}

static int property(Bytes *s, Field *field, const char *key) {
    uint32_t nodes = 1, children, size;
    const char *type = NULL, *inner = NULL;
    for (unsigned i = 0; nodes; ++i) {
        const char *part = name(s);
        if (!part || i >= 32 || !number(s, &children) || children > 16) return 0;
        if (i == 0) type = part;
        if (i == 1) inner = part;
        nodes = nodes - 1 + children;
    }
    if (!number(s, &size)) return 0;
    const uint8_t *flags = take(s, 1);
    if (!flags || (*flags != 0 && *flags != 8 && *flags != 16)) return 0;
    const uint8_t *value = take(s, size);
    if (!value) return 0;
    *field = (Field){key, type, inner, {value, size}, *flags};
    return 1;
}

/* Unrequested properties are skipped by length, never by substring search. */
static int fields(Bytes s, Field *wanted, int count, int root) {
    for (unsigned i = 0; i < 4096; ++i) {
        const char *key = name(&s);
        if (!key) return 0;
        if (!strcmp(key, "None")) {
            uint32_t tail;
            return root ? (number(&s, &tail) && !tail && !s.n) : !s.n;
        }
        Field value;
        if (!property(&s, &value, key)) return 0;
        for (int j = 0; j < count; ++j) {
            Field *f = &wanted[j];
            if (strcmp(key, f->name)) continue;
            if (f->data.p || strcmp(value.type, f->type) ||
                (f->inner && (!value.inner || strcmp(value.inner, f->inner)))) return 0;
            *f = value;
        }
    }
    return 0;
}

int selected_slot(Bytes registry, uint32_t *id) {
    uint32_t build;
    Field selected = {.name="SelectedSlotID", .type="IntProperty"};
    return header(&registry, "/Script/MinotaurCore.SaveSlotRegistry", &build) &&
           fields(registry, &selected, 1, 1) && selected.data.n == 4 &&
           number(&selected.data, id) && *id <= 999;
}

static int transform(Bytes data, double *out) {
    Field f[] = {
        {.name="Rotation", .type="StructProperty", .inner="Quat"},
        {.name="Translation", .type="StructProperty", .inner="Vector"},
        {.name="Scale3D", .type="StructProperty", .inner="Vector"}
    };
    out[3] = out[8] = out[9] = out[10] = 1;
    if (!data.p) return 1;
    if (!fields(data, f, 3, 0)) return 0;
    for (int i = 0; i < 3; ++i) {
        if (!f[i].data.p) continue;
        if (f[i].data.n != (i == 0 ? 32u : 24u)) return 0;
        memcpy(out + i * 4, f[i].data.p, f[i].data.n);
    }
    for (int i = 0; i < 12; ++i) if (!isfinite(out[i])) return 0;
    return 1;
}

static int attributes(Bytes data, Character *out) {
    uint32_t removed, count;
    if (!number(&data, &removed) || removed || !number(&data, &count) ||
        !count || count > ATTR_MAX_VALUES) return 0;
    const char *seen[ATTR_MAX_VALUES];
    unsigned required = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const char *key = name(&data);
        const uint8_t *value = take(&data, 4);
        if (!key || !value) return 0;
        for (uint32_t k = 0; k < i; ++k) if (!strcmp(key, seen[k])) return 0;
        seen[i] = key;
        float v;
        memcpy(&v, value, sizeof(v));
        if (!isfinite(v)) return 0;
        const char *owner = NULL;
        unsigned matches = 0;
        for (int j = 0; j < ATTR_SET_COUNT; ++j) {
            const AttrSetSpec *set = &g_attr_sets[j];
            for (int k = 0; k < set->field_count; ++k) {
                if (strcmp(set->fields[k].name, key)) continue;
                owner = set->class_name;
                ++matches;
            }
        }
        if (!matches) return 0;
        /* The save drops set names. Never assign a shared key to both sets. */
        if (matches > 1) {
            ++out->ambiguous;
            continue;
        }
        if (!strcmp(key, "HealingFlasks")) required |= 1;
        if (!strcmp(key, "VigorLevel")) required |= 2;
        if (!strcmp(key, "PlayerCharacterLevel")) required |= 4;
        AttrValue *a = &out->attributes[out->source.attribute_count++];
        int n = snprintf(a->key, sizeof(a->key), "%s.%s", owner, key);
        if (n <= 0 || (size_t)n >= sizeof(a->key)) return 0;
        a->base = a->current = v;
    }
    return !data.n && required == 7;
}

static int byte_array(Bytes array, const uint8_t **data, uint32_t *size, uint32_t max) {
    if (!number(&array, size) || *size != array.n || *size > max) return 0;
    *data = array.p;
    return 1;
}

int read_character(Bytes save, Character *out) {
    Field root[] = {
        {.name="PlayerData", .type="StructProperty", .inner="SerializedSaveData"},
        {.name="InventoryData", .type="StructProperty", .inner="InventorySaveData"}
    };
    Field f[] = {
        {.name="Transform", .type="StructProperty", .inner="Transform"},
        {.name="bSavedPermanently", .type="BoolProperty"},
        {.name="ActorData", .type="ArrayProperty", .inner="ByteProperty"},
        {.name="AttributeData", .type="MapProperty", .inner="StrProperty"},
        {.name="ActiveEffectsData", .type="ArrayProperty", .inner="StructProperty"},
        {.name="bHasSaveData", .type="BoolProperty"},
        {.name="ID", .type="StructProperty", .inner="Guid"},
        {.name="bDataSavedWithCompression", .type="BoolProperty"},
        {.name="ComponentData", .type="ArrayProperty", .inner="StructProperty"}
    };
    memset(out, 0, sizeof(*out));
    SnapshotView *c = &out->source;
    if (!header(&save, "/Script/MinotaurCore.MTSaveGame", &out->build) ||
        !fields(save, root, 2, 1) || !root[0].data.p ||
        !fields(root[0].data, f, 9, 0) || f[5].flags != 16 || f[7].flags == 16 ||
        !transform(f[0].data, out->transform) ||
        !byte_array(f[2].data, &c->actor_data, &c->actor_size, VMSY_MAX_ACTOR_BYTES) ||
        c->actor_size < 100 || !attributes(f[3].data, out) ||
        root[1].data.n > MAX_INVENTORY_BYTES) return 0;
    /* V1 cannot encode an array of tagged effect or component structures. */
    uint32_t count;
    if (f[4].data.p && (!number(&f[4].data, &count) || count || f[4].data.n)) return 0;
    if (f[8].data.p && (!number(&f[8].data, &count) || count || f[8].data.n)) return 0;
    if (f[6].data.p) {
        if (f[6].data.n != sizeof(out->guid)) return 0;
        memcpy(out->guid, f[6].data.p, sizeof(out->guid));
    }
    c->guid = out->guid;
    c->transform = (const uint8_t *)out->transform;
    c->saved_permanently = f[1].flags == 16;
    out->inventory = root[1].data;
    return 1;
}
