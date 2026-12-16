#include "mod.h"
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
typedef void (*ProcessEvent_t)(void*, void*, void*);

typedef struct QueueItem { SLIST_ENTRY entry; int operation; } QueueItem;
enum { QUEUE_CAPTURE = 1, QUEUE_APPLY = 2 };
typedef void (*GameEngineTick_t)(void*, float, bool);
static SLIST_HEADER g_queue;
static volatile LONG g_queue_ready = 0;
static volatile LONG g_queue_pending = 0;
static GameEngineTick_t g_original_engine_tick = 0;

static void drain_game_queue(void) {
    PSLIST_ENTRY entry = InterlockedFlushSList(&g_queue);
    InterlockedExchange(&g_queue_pending, 0);
    while (entry) {
        QueueItem* item = CONTAINING_RECORD(entry, QueueItem, entry);
        entry = entry->Next;
        if (item->operation == QUEUE_CAPTURE) {
            log_line("game-thread queue: capture request\n");
            capture();
        } else if (item->operation == QUEUE_APPLY) {
            log_line("game-thread queue: apply request\n");
            apply();
        }
        HeapFree(GetProcessHeap(), 0, item);
    }
}

static void game_engine_tick_detour(void* engine, float delta_seconds, bool idle_mode) {
    g_original_engine_tick(engine, delta_seconds, idle_mode);
    if (InterlockedCompareExchange(&g_queue_pending, 0, 0)) drain_game_queue();
}

void queue_request(int operation) {
    QueueItem* item = (QueueItem*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*item));
    if (!item || !InterlockedCompareExchange(&g_queue_ready, 0, 0)) {
        if (item) HeapFree(GetProcessHeap(), 0, item);
        log_line("game-thread queue: rejected request op=%d\n", operation);
        return;
    }
    item->operation = operation;
    InterlockedPushEntrySList(&g_queue, &item->entry);
    InterlockedExchange(&g_queue_pending, 1);
}

int install_game_thread_hook(void) {
    if (!readable(g_engine, sizeof(void*))) return 0;
    uintptr_t* vtable = *(uintptr_t**)g_engine;
    if (!readable(vtable, 0x100 * sizeof(void*))) return 0;
    InitializeSListHead(&g_queue);
    uintptr_t target = gBase + RVA_GAMEENGINE_TICK;
    for (int i = 0; i < 0x100; ++i) {
        if (vtable[i] != target) continue;
        DWORD old_protection;
        if (!VirtualProtect(&vtable[i], sizeof(void*), PAGE_EXECUTE_READWRITE, &old_protection)) return 0;
        g_original_engine_tick = (GameEngineTick_t)vtable[i];
        vtable[i] = (uintptr_t)&game_engine_tick_detour;
        FlushInstructionCache(GetCurrentProcess(), &vtable[i], sizeof(void*));
        VirtualProtect(&vtable[i], sizeof(void*), old_protection, &old_protection);
        InterlockedExchange(&g_queue_ready, 1);
        log_line("EngineTick post-hook installed index=%d slot=%p original=%p detour=%p\n",
                 i, &vtable[i], g_original_engine_tick, &game_engine_tick_detour);
        return 1;
    }
    log_line("ERROR: EngineTick RVA not found in GameEngine vtable[0..255]\n");
    return 0;
}

/* ============================================================
 * Target class/function names to resolve via FName constructor
 * ============================================================ */
static const wchar_t* TARGET_BP_PlayerCharacter_C    = L"BP_PlayerCharacter_C";
static const wchar_t* TARGET_SaveSubsystem           = L"SaveSubsystem";
static const wchar_t* TARGET_GameEngine              = L"GameEngine";
static const wchar_t* TARGET_SaveHandlerComponent    = L"SaveHandlerComponent";
static const wchar_t* TARGET_MTAbilitySystemComponent = L"MTAbilitySystemComponent";
static const wchar_t* TARGET_PlayerCharacter         = L"PlayerCharacter";
static const wchar_t* TARGET_Function                = L"Function";
static const wchar_t* TARGET_GetPlayerSaveData       = L"GetPlayerSaveData";
static const wchar_t* TARGET_GetObjectSaveData       = L"GetObjectSaveData";
static const wchar_t* TARGET_PostLoadActorData       = L"PostLoadActorData";
static const wchar_t* TARGET_TryLoadData             = L"TryLoadData";
static const wchar_t* TARGET_SetNumericAttributeBase = L"SetNumericAttributeBase";

/* ============================================================
 * Resolved FName indices (filled at startup)
 * ============================================================ */
static int g_id_BP_PlayerCharacter_C = 0;
static int g_id_SaveSubsystem = 0;
static int g_id_GameEngine = 0;
static int g_id_SaveHandlerComponent = 0;
static int g_id_MTAbilitySystemComponent = 0;
static int g_id_PlayerCharacter = 0;
static int g_id_Function = 0;
static int g_id_GetPlayerSaveData = 0;
static int g_id_GetObjectSaveData = 0;
static int g_id_PostLoadActorData = 0;
static int g_id_TryLoadData = 0;
static int g_id_SetNumericAttributeBase = 0;
static int g_slot_SaveSubsystem = -1;
static int g_slot_Pawn = -1;
static int g_slot_SaveHandler = -1;
static int g_slot_ASC = -1;
static int g_slot_GetObject = -1;
static int g_slot_PostLoad = -1;
static int g_slot_TryLoad = -1;
static volatile LONG g_runtime_refresh_requested = 0;
static volatile LONG g_runtime_refresh_in_progress = 0;

/* ============================================================
 * Helpers
 * ============================================================ */

static inline uint32_t DW(uintptr_t a) { return *(uint32_t*)a; }
static inline uint64_t QW(uintptr_t a) { return *(uint64_t*)a; }

int readable(void* p, size_t n) {
    if (!p) return 0;
    uintptr_t cursor = (uintptr_t)p;
    size_t remaining = n;
    while (remaining) {
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery((void*)cursor, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT)
            return 0;
        DWORD protection = mbi.Protect & 0xFF;
        if ((mbi.Protect & PAGE_GUARD) || protection == PAGE_NOACCESS ||
            protection == PAGE_EXECUTE) return 0;
        uintptr_t region_start = (uintptr_t)mbi.BaseAddress;
        uintptr_t region_end = region_start + mbi.RegionSize;
        if (cursor < region_start || region_end <= cursor) return 0;
        size_t available = (size_t)(region_end - cursor);
        if (available >= remaining) return 1;
        remaining -= available;
        cursor = region_end;
    }
    return 1;
}

/* ============================================================
 * FName constructor: returns FName (u64[2]), index in [0]
 * Third param: FNAME_Find = 0 (find an existing name)
 * ============================================================ */
typedef void (*NameCtor_t)(uint64_t*, const wchar_t*, int);
static NameCtor_t pNameCtor = 0;

static int name_id(const wchar_t* s) {
    uint64_t fn[2] = {0};
    if (pNameCtor) pNameCtor(fn, s, 0);  /* FNAME_Find = 0 */
    return (int)(uint32_t)fn[0];
}

int lookup_name_id(const wchar_t* s) { return name_id(s); }

/* ============================================================
 * Object array walk (stride 0x18, object at +0x08 verified)
 * ============================================================ */

void* obj_at(int i) {
    if (!gBase) return 0;
    uintptr_t G = gBase + RVA_GUOBJECTARRAY;
    int n = DW(G + 0x24);
    if (i < 0 || i >= n) return 0;
    uintptr_t chunks = QW(G + 0x10);
    if (!chunks) return 0;
    uintptr_t chunk = QW(chunks + (uintptr_t)(i / 65536) * 8);
    if (!chunk) return 0;
    uintptr_t item = chunk + ITEM_OBJOFF + (uintptr_t)(i % 65536) * ITEM_STRIDE;
    /* This is an engine-owned FUObjectItem slot; checking each slot with
     * VirtualQuery made a full scan take tens of seconds. Validate the UObject
     * pointer before dereferencing it in the caller instead. */
    return (void*)QW(item);
}

/* FName comparison indices are not UObject array indices. Read the name from
 * the object's actual UClass pointer instead of passing the FName to obj_at. */
int cls_name_idx(void* o) {
    if (!readable(o, 0x18)) return -1;
    void* c = *(void**)((char*)o + 0x10);
    if (!readable(c, 0x1C)) return -1;
    return *(int*)((char*)c + 0x18);
}

int object_count(void) {
    uintptr_t G = gBase + RVA_GUOBJECTARRAY;
    if (!readable((void*)(G + 0x24), sizeof(uint32_t))) return 0;
    int n = (int)DW(G + 0x24);
    return n > 0 && n <= 5000000 ? n : 0;
}

int nm_idx(void* o) {
    if (!readable((char*)o + 0x18, 4)) return -1;
    return *(int*)((char*)o + 0x18);
}

/* ============================================================
 * Resolve all FName indices using constructor
 * ============================================================ */
void resolve_fname_indices() {
    pNameCtor = (NameCtor_t)(gBase + RVA_FNAME_CTOR_WCH);

    g_id_BP_PlayerCharacter_C    = name_id(TARGET_BP_PlayerCharacter_C);
    g_id_SaveSubsystem           = name_id(TARGET_SaveSubsystem);
    g_id_GameEngine              = name_id(TARGET_GameEngine);
    g_id_SaveHandlerComponent    = name_id(TARGET_SaveHandlerComponent);
    g_id_MTAbilitySystemComponent = name_id(TARGET_MTAbilitySystemComponent);
    g_id_PlayerCharacter         = name_id(TARGET_PlayerCharacter);
    g_id_Function                = name_id(TARGET_Function);
    g_id_GetPlayerSaveData       = name_id(TARGET_GetPlayerSaveData);
    g_id_GetObjectSaveData       = name_id(TARGET_GetObjectSaveData);
    g_id_PostLoadActorData       = name_id(TARGET_PostLoadActorData);
    g_id_TryLoadData             = name_id(TARGET_TryLoadData);
    g_id_SetNumericAttributeBase = name_id(TARGET_SetNumericAttributeBase);

    log_line("FName indices: BP_PlayerChar_C=%d SaveSubsys=%d SaveHandler=%d MTASC=%d PlayerChar=%d\n",
             g_id_BP_PlayerCharacter_C, g_id_SaveSubsystem, g_id_SaveHandlerComponent,
             g_id_MTAbilitySystemComponent, g_id_PlayerCharacter);
    log_line("FName indices: Function=%d GetPlayer=%d GetObject=%d PostLoad=%d TryLoad=%d SetNumeric=%d\n",
             g_id_Function, g_id_GetPlayerSaveData, g_id_GetObjectSaveData, g_id_PostLoadActorData,
             g_id_TryLoadData, g_id_SetNumericAttributeBase);
    attributes_init();
    if (g_id_BP_PlayerCharacter_C <= 0 || g_id_SaveSubsystem <= 0 ||
        g_id_Function <= 0 || g_id_GetPlayerSaveData <= 0 ||
        g_id_PostLoadActorData <= 0) {
        log_line("ERROR: one or more required FName indices are invalid; resolver will not run\n");
    }
}

/* ============================================================
 * Resolve all pointers using cached FName indices
 * ============================================================ */
void resolve_ids() {
    pProcessEvent = (ProcessEvent_t)(gBase + RVA_PROCESSEVENT);

    int count = object_count();
    for (int i = 0; i < count; ++i) {
        void* o = obj_at(i);
        if (!o) continue; /* GUObjectArray contains holes; they are not the end. */
        if (!readable(o, 0x20)) continue;

        int cls_name = cls_name_idx(o);
        attributes_resolve(o, i, cls_name, g_pawn);

        /* USaveSubsystem live instance. Ignore the CDO/archetype: its class
         * matches too, but its save maps are not the world subsystem's data. */
        if (cls_name == g_id_SaveSubsystem) {
            uint8_t flags = *(uint8_t*)((char*)o + 0x08);
            if (!g_savesubsys && (flags & 0x30) == 0) {
                g_savesubsys = o;
                g_slot_SaveSubsystem = i;
                log_line("SaveSubsystem live instance @ %p (flags=%02x outer=%p)\n",
                         o, flags, *(void**)((char*)o + 0x20));
            }
        }
        if (cls_name == g_id_GameEngine && !g_engine) {
            uint8_t flags = *(uint8_t*)((char*)o + 0x08);
            if ((flags & 0x30) == 0) {
                g_engine = o;
                log_line("GameEngine live instance @ %p (flags=%02x)\n", o, flags);
            }
        }

        /* Live pawn: BP_PlayerCharacter_C, not CDO */
        if (cls_name == g_id_BP_PlayerCharacter_C) {
            uint8_t flags = 0;
            if (readable((char*)o + 0x08, 1)) flags = *(uint8_t*)((char*)o + 0x08);
            if ((flags & 0x30) == 0) {
                if (!g_pawn) {
                    g_pawn = o;
                    g_slot_Pawn = i;
                    log_line("Live pawn @ %p (flags=%02x)\n", o, flags);
                }
            }
        }

        /* SaveHandlerComponent on pawn */
        if (cls_name == g_id_SaveHandlerComponent) {
            void* outer = *(void**)((char*)o + 0x20);
            if (outer == g_pawn) {
                if (!g_savehandler) {
                    g_savehandler = o;
                    g_slot_SaveHandler = i;
                    log_line("SaveHandlerComponent @ %p\n", o);
                }
            }
        }

        /* MTAbilitySystemComponent on pawn */
        if (cls_name == g_id_MTAbilitySystemComponent) {
            void* outer = *(void**)((char*)o + 0x20);
            if (outer == g_pawn) {
                if (!g_asc) {
                    g_asc = o;
                    g_slot_ASC = i;
                    log_line("MTAbilitySystemComponent @ %p\n", o);
                }
            }
        }

        /* UFunction objects */
        if (cls_name == g_id_Function) {
            int fn_nm = nm_idx(o);
            void* outer = *(void**)((char*)o + 0x20);
            if (!outer || !readable(outer, 0x1C)) continue;
            int outer_nm = nm_idx(outer);

            if (fn_nm == g_id_GetPlayerSaveData && outer_nm == g_id_SaveSubsystem) {
                if (!g_fnGetPlayer) {
                    g_fnGetPlayer = o;
                    log_line("GetPlayerSaveData fn @ %p\n", o);
                }
            }
            if (fn_nm == g_id_GetObjectSaveData && outer_nm == g_id_SaveSubsystem) {
                if (!g_fnGetObject) {
                    g_fnGetObject = o;
                    g_slot_GetObject = i;
                    log_line("GetObjectSaveData fn @ %p\n", o);
                }
            }
            if (fn_nm == g_id_PostLoadActorData && outer_nm == g_id_PlayerCharacter) {
                if (!g_fnPostLoad) {
                    g_fnPostLoad = o;
                    g_slot_PostLoad = i;
                    log_line("PostLoadActorData fn @ %p\n", o);
                }
            }
            if (fn_nm == g_id_TryLoadData && outer_nm == g_id_SaveHandlerComponent) {
                if (!g_fnTryLoadData) {
                    g_fnTryLoadData = o;
                    g_slot_TryLoad = i;
                    log_line("TryLoadData fn @ %p\n", o);
                }
            }
            if (fn_nm == g_id_SetNumericAttributeBase && outer_nm == g_id_MTAbilitySystemComponent) {
                if (!g_fnSetNumericAttrBase) {
                    g_fnSetNumericAttrBase = o;
                    log_line("SetNumericAttributeBase fn @ %p\n", o);
                }
            }
        }
    }

}

static int slot_still_matches(const char* label, int slot, void* object, int expected_class) {
    void* current = slot >= 0 ? obj_at(slot) : 0;
    int actual_class = object ? cls_name_idx(object) : -1;
    int valid = slot >= 0 && object && current == object && actual_class == expected_class;
    if (!valid) {
        log_line("capture: stale %s slot=%d cached=%p current=%p class=%d expectedClass=%d\n",
                 label, slot, object, current, actual_class, expected_class);
    }
    return valid;
}

int refresh_runtime_objects() {
    if (InterlockedCompareExchange(&g_runtime_refresh_in_progress, 0, 0)) return 0;
    int valid = slot_still_matches("SaveSubsystem", g_slot_SaveSubsystem, g_savesubsys, g_id_SaveSubsystem) &&
                slot_still_matches("pawn", g_slot_Pawn, g_pawn, g_id_BP_PlayerCharacter_C) &&
                slot_still_matches("SaveHandler", g_slot_SaveHandler, g_savehandler, g_id_SaveHandlerComponent) &&
                slot_still_matches("GetObjectSaveData", g_slot_GetObject, g_fnGetObject, g_id_Function);
    if (valid && !attributes_validate()) valid = 0;
    if (valid) {
        valid = *(void**)((char*)g_savehandler + 0x20) == g_pawn &&
                nm_idx(g_fnGetObject) == g_id_GetObjectSaveData;
    }
    if (!valid) {
        log_line("capture: cached UObject validation failed; requesting worker-thread refresh\n");
        InterlockedExchange(&g_runtime_refresh_requested, 1);
    }
    return valid;
}

int take_runtime_refresh_request(void) {
    if (InterlockedCompareExchange(&g_runtime_refresh_requested, 0, 1) != 1) return 0;
    InterlockedExchange(&g_runtime_refresh_in_progress, 1);
    return 1;
}

void reset_runtime_objects_for_refresh(void) {
    g_savesubsys = 0;
    g_fnGetPlayer = 0;
    g_fnGetObject = 0;
    g_fnPostLoad = 0;
    g_pawn = 0;
    g_savehandler = 0;
    g_fnTryLoadData = 0;
    g_asc = 0;
    g_fnSetNumericAttrBase = 0;
    g_slot_SaveSubsystem = -1;
    g_slot_Pawn = -1;
    g_slot_SaveHandler = -1;
    g_slot_ASC = -1;
    g_slot_GetObject = -1;
    g_slot_PostLoad = -1;
    g_slot_TryLoad = -1;
    attributes_reset();
}

void complete_runtime_refresh(void) {
    InterlockedExchange(&g_runtime_refresh_in_progress, 0);
}




