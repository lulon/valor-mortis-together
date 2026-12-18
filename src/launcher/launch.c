/* Optional separate local save folder. Nothing in this executable copies back. */
#include "gvas.h"
#define UNICODE 1
#define _UNICODE 1
#include <windows.h>
#include <bcrypt.h>
#include <tlhelp32.h>
#include <strsafe.h>
#include <stdio.h>
#include <wchar.h>

#define GAME L"ValorMortis-Win64-Shipping.exe"
#define PROFILE L"VMCoop\\Profile"
#define SAVES L"Saved\\SaveGames"
#define CONFIG L"Saved\\Config\\Windows"
typedef WCHAR Path[MAX_PATH];

static BOOL join(Path out, const WCHAR *dir, const WCHAR *name) {
    return SUCCEEDED(StringCchPrintfW(out, MAX_PATH, L"%ls\\%ls", dir, name));
}

static BOOL directory(const WCHAR *path) {
    DWORD flags = GetFileAttributesW(path);
    return flags != INVALID_FILE_ATTRIBUTES && (flags & FILE_ATTRIBUTE_DIRECTORY) &&
           !(flags & FILE_ATTRIBUTE_REPARSE_POINT);
}

static BOOL make_dir(const WCHAR *base, const WCHAR *part) {
    Path path;
    return join(path, base, part) &&
           (CreateDirectoryW(path, NULL) || (GetLastError() == ERROR_ALREADY_EXISTS && directory(path)));
}

static BOOL regular_file(const WCHAR *path) {
    DWORD flags = GetFileAttributesW(path);
    return flags != INVALID_FILE_ATTRIBUTES &&
           !(flags & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

static BOOL wanted(const WCHAR *name, BOOL config) {
    const WCHAR *ext = wcsrchr(name, L'.');
    if (!ext) return FALSE;
    if (config) return !_wcsicmp(ext, L".ini");
    return !_wcsicmp(ext, L".sav") || !_wcsicmp(ext, L".sig") || !_wcsicmp(ext, L".bak");
}

static BOOL seed_files(const WCHAR *src, const WCHAR *dst, const WCHAR *part, BOOL config) {
    Path from, to, pattern;
    if (!join(from, src, part) || !join(to, dst, part) || !join(pattern, from, L"*")) return FALSE;
    WIN32_FIND_DATAW entry;
    HANDLE search = FindFirstFileW(pattern, &entry);
    if (search == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        return err == ERROR_PATH_NOT_FOUND || err == ERROR_FILE_NOT_FOUND;
    }
    BOOL ok = TRUE;
    do {
        if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !wanted(entry.cFileName, config)) continue;
        Path input, output;
        if ((entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
            !join(input, from, entry.cFileName) || !join(output, to, entry.cFileName) ||
            !CopyFileW(input, output, TRUE)) {
            ok = FALSE;
            break;
        }
    } while (FindNextFileW(search, &entry));
    if (ok && GetLastError() != ERROR_NO_MORE_FILES) ok = FALSE;
    FindClose(search);
    return ok;
}

/* Publish a complete copy in one rename. An interrupted copy is never loaded. */
static BOOL prepare(Path profile) {
    Path root, src, temp;
    DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
    if (!size || size >= MAX_PATH || root[1] != L':' || root[2] != L'\\' ||
        !join(profile, root, PROFILE) || !join(src, root, L"ValorMortis") ||
        !make_dir(root, L"VMCoop")) return FALSE;

    if (GetFileAttributesW(profile) != INVALID_FILE_ATTRIBUTES) {
        Path saved, saves, config, windows;
        return directory(profile) && join(saved, profile, L"Saved") && directory(saved) &&
               join(saves, profile, SAVES) && directory(saves) &&
               join(config, profile, L"Saved\\Config") && directory(config) &&
               join(windows, profile, CONFIG) && directory(windows);
    }
    if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND) return FALSE;
    if (FAILED(StringCchPrintfW(temp, MAX_PATH, L"%ls.new-%lu-%llu", profile,
                               GetCurrentProcessId(), GetTickCount64()))) return FALSE;
    return CreateDirectoryW(temp, NULL) && make_dir(temp, L"Saved") &&
           make_dir(temp, SAVES) && make_dir(temp, L"Saved\\Config") && make_dir(temp, CONFIG) &&
           seed_files(src, temp, SAVES, FALSE) && seed_files(src, temp, CONFIG, TRUE) &&
           MoveFileW(temp, profile);
}

static BOOL game_closed(void) {
    HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (list == INVALID_HANDLE_VALUE) return FALSE;
    PROCESSENTRY32W e = {0};
    e.dwSize = sizeof(e);
    BOOL found = Process32FirstW(list, &e);
    BOOL ok = found;
    while (found) {
        if (!_wcsicmp(e.szExeFile, GAME)) {
            ok = FALSE;
            break;
        }
        found = Process32NextW(list, &e);
    }
    if (ok && GetLastError() != ERROR_NO_MORE_FILES) ok = FALSE;
    CloseHandle(list);
    return ok;
}

/* Steam 27487640 / CL-37147. Read the unmodified game on disk before launch. */
static BOOL supported(void) {
    static const BYTE expected[32] = {
        0x96,0xfa,0x07,0x39,0x74,0x5f,0xd3,0x13,0x45,0x1c,0x74,0xce,0x15,0x32,0x0f,0xe8,
        0x56,0x4f,0x55,0xda,0xa8,0xe2,0x35,0x1f,0x30,0xb5,0x3f,0x67,0x4e,0x43,0xe7,0x59
    };
    HANDLE file = CreateFileW(GAME, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    LARGE_INTEGER size;
    BOOL ok = GetFileSizeEx(file, &size) && size.QuadPart == 191343104;
    HANDLE map = ok ? CreateFileMappingW(file, NULL, PAGE_READONLY, 0, 0, NULL) : NULL;
    BYTE *data = map ? MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0) : NULL;
    BYTE hash[32];
    BCRYPT_ALG_HANDLE alg = NULL;
    ok = data && BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) >= 0 &&
         BCryptHash(alg, NULL, 0, data, size.LowPart, hash, sizeof(hash)) >= 0 &&
         memcmp(hash, expected, sizeof(hash)) == 0;
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    if (data) UnmapViewOfFile(data);
    if (map) CloseHandle(map);
    CloseHandle(file);
    return ok;
}

static const WCHAR *launch(BOOL prepare_only, BOOL export_only) {
    Path folder, profile, game;
    DWORD size = GetModuleFileNameW(NULL, folder, MAX_PATH);
    if (!size || size >= MAX_PATH) return L"Cannot locate the launcher.";
    WCHAR *end = wcsrchr(folder, L'\\');
    if (!end) return L"Cannot locate Win64.";
    *end = 0;
    if (!SetCurrentDirectoryW(folder) || !join(game, folder, GAME) || !supported())
        return L"Place VMCoop.exe in the Win64 folder of the supported Steam build 27487640 (CL-37147).";
    if (!regular_file(L"dwmapi.dll") || !regular_file(L"ue4ss\\UE4SS.dll") ||
        !regular_file(L"ue4ss\\Mods\\vmcoop\\Scripts\\main.lua") ||
        !regular_file(L"ue4ss\\Mods\\vmcoop_patch\\dlls\\main.dll"))
        return L"Install UE4SS and both co-op mods first.";
    if (GetFileAttributesW(L"ue4ss\\Mods\\vmcoop_sync\\dlls\\main.dll") != INVALID_FILE_ATTRIBUTES)
        return L"Move the incompatible vmcoop_sync DLL outside Mods before launching.";
    if (!game_closed()) return L"Close Valor Mortis before starting co-op.";
    if (!prepare(profile)) return L"Could not prepare the separate VMCoop profile. Check the folders in Local AppData.";
    if (prepare_only) return NULL;
    /* A new profile can have no character yet. Never prevent starting the
     * game in this case. An explicit offline export must report failure. */
    int exported = export_profile(profile);
    if (export_only)
        return exported ? NULL : L"Character export failed. Check Profile\\Transfer\\status.txt.";
    WCHAR command[2 * MAX_PATH + 32];
    if (FAILED(StringCchPrintfW(command, ARRAYSIZE(command), L"\"%ls\" -UserDir=\"%ls\"", game, profile)))
        return L"Profile path is too long.";
    STARTUPINFOW startup = {0};
    PROCESS_INFORMATION process;
    startup.cb = sizeof(startup);
    if (!CreateProcessW(game, command, NULL, NULL, FALSE, 0, NULL, folder, &startup, &process))
        return L"Could not start Valor Mortis. Make sure Steam is running.";
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return NULL;
}

int wmain(int argc, WCHAR **argv) {
    BOOL prepare_only = argc == 2 && !wcscmp(argv[1], L"--prepare");
    BOOL export_only = argc == 2 && !wcscmp(argv[1], L"--export");
    if (argc > 1 && !prepare_only && !export_only) return 2;
    const WCHAR *error = launch(prepare_only, export_only);
    if (argc == 1 && error) MessageBoxW(NULL, error, L"Valor Mortis Together", MB_OK | MB_ICONERROR);
    if (argc > 1) fwprintf(stderr, L"%ls\n", error ? error :
        (export_only ? L"Character exported." : L"Co-op profile ready."));
    return error ? 1 : 0;
}
