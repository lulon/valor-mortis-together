#include "mod.h"
#include <string.h>

static int game_window_is_foreground(void) {
    HWND foreground = GetForegroundWindow();
    if (!foreground) return 0;
    DWORD pid = 0;
    GetWindowThreadProcessId(foreground, &pid);
    return pid == GetCurrentProcessId();
}

static void refresh_runtime_objects_on_worker(void) {
    log_line("worker: starting background UObject refresh\n");
    reset_runtime_objects_for_refresh();
    int ready = 0;
    for (int attempt = 0; attempt < 30; ++attempt) {
        resolve_ids();
        if (g_engine && g_savesubsys && g_pawn && g_savehandler && g_fnGetObject) {
            ready = 1;
            break;
        }
        if ((attempt % 5) == 0) {
            log_line("worker: refresh progress attempt=%d objects=%d engine=%p subsystem=%p pawn=%p saveH=%p fnGO=%p\n",
                     attempt + 1, object_count(), g_engine, g_savesubsys, g_pawn, g_savehandler, g_fnGetObject);
        }
        Sleep(1000);
    }
    complete_runtime_refresh();
    if (!ready) {
        log_line("worker: background refresh failed; capture remains disabled until next F7\n");
        return;
    }
    log_line("worker: background refresh resolved live objects; retrying skipped capture\n");
    queue_request(1);
}

/* ============================================================
 * Worker thread
 * ============================================================ */
DWORD WINAPI worker(LPVOID arg) {
    (void)arg;

    if (!supported_executable()) {
        log_line("sync disabled: executable SHA-256 unavailable or unsupported (expected d5a30971...a94799b)\n");
        return 0;
    }

    unsigned char* guard = (unsigned char*)(gBase + GUARD_RVA);
    static const unsigned char expected[] = {0x4C,0x8B,0xDC,0x55,0x53,0x41,0x56,0x49};
    if (!readable(guard, sizeof(expected)) || memcmp(guard, expected, sizeof(expected)) != 0) {
        log_line("sync disabled: engine code guard mismatch\n");
        return 0;
    }
    int ready = 0;
    for (int i = 0; i < 200; ++i) {
        int n = object_count();
        if (n >= 2000 && n <= 5000000) {
            ready = 1;
            break;
        }
        Sleep(50);
    }
    if (!ready) {
        log_line("sync disabled: UObject array did not become ready\n");
        return 0;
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
        if (take_runtime_refresh_request()) refresh_runtime_objects_on_worker();
        blob_flush_pending_snapshot();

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
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                                (LPCWSTR)&DllMain, &hm)) return FALSE;
        gBase = (uint64_t)GetModuleHandleA(NULL);
        log_line("DllMain attach, base=0x%llx\n", gBase);
        HANDLE thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
