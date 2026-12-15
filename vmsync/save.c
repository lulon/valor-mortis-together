#include "mod.h"
#include <string.h>

unsigned char g_blob[BLOB_SIZE] = {0};
/* ============================================================
 * Capture: call GetPlayerSaveData on SaveSubsystem
 * ============================================================ */
void capture() {
    if (!g_savesubsys || !g_savehandler || !g_fnGetObject) {
        log_line("capture: missing subsystem, SaveHandler, or GetObjectSaveData\n");
        return;
    }
    unsigned char params[BLOB_SIZE] = {0};
    *(void**)params = g_savehandler;
    pProcessEvent(g_savesubsys, g_fnGetObject, params);
    memcpy(g_blob, params + 0x10, 0x100);
    uint8_t has = g_blob[0xF8];
    uint32_t actor_data_num = *(uint32_t*)(g_blob + 0x78 + 0x08);
    log_line("capture: GetObjectSaveData return=%u bHasSaveData=%d ActorData.Num=%u\n",
             params[0x110], has, actor_data_num);

    uint32_t attr_data_num = *(uint32_t*)((uintptr_t)g_blob + 0x98 + 0x08);
    log_line("capture: AttributeData.Num=%u\n", attr_data_num);
    double* transform = (double*)(g_blob + 0x10);
    log_line("capture: Transform quat=(%.4f,%.4f,%.4f,%.4f) pos=(%.2f,%.2f,%.2f) scale=(%.4f,%.4f,%.4f)\n",
             transform[0], transform[1], transform[2], transform[3],
             transform[4], transform[5], transform[6],
             transform[8], transform[9], transform[10]);
}

/* ============================================================
 * Apply the SaveHandler's TryLoadData and then the captured blob through
 * PostLoadActorData. The flask/HP test verified this combined path only.
 * ============================================================ */
void apply() {
    log_line("apply disabled: captured Transform layout is not validated; restore calls skipped\n");
}

