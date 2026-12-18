#include "gvas.h"
#include <stdio.h>
#include <strsafe.h>
#include <string.h>

typedef WCHAR Path[MAX_PATH];

static int read_file(const WCHAR *root, const WCHAR *part, uint32_t max, Bytes *data) {
    Path path;
    if (FAILED(StringCchPrintfW(path, MAX_PATH, L"%ls\\Saved\\SaveGames\\%ls", root, part))) return 0;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    BY_HANDLE_FILE_INFORMATION info;
    DWORD length = 0;
    if (GetFileInformationByHandle(h, &info) && !info.nFileSizeHigh &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)))
        length = info.nFileSizeLow;
    uint8_t *buffer = length && length <= max ? HeapAlloc(GetProcessHeap(), 0, length) : NULL;
    DWORD read;
    int ok = buffer && ReadFile(h, buffer, length, &read, NULL) && read == length;
    CloseHandle(h);
    if (ok) *data = (Bytes){buffer, length};
    else if (buffer) HeapFree(GetProcessHeap(), 0, buffer);
    return ok;
}

static int publish(const WCHAR *dir, const WCHAR *file, const void *data, DWORD size) {
    Path tmp, dest;
    if (FAILED(StringCchPrintfW(dest, MAX_PATH, L"%ls\\%ls", dir, file)) ||
        FAILED(StringCchPrintfW(tmp, MAX_PATH, L"%ls.%lu.tmp", dest, GetCurrentProcessId()))) return 0;
    HANDLE h = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD written = 0;
    int ok = (!size || (WriteFile(h, data, size, &written, NULL) && written == size)) &&
             FlushFileBuffers(h);
    CloseHandle(h);
    if (ok && MoveFileExW(tmp, dest, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
    DeleteFileW(tmp);
    return 0;
}

static int status(const WCHAR *dir, const char *text) {
    return publish(dir, L"status.txt", text, (DWORD)strlen(text));
}

static const char *load_slot(const WCHAR *profile, uint32_t *id, Bytes *save, uint32_t *crc) {
    Bytes registry = {0}, sig = {0};
    if (!read_file(profile, L"AutosaveRegistry.sav", MAX_SAVE_BYTES, &registry))
        return "unavailable registry-missing-or-unreadable\n";
    int ok = selected_slot(registry, id);
    HeapFree(GetProcessHeap(), 0, (void *)registry.p);
    if (!ok) return "unavailable invalid-registry-or-no-selected-slot\n";
    WCHAR file[64];
    StringCchPrintfW(file, ARRAYSIZE(file), L"Autosave%u.sav", *id);
    if (!read_file(profile, file, MAX_SAVE_BYTES, save)) return "unavailable slot-unreadable\n";
    StringCchPrintfW(file, ARRAYSIZE(file), L"Autosave%u.sig", *id);
    if (!read_file(profile, file, 4, &sig)) return "unavailable missing-slot-checksum\n";
    *crc = crc32_bytes(save->p, save->n);
    ok = sig.n == 4 && !memcmp(sig.p, crc, 4);
    HeapFree(GetProcessHeap(), 0, (void *)sig.p);
    return ok ? NULL : "unavailable slot-checksum-mismatch\n";
}

static float stat_value(const Character *c, const char *key) {
    for (uint32_t i = 0; i < c->source.attribute_count; ++i)
        if (!strcmp(c->attributes[i].key, key)) return c->attributes[i].current;
    return 0;
}

static const char *write_character(const WCHAR *dir, const Character *c,
                                   uint32_t slot, uint32_t source_crc) {
    uint32_t size, crc;
    uint8_t *encoded = encode_character(&c->source, c->attributes, &size, &crc);
    if (!encoded) return "unavailable codec-validation-failed\n";
    int ok = publish(dir, L"character.vmb", encoded, size) &&
             publish(dir, L"inventory.bin", c->inventory.p, c->inventory.n);
    HeapFree(GetProcessHeap(), 0, encoded);
    if (!ok) return "unavailable snapshot-write-failed\n";
    char line[512];
    int n = snprintf(line, sizeof(line),
        "ready slot=%u build=%u source_crc32=%08x version=%u bytes=%u crc32=%08x "
        "actor=%u attributes=%u ambiguous=%u effects=%u inventory=%u inventory_crc32=%08x "
        "level=%.2f vigor=%.2f flasks=%.2f\n",
        slot, c->build, source_crc, VMSY_VERSION, size, crc,
        c->source.actor_size, c->source.attribute_count, c->ambiguous, c->source.effect_size,
        c->inventory.n, crc32_bytes(c->inventory.p, c->inventory.n),
        stat_value(c, "CharacterProgressionAttributeSet.PlayerCharacterLevel"),
        stat_value(c, "CharacterProgressionAttributeSet.VigorLevel"),
        stat_value(c, "FlasksAttributeSet.HealingFlasks"));
    if (n <= 0 || (size_t)n >= sizeof(line) || !status(dir, line)) return "unavailable status-write-failed\n";
    return NULL;
}

int export_profile(const WCHAR *profile) {
    Path dir, lock;
    if (FAILED(StringCchPrintfW(dir, MAX_PATH, L"%ls\\Transfer", profile)) ||
        FAILED(StringCchPrintfW(lock, MAX_PATH, L"%ls\\export.lock", dir))) return 0;
    if (!CreateDirectoryW(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return 0;
    DWORD attr = GetFileAttributesW(dir);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY) ||
        (attr & FILE_ATTRIBUTE_REPARSE_POINT)) return 0;
    HANDLE h = CreateFileW(lock, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;

    /* Only the final status commits a pair. Failed refreshes keep the last
     * known files for recovery but never mark them as the selected character. */
    Bytes save = {0};
    Character character;
    uint32_t slot = 0, source_crc = 0;
    const char *error = "unavailable status-write-failed\n";
    if (status(dir, "pending\n")) error = load_slot(profile, &slot, &save, &source_crc);
    if (!error && !read_character(save, &character)) error = "unavailable unsupported-player-data\n";
    if (!error) error = write_character(dir, &character, slot, source_crc);
    if (error) status(dir, error);
    if (save.p) HeapFree(GetProcessHeap(), 0, (void *)save.p);
    CloseHandle(h);
    return error == NULL;
}
