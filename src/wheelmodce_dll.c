/* WheelModCE.dll - first test build.
   Loaded by the game itself (after WheelModCE-Patcher). For now it only looks for the
   gearbox code in memory and writes what it found to WheelModCE.log. It changes nothing. */
#include "win.h"
#include "util.h"
#include "sigscan.h"

static HMODULE g_self;

__declspec(dllexport) int __stdcall WheelModCE_Init(void){ return 0; }   /* referenced by the patched exe */

static void log_line(HANDLE h,const char*s){ DWORD w; WriteFile(h,s,u_len(s),&w,0); WriteFile(h,"\r\n",2,&w,0); }

static void run_check(void){
    char path[700], exe[700], line[800], num[16];
    const unsigned char *base=(const unsigned char*)GetModuleHandleA(0);
    unsigned pe=*(const unsigned*)(base+0x3c), nsec=*(const unsigned short*)(base+pe+6);
    const unsigned char *sh=base+pe+24+*(const unsigned short*)(base+pe+20);
    const unsigned char *text=0; unsigned long textlen=0; unsigned i;
    unsigned short tm[8]; HANDLE h; 
    const wm_sig *sigs[2]={&WM_SIG_SHIFT_UP,&WM_SIG_SHIFT_DOWN};

    for(i=0;i<nsec;i++,sh+=40) if(sh[0]=='.'&&sh[1]=='t'&&sh[2]=='e'&&sh[3]=='x'&&sh[4]=='t'){
        text=base+*(const unsigned*)(sh+12); textlen=*(const unsigned*)(sh+8); break; }

    GetModuleFileNameA(g_self,path,sizeof path); u_dirname(path); u_cat(path,sizeof path,"WheelModCE.log");
    h=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,0,OPEN_ALWAYS,0,0);
    if(h==INVALID_HANDLE_VALUE) return;
    SetFilePointer(h,0,0,FILE_END);

    GetLocalTime(tm);
    line[0]=0; u_cat(line,sizeof line,"=== WheelModCE test build 0.1 loaded ");
    u_dec(num,tm[0]); u_cat(line,sizeof line,num); u_cat(line,sizeof line,"-");
    u_dec(num,tm[1]); u_cat(line,sizeof line,num); u_cat(line,sizeof line,"-");
    u_dec(num,tm[3]); u_cat(line,sizeof line,num); u_cat(line,sizeof line," ");
    u_dec(num,tm[4]); u_cat(line,sizeof line,num); u_cat(line,sizeof line,":");
    u_dec(num,tm[5]); u_cat(line,sizeof line,num); log_line(h,line);

    GetModuleFileNameA(0,exe,sizeof exe);
    line[0]=0; u_cat(line,sizeof line,"Game exe: "); u_cat(line,sizeof line,exe); log_line(h,line);
    line[0]=0; u_cat(line,sizeof line,"Build stamp: "); u_hex(num,*(const unsigned*)(base+pe+8),8); u_cat(line,sizeof line,num);
    u_cat(line,sizeof line,"  image size: "); u_hex(num,*(const unsigned*)(base+pe+24+56),8); u_cat(line,sizeof line,num);
    u_cat(line,sizeof line,"  loaded at: "); u_hex(num,(unsigned)(unsigned long)base,8); u_cat(line,sizeof line,num); log_line(h,line);

    if(!text){ log_line(h,"No .text section found - cannot scan."); CloseHandle(h); return; }
    for(i=0;i<2;i++){
        unsigned long at=0; int hits=ss_find(text,textlen,sigs[i],&at);
        line[0]=0; u_cat(line,sizeof line,"Gearbox "); u_cat(line,sizeof line,sigs[i]->name); u_cat(line,sizeof line,": ");
        u_dec(num,(unsigned)hits); u_cat(line,sizeof line,num); u_cat(line,sizeof line,hits==1?" match":" matches");
        if(hits==1){ unsigned rva=(unsigned)(text-base)+(unsigned)at;
            u_cat(line,sizeof line," at "); u_hex(num,0x400000+rva,8); u_cat(line,sizeof line,num);
            u_cat(line,sizeof line," (offset "); u_hex(num,rva,8); u_cat(line,sizeof line,num); u_cat(line,sizeof line,") - OK"); }
        else u_cat(line,sizeof line," - NOT USABLE, gearbox patch would stay off");
        log_line(h,line);
    }
    log_line(h,"Nothing was changed in the game (test build).");
    CloseHandle(h);
}

BOOL __stdcall DllMain(HMODULE hinst, DWORD reason, void *res){
    (void)res;
    if(reason==1){ g_self=hinst; DisableThreadLibraryCalls(hinst); run_check(); }
    return 1;
}
