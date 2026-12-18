#ifndef VMSYNC_MOD_H
#define VMSYNC_MOD_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include "offsets.h"

#define ATTR_MAX_VALUES 160
typedef struct AttrValue {
    char key[96];
    float base;
    float current;
} AttrValue;

extern uint64_t gBase;
extern unsigned char g_blob[BLOB_SIZE];
extern void* g_savesubsys;
extern void* g_engine;
extern void* g_fnGetPlayer;
extern void* g_fnGetObject;
extern void* g_fnPostLoad;
extern void* g_pawn;
extern void* g_savehandler;
extern void* g_fnTryLoadData;
extern void* g_asc;
extern void* g_fnSetNumericAttrBase;
extern void (*pProcessEvent)(void*, void*, void*);

int supported_executable(void);
int readable(void* p, size_t n);
int object_count(void);
int nm_idx(void* o);
int cls_name_idx(void* o);
void* obj_at(int i);
void log_line(const char* fmt, ...);
void resolve_fname_indices(void);
void resolve_ids(void);
int lookup_name_id(const wchar_t* name);
int refresh_runtime_objects(void);
int take_runtime_refresh_request(void);
void reset_runtime_objects_for_refresh(void);
void complete_runtime_refresh(void);
void attributes_init(void);
void attributes_reset(void);
void attributes_resolve(void* object, int slot, int class_id, void* pawn);
int attributes_validate(void);
int attributes_capture(void);
const AttrValue* attributes_data(void);
int attributes_count(void);
int blob_capture_snapshot(void);
void blob_flush_pending_snapshot(void);
void capture(void);
void apply(void);
DWORD WINAPI worker(LPVOID arg);
int install_game_thread_hook(void);
void queue_request(int operation);

#endif
