#include "mod.h"

static int game_window_is_foreground(void) {
    HWND foreground = GetForegroundWindow();
    if (!foreground) return 0;
    DWORD pid = 0;
    GetWindowThreadProcessId(foreground, &pid);
    return pid == GetCurrentProcessId();
}

/* ============================================================
 * Worker thread
 * ============================================================ */
DWORD WINAPI worker(LPVOID arg) {
    (void)arg;

    unsigned char* guard = (unsigned char*)(gBase + GUARD_RVA);
    for (int i = 0; i < 200; ++i) {
        if (readable(guard, 8) &&
            guard[0]==0x4C && guard[1]==0x8B && guard[2]==0xDC &&
            guard[3]==0x55 && guard[4]==0x53 && guard[5]==0x41 && guard[6]==0x56 && guard[7]==0x49) {
            break;
        }
        Sleep(50);
    }

    for (int i = 0; i < 200; ++i) {
        uintptr_t G = gBase + RVA_GUOBJECTARRAY;
        int n = object_count();
        if (n >= 2000 && n <= 5000000) break;
        Sleep(50);
    }

    resolve_fname_indices();
    /* A component may occur earlier than its owner in GUObjectArray. If the
     * first pass finds the pawn late in the scan, a later pass is required to
     * bind its SaveHandlerComponent and ASC. Capture requires the SaveHandler. */
    for (int i = 0; i < 240 && (!g_engine || !g_savesubsys || !g_pawn || !g_savehandler); ++i) {
        resolve_ids();
        if ((!g_engine || !g_savesubsys || !g_pawn || !g_savehandler) && (i % 10) == 0) {
            log_line("waiting for live objects: attempt=%d objects=%d engine=%p subsystem=%p pawn=%p saveH=%p\n",
                     i + 1, object_count(), g_engine, g_savesubsys, g_pawn, g_savehandler);
        }
        if (!g_engine || !g_savesubsys || !g_pawn || !g_savehandler) Sleep(1000);
    }

    if (!g_engine || !g_savesubsys || !g_pawn || !g_savehandler) {
        log_line("ERROR: required live engine, subsystem, pawn or SaveHandler not found; capture hook disabled\n");
        return 0;
    }

    log_line("resolved runtime objects: subsystem=%p pawn=%p saveH=%p asc=%p fnGP=%p fnGO=%p fnPL=%p fnTry=%p fnSet=%p\n",
             g_savesubsys, g_pawn, g_savehandler, g_asc,
             g_fnGetPlayer, g_fnGetObject, g_fnPostLoad, g_fnTryLoadData,
             g_fnSetNumericAttrBase);

    if (!install_game_thread_hook()) {
        log_line("ERROR: EngineTick hook failed; UObject save hotkeys disabled\n");
        return 0;
    }
    log_line("startup capture disabled for repeat-call isolation; press F7 for one capture\n");

    BYTE prevF7=0, prevF8=0, prevF10=0;
    for (;;) {
        int focused = game_window_is_foreground();
        BYTE f7 = focused && (GetAsyncKeyState(VK_F7) & 0x8000) ? 1 : 0;
        BYTE f8 = focused && (GetAsyncKeyState(VK_F8) & 0x8000) ? 1 : 0;
        BYTE f10 = focused && (GetAsyncKeyState(VK_F10) & 0x8000) ? 1 : 0;

        if (f7 && !prevF7) queue_request(1);
        if (f8 && !prevF8) queue_request(2);
        if (f10 && !prevF10) break;

        prevF7 = f7; prevF8 = f8; prevF10 = f10;
        Sleep(16);
    }

    log_line("worker exit\n");
    return 0;
}

/* ============================================================
 * DllMain — pin module so UE4SS doesn't FreeLibrary it
 * ============================================================ */
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r) {
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        HMODULE hm = 0;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                           (LPCWSTR)&DllMain, &hm);
        gBase = (uint64_t)GetModuleHandleA(NULL);
        log_line("DllMain attach, base=0x%llx\n", gBase);
        CreateThread(NULL, 0, worker, NULL, 0, NULL);
    }
    return TRUE;
}
