/* Integration fixture only. Use separate disposable user directories.
 * Never install this as a normal gameplay mod. */
#include "stats.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

#define ROOT "ue4ss/Mods/vmcoop_character_check/"
#define GUEST ROOT "remote.vmb"
#define INCOMING ROOT "incoming.vmb"

static int joining, import_guest;
static unsigned step;
static void *original_host, *original_guest;
static Stats baseline, host_baseline;

static void note(const char *fmt, ...) {
    FILE *f = fopen(joining ? ROOT "client.log" : ROOT "host.log", "ab");
    if (!f) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fputs("\n", f);
    fclose(f);
}

static int save_frame(Player role, void *expected, const char *path) {
    uint32_t size = 0, crc = 0;
    uint8_t *bytes = capture_player(role, expected, &size, &crc);
    if (!bytes) return 0;
    Stats s;
    SnapshotView view;
    int ok = decode_snapshot(bytes, size, &view, NULL) && decode_stats(bytes, size, &s);
    if (ok) {
        FILE *file = fopen(path, "wb");
        ok = file && fwrite(bytes, 1, size, file) == size;
        if (file && fclose(file)) ok = 0;
        note("capture role=%d bytes=%u actor=%u attributes=%u crc=%08x flasks=%.2f vigor=%.2f ok=%d",
             role, size, view.actor_size, view.attribute_count, crc, s.flasks, s.vigor, ok);
    }
    HeapFree(GetProcessHeap(), 0, bytes);
    return ok;
}

static int read_export(Stats *desired) {
    uint8_t bytes[32768];
    FILE *file = fopen(import_guest ? INCOMING : GUEST, "rb");
    if (!file) return 0;
    size_t n = fread(bytes, 1, sizeof(bytes), file);
    int ok = feof(file) && !ferror(file);
    fclose(file);
    return ok && n < sizeof(bytes) && decode_stats(bytes, (uint32_t)n, desired);
}

static int same(Stats a, Stats b) {
    return a.flasks == b.flasks && a.vigor == b.vigor;
}

static int check_client(unsigned phase, void *me, Stats before) {
    if (!phase) original_guest = me;
    if (me != original_guest) return 0;
    unsigned apply_at = import_guest ? 1 : 2;
    if (phase < apply_at) return 1;
    Stats target;
    if (!read_export(&target)) return 0;
    if (phase == apply_at) {
        note("step=%u client target=%.2f/%.2f", phase, target.flasks, target.vigor);
        return apply_stats(VM_LOCAL, me, &target);
    }
    return same(before, target);
}

static int check_host(unsigned phase, void *me, Stats local) {
    void *other;
    Stats guest, restored, guard;
    if (!read_stats(VM_REMOTE, &guest, &other) || me == other) return 0;
    note("step=%u remote=%p flasks=%.2f vigor=%.2f", phase, other, guest.flasks, guest.vigor);
    if (!phase) {
        if (!save_frame(VM_LOCAL, me, ROOT "local.vmb") || !save_frame(VM_REMOTE, other, GUEST)) return 0;
        original_host = me;
        original_guest = other;
        baseline = guest;
        host_baseline = local;
        return 1;
    }
    if (me != original_host || other != original_guest || !same(local, host_baseline)) return 0;
    Stats target;
    if (!read_export(&target)) return 0;
    Stats changed = {baseline.flasks > 0 ? baseline.flasks - 1 : 1, baseline.vigor == 1 ? 2 : 1};
    if (import_guest) {
        if (target.flasks == baseline.flasks || target.vigor == baseline.vigor) return 0;
        if (phase >= 2) return same(guest, target);
    } else {
        if (!same(target, baseline)) return 0;
        if (phase == 1) target = changed;
        if (phase >= 3) return same(guest, baseline);
    }
    int changed_before = same(guest, phase == 1 ? baseline : changed);
    if (!apply_stats(VM_REMOTE, other, &target)) return 0;
    void *after;
    if (!read_stats(VM_LOCAL, &guard, &after) || after != me) return 0;
    if (!read_stats(VM_REMOTE, &restored, &after) || after != other) return 0;
    note("step=%u target=%.2f/%.2f after=%.2f/%.2f host-sample-unchanged=%d",
         phase, target.flasks, target.vigor, restored.flasks, restored.vigor, same(local, guard));
    return changed_before && same(local, guard) && same(target, restored);
}

__declspec(dllexport) int vm_check(void *state) {
    (void)state;
    const WCHAR *args = GetCommandLineW();
    if (!wcsstr(args, L"-VMCharacterCheck") || !wcsstr(args, L"character-transfer\\") || step >= 5)
        return 0;
    joining = wcsstr(args, L"-VMTestClient") != NULL;
    import_guest = wcsstr(args, L"-VMGuestExport") != NULL;
    unsigned phase = step++;
    void *me;
    Stats local;
    if (!read_stats(VM_LOCAL, &local, &me)) {
        note("step=%u local unresolved", phase);
        return 0;
    }
    note("step=%u local=%p flasks=%.2f vigor=%.2f", phase, me, local.flasks, local.vigor);
    int result = joining ? check_client(phase, me, local) : check_host(phase, me, local);
    note("step=%u ok=%d", phase, result);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID unused) {
    (void)unused;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    HMODULE self = NULL;
    DisableThreadLibraryCalls(dll);
    return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                              (LPCWSTR)&DllMain, &self);
}
