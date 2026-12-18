/* vmcoop host-join null-guard patch (UE4SS C++-mod slot, DllMain-only, no exports).
 * Site pattern `mov rcx,[rax+0x1b8]; test rcx,rcx; je +9; add rcx,0x1f0; jmp +7`
 * occurs 3x in .text (0x39e29a0, 0x52715e3, 0x56befe4). The crash (2nd-player join)
 * is at 0x52715e3 where rax (per-actor subsystem lookup) is NULL. We patch EVERY
 * occurrence: add the missing outer null-check and route null -> rcx=0 so the game's
 * own existing `test rcx,rcx; je <fallback>` handles it.
 */
#include <windows.h>
#include <stdint.h>
#include <string.h>

static const unsigned char SIG[] = {
    0x48,0x8B,0x88,0xB8,0x01,0x00,0x00, 0x48,0x85,0xC9, 0x74,0x09,
    0x48,0x81,0xC1,0xF0,0x01,0x00,0x00, 0xEB,0x07
};
#define SIGLEN (sizeof(SIG))

static char* hx(char* p, uint64_t v){ const char* H="0123456789ABCDEF"; *p++='0';*p++='x';
    int st=0; for(int i=60;i>=0;i-=4){int d=(v>>i)&0xF; if(d||st||i==0){*p++=H[d];st=1;}} return p; }
static void statusline(const char* tag, uint64_t a, uint64_t b, uint64_t c){
    char dir[MAX_PATH]; GetModuleFileNameA(NULL,dir,MAX_PATH);
    for(int i=(int)strlen(dir);i>=0;--i){ if(dir[i]=='\\'||dir[i]=='/'){dir[i+1]=0;break;} }
    char path[MAX_PATH]; char* q=path; for(const char*s=dir;*s;)*q++=*s++;
    const char* fn="vmcoop_patch_status.txt"; for(const char*s=fn;*s;)*q++=*s++; *q=0;
    char line[256]; char* p=line; for(const char*s=tag;*s;)*p++=*s++;
    if(a){*p++=' ';p=hx(p,a);} if(b){*p++=' ';p=hx(p,b);} if(c){*p++=' ';p=hx(p,c);} *p++='\n';
    HANDLE h=CreateFileA(path,FILE_APPEND_DATA,FILE_SHARE_READ,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h!=INVALID_HANDLE_VALUE){DWORD w;SetFilePointer(h,0,NULL,FILE_END);WriteFile(h,line,(DWORD)(p-line),&w,NULL);CloseHandle(h);} }

static void* alloc_cave_near(unsigned char* anchor, SIZE_T size){
    uintptr_t a=(uintptr_t)anchor & ~(uintptr_t)0xFFFF;
    for(uintptr_t off=0x10000; off<0x70000000ULL; off+=0x10000){
        void* lo=VirtualAlloc((void*)(a-off),size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE); if(lo) return lo; }
    return VirtualAlloc(NULL,size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
}

static int patch_site(unsigned char* site){
    if(site[0]==0xE9){ statusline("[vmcoop] already",(uint64_t)site,0,0); return 0; }
    unsigned char* resume=site+7;
    unsigned char* cave=(unsigned char*)alloc_cave_near(site,64);
    if(!cave){ statusline("[vmcoop] FAIL cave",(uint64_t)site,0,0); return 0; }
    intptr_t rel=(intptr_t)cave-((intptr_t)site+5);
    if(rel>0x7FFFFFF0||rel<-0x7FFFFFF0){ statusline("[vmcoop] FAIL range",(uint64_t)site,(uint64_t)cave,0); return 0; }
    unsigned char t[31];
    t[0]=0x48;t[1]=0x85;t[2]=0xC0; t[3]=0x75;t[4]=0x05; t[5]=0x48;t[6]=0x31;t[7]=0xC9; t[8]=0xEB;t[9]=0x07;
    t[10]=0x48;t[11]=0x8B;t[12]=0x88;t[13]=0xB8;t[14]=0x01;t[15]=0x00;t[16]=0x00;
    t[17]=0xFF;t[18]=0x25;t[19]=0x00;t[20]=0x00;t[21]=0x00;t[22]=0x00; *(uint64_t*)(t+23)=(uint64_t)resume;
    memcpy(cave,t,31);
    unsigned char det[7]; det[0]=0xE9; *(int32_t*)(det+1)=(int32_t)rel; det[5]=0x90; det[6]=0x90;
    DWORD old;
    if(!VirtualProtect(site,7,PAGE_EXECUTE_READWRITE,&old)){ statusline("[vmcoop] FAIL vprotect",(uint64_t)site,0,0); return 0; }
    memcpy(site,det,7); VirtualProtect(site,7,old,&old); FlushInstructionCache(GetCurrentProcess(),site,7);
    statusline("[vmcoop] PATCHED site/cave/resume",(uint64_t)site,(uint64_t)cave,(uint64_t)resume);
    return 1;
}

/* CL-37147, Steam SHA-256 96fa0739...4e43e759. The client can build the
 * enemy panel before receiving the health set. Skip just the initial segment
 * display update in that case. The shared attribute getter stays untouched. */
static void guard_enemy_panel(unsigned char* base, const IMAGE_NT_HEADERS* nt) {
    enum { PANEL_RVA = 0x52DF369, GETTER_RVA = 0x16A73E0, LOAD_SIZE = 7 };
    static const unsigned char expected[] = {
        0x48,0x8B,0x8F,0x68,0x04,0x00,0x00,  /* HealthAttributes */
        0x48,0x81,0xC1,0xC0,0x01,0x00,0x00,
        0xE8,0x64,0x80,0x3C,0xFC, 0xF3,0x0F,0x2C,0xD0,
        0x48,0x8B,0xCB, 0xE8,0x28,0xE6,0xFD,0xFF, /* existing UI call */
        0x48,0x8B,0x9F,0x38,0x03,0x00,0x00       /* continuation */
    };
    static const unsigned char getter[] = {0xF3,0x0F,0x10,0x41,0x0C,0xC3};
    static const unsigned char guarded[] = {
        0x48,0x85,0xC9,                 /* test rcx,rcx */
        0x74,0x13,                      /* zero -> after the UI call */
        0xF3,0x0F,0x2C,0x91,0xCC,0x01,0x00,0x00, /* int(current value) */
        0x90,0x90,0x90
    };
    if (nt->FileHeader.TimeDateStamp != 0x1DB68DB6 ||
        nt->OptionalHeader.SizeOfImage != 0xBAB5000 ||
        nt->OptionalHeader.CheckSum != 0xB687FE3) {
        statusline("[vmcoop] panel guard skipped: other build",0,0,0);
        return;
    }
    unsigned char* site = base + PANEL_RVA;
    if (memcmp(site, expected, sizeof(expected)) ||
        memcmp(base + GETTER_RVA, getter, sizeof(getter))) {
        statusline("[vmcoop] panel guard skipped: code mismatch",0,0,0);
        return;
    }
    unsigned char* dest = site + LOAD_SIZE;
    DWORD old, ignored;
    if (!VirtualProtect(dest, sizeof(guarded), PAGE_EXECUTE_READWRITE, &old)) {
        statusline("[vmcoop] panel guard skipped: protection",0,0,0);
        return;
    }
    memcpy(dest, guarded, sizeof(guarded));
    BOOL restored = VirtualProtect(dest, sizeof(guarded), old, &ignored);
    BOOL flushed = FlushInstructionCache(GetCurrentProcess(), dest, sizeof(guarded));
    statusline(restored && flushed ? "[vmcoop] enemy panel guard active RVA" :
               "[vmcoop] panel guard finalization failed RVA", PANEL_RVA,0,0);
}

static void install(void){
    unsigned char* base=(unsigned char*)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER* dos=(IMAGE_DOS_HEADER*)base;
    IMAGE_NT_HEADERS* nt=(IMAGE_NT_HEADERS*)(base+dos->e_lfanew);
    IMAGE_SECTION_HEADER* sec=IMAGE_FIRST_SECTION(nt);
    int total=0;
    for(int s=0;s<nt->FileHeader.NumberOfSections;++s){
        if(!(sec[s].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        unsigned char* p=base+sec[s].VirtualAddress; SIZE_T n=sec[s].Misc.VirtualSize;
        if(n<SIGLEN) continue;
        for(SIZE_T i=0;i+SIGLEN<=n;++i){
            if(p[i]==SIG[0] && memcmp(p+i,SIG,SIGLEN)==0){ total+=patch_site(p+i); i+=SIGLEN-1; }
        }
    }
    guard_enemy_panel(base, nt);
    statusline("[vmcoop] done sites_patched base",(uint64_t)total,(uint64_t)base,0);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r) {
    (void)r;
    if (reason == DLL_PROCESS_ATTACH) {
        HMODULE pinned = NULL;
        DisableThreadLibraryCalls(h);
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                                (LPCWSTR)&DllMain, &pinned)) return FALSE;
        install();
    }
    return TRUE;
}
