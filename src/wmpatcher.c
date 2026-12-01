/* WheelModCE patcher: makes GTAIV.exe / EFLC.exe load WheelModCE.dll by itself.
   Usage: put WheelModCE-Patcher.exe and WheelModCE.dll in the game folder (next to GTAIV.exe)
   and double-click the patcher.  "WheelModCE-Patcher.exe restore" puts the original exes back. */
#include "win.h"
#include "util.h"
#include "pepatch.h"

static HANDLE out;
static void say(const char*s){ DWORD w; WriteFile(out,s,u_len(s),&w,0); }
static void sayln(const char*s){ say(s); say("\r\n"); }

static u8 *read_all(const char*path,unsigned *len){
    HANDLE h=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0); DWORD n,r; u8*b;
    if(h==INVALID_HANDLE_VALUE) return 0;
    n=GetFileSize(h,0); b=VirtualAlloc(0,n+0x10000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    if(!b||!ReadFile(h,b,n,&r,0)||r!=n){ CloseHandle(h); return 0; }
    CloseHandle(h); *len=n; return b;
}
static int write_all(const char*path,const u8*b,unsigned n){
    HANDLE h=CreateFileA(path,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0); DWORD w;
    if(h==INVALID_HANDLE_VALUE) return 0;
    if(!WriteFile(h,b,n,&w,0)||w!=n){ CloseHandle(h); return 0; }
    CloseHandle(h); return 1;
}

static char mydir[600];

/* returns 1 if something was found at that path */
static int do_one(const char*exe,int restore){
    char bak[700], tmp[700], dll[700], src[700], m[128]; unsigned len; size_t olen; u8*img,*o; int r;
    if(!u_exists(exe)) return 0;
    u_cpy(bak,sizeof bak,exe); u_cat(bak,sizeof bak,".wmbak");
    say("\r\n"); sayln(exe);
    if(restore){
        if(!u_exists(bak)){ sayln("  no backup found, nothing to restore."); return 1; }
        if(MoveFileExA(bak,exe,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) sayln("  original restored.");
        else sayln("  could not restore (is the game still running?).");
        return 1;
    }
    img=read_all(exe,&len);
    if(!img){ sayln("  could not read the file (is the game running?)."); return 1; }
    if(wm_is_patched(img,len)){ sayln("  already patched, nothing to do."); }
    else {
        o=VirtualAlloc(0,len+0x10000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
        r=wm_patch(img,len,o,&olen,m,sizeof m);
        if(r!=WM_OK){ say("  cannot patch: "); sayln(m); return 1; }
        u_cpy(tmp,sizeof tmp,exe); u_cat(tmp,sizeof tmp,".wmnew");
        if(!write_all(bak,img,len)){ sayln("  could not write the backup, stopped (nothing changed)."); return 1; }
        if(!write_all(tmp,o,(unsigned)olen)){ sayln("  could not write the new exe, stopped (nothing changed)."); DeleteFileA(tmp); return 1; }
        if(!MoveFileExA(tmp,exe,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){ sayln("  could not replace the exe (is the game running?)."); DeleteFileA(tmp); return 1; }
        sayln("  patched. Backup saved as:"); say("  "); sayln(bak);
        VirtualFree(o,0,MEM_RELEASE);
    }
    VirtualFree(img,0,MEM_RELEASE);
    /* the game will not start without the DLL next to it */
    u_cpy(dll,sizeof dll,exe); u_dirname(dll); u_cat(dll,sizeof dll,WM_DLL_NAME);
    u_cpy(src,sizeof src,mydir); u_cat(src,sizeof src,WM_DLL_NAME);
    if(!u_ieq(dll,src)&&u_exists(src)){ if(CopyFileA(src,dll,0)) sayln("  WheelModCE.dll copied next to it."); }
    if(!u_exists(dll)){ sayln("  WARNING: WheelModCE.dll is missing next to this exe."); sayln("  The game will not start until it is there (or run: WheelModCE-Patcher restore)."); }
    return 1;
}

void __stdcall start(void){
    static const char *names[]={"GTAIV.exe","EFLC.exe","GTAIV\\GTAIV.exe","EFLC\\EFLC.exe"};
    char *cl=GetCommandLineA(), path[700], dummy[4]; int restore=0, found=0; unsigned i; DWORD n;
    out=GetStdHandle(STD_OUTPUT_HANDLE);
    /* skip program name, look for "restore" */
    if(*cl=='"'){ cl++; while(*cl&&*cl!='"') cl++; if(*cl) cl++; } else while(*cl&&*cl!=' ') cl++;
    while(*cl==' ') cl++;
    if(u_ieq(cl,"restore")||u_ieq(cl,"restore ")) restore=1;
    GetModuleFileNameA(0,mydir,sizeof mydir); u_dirname(mydir);
    sayln("WheelModCE patcher 0.1");
    sayln(restore?"Mode: restore original exe files":"Mode: patch (adds WheelModCE.dll to the game's start-up)");
    for(i=0;i<sizeof names/sizeof names[0];i++){ u_cpy(path,sizeof path,mydir); u_cat(path,sizeof path,names[i]); found+=do_one(path,restore); }
    if(!found){ sayln(""); sayln("No GTAIV.exe or EFLC.exe found. Put this patcher in the game folder (next to GTAIV.exe)."); }
    sayln(""); say("Press Enter to close."); ReadFile(GetStdHandle(STD_INPUT_HANDLE),dummy,1,&n,0);
    ExitProcess(0);
}
