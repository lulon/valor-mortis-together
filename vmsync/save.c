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
    if (!g_pawn) {
        log_line("apply: missing pawn\n");
        return;
    }

    log_line("apply: trying restore paths...\n");

    /* PATH 1: SaveHandlerComponent::TryLoadData(bool bLoadDefaultData) */
    if (g_savehandler && g_fnTryLoadData) {
        log_line("apply: calling TryLoadData on SaveHandlerComponent...\n");
        unsigned char params[8] = {0};
        *(uint8_t*)params = 0;
        pProcessEvent(g_savehandler, g_fnTryLoadData, params);
        log_line("apply: TryLoadData returned\n");
    } else {
        log_line("apply: TryLoadData not available (saveH=%p fn=%p)\n", g_savehandler, g_fnTryLoadData);
    }

    /* Apply the captured actor save blob. */
    if (g_fnPostLoad) {
        log_line("apply: calling PostLoadActorData on pawn...\n");
        pProcessEvent(g_pawn, g_fnPostLoad, g_blob);
        log_line("apply: PostLoadActorData returned\n");
    }

    log_line("apply done\n");
}

