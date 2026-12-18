#include "mod.h"
#include <bcrypt.h>
#include <string.h>

/* Check the file, since UE4SS changes some code bytes in memory at startup.
 * The worker must pass this check before it reads any game-specific RVA. */
int supported_executable(void) {
    static const BYTE expected[32] = {
        0xd5,0xa3,0x09,0x71,0xd1,0x4c,0x82,0x6a,0x3b,0xa3,0x5c,0x75,0x96,0x6a,0x08,0xb6,
        0xec,0x32,0x9b,0x76,0xb4,0x0c,0x77,0x93,0xef,0x70,0x1c,0xe1,0x2a,0x94,0x79,0x9b
    };
    wchar_t path[1024];
    DWORD size = GetModuleFileNameW(NULL, path, ARRAYSIZE(path));
    if (!size || size >= ARRAYSIZE(path)) return 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;

    BCRYPT_ALG_HANDLE algorithm = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    BYTE buffer[65536], digest[sizeof(expected)];
    int ok = 0;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0 ||
        BCryptCreateHash(algorithm, &hash, NULL, 0, NULL, 0, 0) < 0) goto cleanup;
    for (;;) {
        DWORD count = 0;
        if (!ReadFile(file, buffer, sizeof(buffer), &count, NULL)) goto cleanup;
        if (count == 0) break;
        if (BCryptHashData(hash, buffer, count, 0) < 0) goto cleanup;
    }
    if (BCryptFinishHash(hash, digest, sizeof(digest), 0) >= 0)
        ok = memcmp(digest, expected, sizeof(expected)) == 0;
cleanup:
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    CloseHandle(file);
    return ok;
}
