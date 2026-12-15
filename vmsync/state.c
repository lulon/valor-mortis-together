#include "mod.h"
uint64_t gBase = 0;
void (*pProcessEvent)(void*, void*, void*) = 0;

/* ============================================================
 * Resolved pointers
 * ============================================================ */
void* g_savesubsys = 0;
void* g_engine = 0;
void* g_fnGetPlayer = 0;
void* g_fnGetObject = 0;
void* g_fnPostLoad = 0;
void* g_pawn = 0;
void* g_savehandler = 0;          /* SaveHandlerComponent on pawn */
void* g_fnTryLoadData = 0;        /* SaveHandlerComponent::TryLoadData */
void* g_asc = 0;                  /* MTAbilitySystemComponent on pawn */
void* g_fnSetNumericAttrBase = 0; /* ASC::SetNumericAttributeBase */


/* ============================================================
 * FSerializedSaveData layout (size 0x100)
 * Offsets from RECON:
 *   ActorData (TArray)     @ 0x78
 *   AttributeData (TMap)   @ 0x98 (size 0x50)
 *   bHasSaveData (bool)    @ 0xF8
 * ============================================================ */



