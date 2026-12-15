#include "mod.h"
#include <string.h>

unsigned char g_blob[BLOB_SIZE] = {0};
/* ============================================================
 * Capture: call GetPlayerSaveData on SaveSubsystem
 * ============================================================ */
void capture() {
    if (!g_savesubsys || !g_fnGetPlayer) {
        log_line("capture: missing subsys or fn\n");
        return;
    }
    memset(g_blob, 0, BLOB_SIZE);
    pProcessEvent(g_savesubsys, g_fnGetPlayer, g_blob);
    uint8_t has = g_blob[0xF8];
    uint32_t actor_data_num = *(uint32_t*)(g_blob + 0x78 + 0x08);
    log_line("capture: bHasSaveData=%d ActorData.Num=%u\n", has, actor_data_num);

    uint32_t attr_data_num = *(uint32_t*)((uintptr_t)g_blob + 0x98 + 0x08);
    log_line("capture: AttributeData.Num=%u\n", attr_data_num);
}

/* ============================================================
 * Apply the SaveHandler's TryLoadData and then the captured blob through
 * PostLoadActorData. The flask/HP test verified this combined path only.
 * ============================================================ */
void apply() {
    log_line("apply disabled: captured Transform layout is not validated; restore calls skipped\n");
}

