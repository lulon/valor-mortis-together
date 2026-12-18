#include "codec.h"
#include <stdio.h>
#include <string.h>

typedef struct PendingSnapshot {
    uint32_t size;
    uint8_t bytes[1];
} PendingSnapshot;

static PVOID volatile g_pending_snapshot = 0;

static void publish_snapshot(uint8_t* data, uint32_t size) {
    size_t allocation_size = offsetof(PendingSnapshot, bytes) + (size_t)size;
    PendingSnapshot* pending = (PendingSnapshot*)HeapAlloc(GetProcessHeap(), 0, allocation_size);
    if (!pending) {
        log_line("snapshot: pending-file allocation failed; export skipped\n");
        return;
    }
    pending->size = size;
    memcpy(pending->bytes, data, size);
    PVOID previous = InterlockedExchangePointer(&g_pending_snapshot, pending);
    if (previous) HeapFree(GetProcessHeap(), 0, previous);
    log_line("snapshot: queued worker-thread export bytes=%u\n", size);
}

int blob_capture_snapshot(void) {
    int32_t actor_size = *(int32_t*)(g_blob + 0x80);
    int32_t effect_size = *(int32_t*)(g_blob + 0xF0);
    const uint8_t* actor_data = (const uint8_t*)*(uintptr_t*)(g_blob + 0x78);
    const uint8_t* effect_data = (const uint8_t*)*(uintptr_t*)(g_blob + 0xE8);
    const AttrValue* attributes = attributes_data();
    int attribute_count = attributes_count();
    if (actor_size <= 0 || (uint32_t)actor_size > VMSY_MAX_ACTOR_BYTES ||
        effect_size < 0 || (uint32_t)effect_size > VMSY_MAX_EFFECT_BYTES ||
        !actor_data || (effect_size && !effect_data) || !attributes ||
        attribute_count < 0 || (uint32_t)attribute_count > VMSY_MAX_ATTRIBUTES) {
        log_line("snapshot: capture fields invalid actor=%d effects=%d attributes=%d\n",
                 actor_size, effect_size, attribute_count);
        return 0;
    }
    uint32_t size = 0, crc = 0;
    SnapshotView source = {
        .guid = g_blob, .transform = g_blob + 0x10, .saved_permanently = !!g_blob[0x70],
        .actor_data = actor_data, .actor_size = (uint32_t)actor_size,
        .effect_data = effect_data, .effect_size = (uint32_t)effect_size,
        .attribute_count = (uint32_t)attribute_count
    };
    uint8_t* encoded = encode_character(&source, attributes, &size, &crc);
    if (!encoded) {
        log_line("snapshot: VMSY codec round-trip validation failed\n");
        return 0;
    }
    log_line("snapshot: VMSY codec round-trip ok version=%u actor=%d attributes=%d effects=%d crc32=%08x bytes=%u\n",
             VMSY_VERSION, actor_size, attribute_count, effect_size, crc, size);
    publish_snapshot(encoded, size);
    HeapFree(GetProcessHeap(), 0, encoded);
    return 1;
}

static int create_directories(wchar_t* path) {
    wchar_t* cursor = path;
    if (path[0] && path[1] == L':') cursor = path + 3;
    for (; *cursor; ++cursor) {
        if (*cursor != L'\\' && *cursor != L'/') continue;
        wchar_t separator = *cursor;
        *cursor = 0;
        if (*path && !CreateDirectoryW(path, 0) && GetLastError() != ERROR_ALREADY_EXISTS) {
            *cursor = separator;
            return 0;
        }
        *cursor = separator;
    }
    return CreateDirectoryW(path, 0) || GetLastError() == ERROR_ALREADY_EXISTS;
}

static int write_snapshot_file(const uint8_t* data, uint32_t size) {
    wchar_t directory[1024];
    wchar_t temporary[1200];
    wchar_t destination[1200];
    wchar_t local_app_data[512];
    DWORD chars = GetEnvironmentVariableW(L"LOCALAPPDATA", local_app_data,
                                          (DWORD)(sizeof(local_app_data) / sizeof(local_app_data[0])));
    if (!chars || chars >= sizeof(local_app_data) / sizeof(local_app_data[0]) ||
        swprintf(directory, sizeof(directory) / sizeof(directory[0]), L"%ls%ls",
                 local_app_data, VMSY_OUTPUT_DIR) < 0 || !create_directories(directory) ||
        swprintf(destination, sizeof(destination) / sizeof(destination[0]), L"%ls\\%ls",
                 directory, VMSY_OUTPUT_NAME) < 0 ||
        swprintf(temporary, sizeof(temporary) / sizeof(temporary[0]), L"%ls.tmp",
                 destination) < 0) {
        log_line("snapshot: output path setup failed error=%lu\n", GetLastError());
        return 0;
    }

    HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, 0, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, 0);
    if (file == INVALID_HANDLE_VALUE) {
        log_line("snapshot: temporary file open failed error=%lu\n", GetLastError());
        return 0;
    }
    DWORD written = 0;
    int ok = WriteFile(file, data, size, &written, 0) && written == size && FlushFileBuffers(file);
    DWORD write_error = ok ? ERROR_SUCCESS : GetLastError();
    CloseHandle(file);
    if (!ok || !MoveFileExW(temporary, destination,
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DWORD error = ok ? GetLastError() : write_error;
        DeleteFileW(temporary);
        log_line("snapshot: atomic file write failed error=%lu\n", error);
        return 0;
    }
    log_line("snapshot: wrote %u bytes to LocalAppData\\Minotaur\\Saved\\SaveGames\\vmcoop\\%ls\n",
             size, VMSY_OUTPUT_NAME);
    return 1;
}

void blob_flush_pending_snapshot(void) {
    PendingSnapshot* pending = (PendingSnapshot*)InterlockedExchangePointer(&g_pending_snapshot, 0);
    if (!pending) return;
    write_snapshot_file(pending->bytes, pending->size);
    HeapFree(GetProcessHeap(), 0, pending);
}
