#ifndef VMCOOP_GVAS_H
#define VMCOOP_GVAS_H
#include "../../vmsync/codec.h"

#define MAX_SAVE_BYTES (64u * 1024u * 1024u)
#define MAX_INVENTORY_BYTES (1024u * 1024u)

typedef struct Bytes {
    const uint8_t *p;
    uint32_t n;
} Bytes;

typedef struct Character {
    SnapshotView source;
    uint8_t guid[16];
    double transform[12];
    AttrValue attributes[ATTR_MAX_VALUES];
    Bytes inventory;
    uint32_t build;
    uint32_t ambiguous;
} Character;

int selected_slot(Bytes registry, uint32_t *id);
int read_character(Bytes save, Character *out);
int export_profile(const WCHAR *profile);
#endif
