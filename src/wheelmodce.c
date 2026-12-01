/* WheelModCE.dll - steering wheel, pedals and paddle gearbox for GTA IV / EFLC, without IV-SDK .NET.
   Loaded by the game itself (after WheelModCE-Patcher). Finds everything it needs in the game by
   signature scan, so it does not depend on one exe version.
   Build 0.2: steering, throttle, brake, clutch pedal, sequential gearbox on the paddles.
   Not yet: force feedback, button actions, on-screen display (see README). */
#include "win.h"
#include "util.h"
#include "sigscan.h"

typedef unsigned char u8;
#define VERSION "0.2.1"

/* ---------- car / ped layout (same in GTAIV.exe 1.0.7.0 and EFLC.exe 1.1.2.0, from IV-SDK) ---- */
#define V_MATRIX     0x20     /* CEntity::m_pMatrix, position at +0x30 */
#define V_ENGINE_RPM 0x688
#define V_HANDLING   0xE18
#define V_DRIVER     0xFA0
#define V_GAS        0x10C8
#define V_BRAKE      0x10CC
#define V_STEER      0x10D8   /* m_fSteerActual */
#define V_GEAR       0x10E0
#define V_CLUTCH     0x10F0
#define H_DRIVEGEARS 0x40
#define H_STEERLOCK  0x84
#define P_PLAYERINFO 0x228
#define PI_CONTROL   0x4BC    /* non-zero = game has taken control away (cutscene, arrest, ...) */

/* ---------- small helpers (no C library) ---------- */
static float fabsf_(float x){ return x<0?-x:x; }
static float minf(float a,float b){ return a<b?a:b; }
static float maxf(float a,float b){ return a>b?a:b; }
static float clampf(float x,float a,float b){ return x<a?a:(x>b?b:x); }
static float sqrtf_(float x){ float r; __asm__("fsqrt" : "=t"(r) : "0"(x)); return r; }
static int atoi_(const char*s){ int n=0,neg=0; while(*s==' ') s++; if(*s=='-'){neg=1;s++;} while(*s>='0'&&*s<='9') n=n*10+(*s++-'0'); return neg?-n:n; }
static float atof_(const char*s){ float n=0,f=0.1f; int neg=0; while(*s==' ') s++; if(*s=='-'){neg=1;s++;}
    while(*s>='0'&&*s<='9') n=n*10+(*s++-'0'); if(*s=='.'){ s++; while(*s>='0'&&*s<='9'){ n+=(*s++-'0')*f; f*=0.1f; } } return neg?-n:n; }
static unsigned hex_(const char*s){ unsigned n=0; int d; while(*s==' ') s++; while((d=ss_hex(*s))>=0){ n=n*16+(unsigned)d; s++; } return n; }
static float PI_=3.14159265f;

/* ---------- log ---------- */
static HMODULE g_self; static char g_dir[600];
static void logl(const char*a,const char*b){
    char p[700]; HANDLE h; DWORD w;
    u_cpy(p,sizeof p,g_dir); u_cat(p,sizeof p,"WheelModCE.log");
    h=CreateFileA(p,GENERIC_WRITE,FILE_SHARE_READ,0,OPEN_ALWAYS,0,0); if(h==INVALID_HANDLE_VALUE) return;
    SetFilePointer(h,0,0,FILE_END);
    WriteFile(h,a,u_len(a),&w,0); if(b) WriteFile(h,b,u_len(b),&w,0); WriteFile(h,"\r\n",2,&w,0); CloseHandle(h);
}
static void logh(const char*a,unsigned v,const char*c){ char t[12]; char l[300]; u_hex(t,v,8); l[0]=0; u_cat(l,sizeof l,a); u_cat(l,sizeof l,t); if(c) u_cat(l,sizeof l,c); logl(l,0); }

/* ---------- settings (WheelModCE.ini next to the DLL) ---------- */
static struct {
    unsigned vid,pid; int autodetect;
    int ax_steer,ax_thr,ax_brake,ax_clutch;          /* 0..5 = X Y Z R U V, -1 = none */
    int inv_steer,inv_thr,inv_brake,inv_clutch;
    float rot_deg,ratio,quick,steer_dz,pedal_dz,pedal_sat,reverse_speed;
    int btn_up,btn_down;
    int sequential, patch_gearbox, manual_clutch, throttle_cut, shift_ms; float clutch_in;
    int takeover_on_move;
} C;
static char g_ini[700];
static const char *DEFAULT_INI =
"; WheelModCE settings. Axes: X Y Z R U V (or none). Buttons: 1-32 (0 = none).\r\n"
"; Changes are read when the game starts.\r\n"
"[Device]\r\n"
"VID=044F   ; 044F = Thrustmaster. Leave as is: if this wheel is not connected, AutoDetect picks one\r\n"
"PID=B696   ; B696 = T248\r\n"
"AutoDetect=1   ; 1 = use the first wheel found (Thrustmaster, Logitech, Fanatec, Moza, ...), never an Xbox pad\r\n"
"\r\n[Axes]\r\n"
"SteerAxis=X\r\nThrottleAxis=Y\r\nBrakeAxis=Z\r\nClutchAxis=R   ; none = no clutch pedal\r\n"
"InvertSteer=0\r\nInvertThrottle=1   ; most pedals report full scale when released\r\nInvertBrake=1\r\nInvertClutch=1\r\n"
"\r\n[Tuning]\r\n"
"WheelRotationDeg=900   ; what the wheel is set to in its driver\r\n"
"SteeringRatio=2   ; wheel degrees per degree of front-wheel angle. Lower = quicker steering\r\n"
"SteerQuickness=1\r\nSteerDeadzone=0.02\r\nPedalDeadzone=0.03\r\nPedalSaturation=0.97\r\n"
"ReverseSpeed=1   ; m/s: below this you can shift into R and out of it\r\n"
"\r\n[Gearbox]\r\n"
"Sequential=1   ; 1 = you shift with the paddles (R-N-1-2-...), 0 = the game shifts\r\n"
"ShiftUpButton=2   ; T248 right paddle\r\nShiftDownButton=1   ; T248 left paddle\r\n"
"PatchGearbox=1   ; switch off GTA's own shifting for your car while you shift yourself\r\n"
"ClutchMode=Auto   ; Auto = the mod works the clutch, the pedal overrides it. Manual = only your pedal\r\n"
"ClutchInTime=0.35   ; seconds for the clutch to come back in after a shift\r\n"
"ThrottleCut=1\r\nShiftTimeMs=150\r\n"
"\r\n[Behaviour]\r\n"
"TakeOverOnlyWhenMoved=1   ; the wheel takes over the car once you move it, so a controller still works\r\n";

static void ini(const char*sec,const char*key,const char*def,char*out,int cap){
    int i; GetPrivateProfileStringA(sec,key,def,out,(DWORD)cap,g_ini);
    for(i=0;out[i];i++) if(out[i]==';'||out[i]=='\t'){ out[i]=0; break; }
    for(i=(int)u_len(out)-1;i>=0&&out[i]==' ';i--) out[i]=0;
}
static int ini_i(const char*s,const char*k,int d){ char b[64],t[16]; u_dec(t,(unsigned)d); ini(s,k,t,b,64);
    if(u_ieq(b,"true")) return 1; if(u_ieq(b,"false")) return 0; return atoi_(b); }
static float ini_f(const char*s,const char*k,float d){ char b[64]; ini(s,k,"",b,64); return b[0]?atof_(b):d; }
static int ini_axis(const char*s,const char*k,const char*d){ char b[16]; const char*n="XYZRUV"; int i; ini(s,k,d,b,16);
    for(i=0;i<6;i++) if(b[0]==n[i]||b[0]==n[i]+32) return i; return -1; }

static void load_settings(void){
    char b[64];
    u_cpy(g_ini,sizeof g_ini,g_dir); u_cat(g_ini,sizeof g_ini,"WheelModCE.ini");
    if(!u_exists(g_ini)){ HANDLE h=CreateFileA(g_ini,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0); DWORD w;
        if(h!=INVALID_HANDLE_VALUE){ WriteFile(h,DEFAULT_INI,u_len(DEFAULT_INI),&w,0); CloseHandle(h); logl("Wrote default WheelModCE.ini",0);} }
    ini("Device","VID","044F",b,64); C.vid=hex_(b); ini("Device","PID","B696",b,64); C.pid=hex_(b);
    C.autodetect=ini_i("Device","AutoDetect",1);
    C.ax_steer=ini_axis("Axes","SteerAxis","X"); C.ax_thr=ini_axis("Axes","ThrottleAxis","Y");
    C.ax_brake=ini_axis("Axes","BrakeAxis","Z"); C.ax_clutch=ini_axis("Axes","ClutchAxis","R");
    C.inv_steer=ini_i("Axes","InvertSteer",0); C.inv_thr=ini_i("Axes","InvertThrottle",1);
    C.inv_brake=ini_i("Axes","InvertBrake",1); C.inv_clutch=ini_i("Axes","InvertClutch",1);
    C.rot_deg=ini_f("Tuning","WheelRotationDeg",900); C.ratio=ini_f("Tuning","SteeringRatio",2); C.quick=ini_f("Tuning","SteerQuickness",1);
    C.steer_dz=ini_f("Tuning","SteerDeadzone",0.02f); C.pedal_dz=ini_f("Tuning","PedalDeadzone",0.03f); C.pedal_sat=ini_f("Tuning","PedalSaturation",0.97f);
    C.reverse_speed=ini_f("Tuning","ReverseSpeed",1);
    C.sequential=ini_i("Gearbox","Sequential",1); C.btn_up=ini_i("Gearbox","ShiftUpButton",2); C.btn_down=ini_i("Gearbox","ShiftDownButton",1);
    C.patch_gearbox=ini_i("Gearbox","PatchGearbox",1);
    ini("Gearbox","ClutchMode","Auto",b,64); C.manual_clutch=u_ieq(b,"manual");
    C.clutch_in=ini_f("Gearbox","ClutchInTime",0.35f); C.throttle_cut=ini_i("Gearbox","ThrottleCut",1); C.shift_ms=ini_i("Gearbox","ShiftTimeMs",150);
    C.takeover_on_move=ini_i("Behaviour","TakeOverOnlyWhenMoved",1);
}

/* ---------- wheel input (winmm joystick API: works with any DirectInput wheel) ---------- */
static const unsigned short WHEEL_MAKERS[]={0x044F,0x046D,0x0EB7,0x346E,0x16D0,0x0483,0x3670,0x2433,0x3416,0x11FF};
static struct { int id; unsigned vid,pid; unsigned mn[6],mx[6]; unsigned ax[6]; unsigned buttons; } W={-1};
static DWORD g_next_search;

static unsigned rdu(const u8*p){ return *(const unsigned*)p; }
static void wheel_find(void){
    unsigned n=joyGetNumDevs(), id; int best=-1,bestscore=0; u8 caps[728], bc[728];
    if(n>16) n=16;
    for(id=0;id<n;id++){
        unsigned short mid,pid; int score,k;
        if(joyGetDevCapsW(id,caps,sizeof caps)!=0) continue;
        mid=*(unsigned short*)caps; pid=*(unsigned short*)(caps+2);
        if(mid==C.vid&&pid==C.pid){ best=(int)id; for(k=0;k<728;k++) bc[k]=caps[k]; bestscore=99; break; }
        if(!C.autodetect||mid==0x045E) continue;               /* never an Xbox / Microsoft pad */
        score=0; for(k=0;k<(int)(sizeof WHEEL_MAKERS/2);k++) if(mid==WHEEL_MAKERS[k]) score=2;
        if(!score&&rdu(caps+136)>=3&&rdu(caps+92)>=6) score=1;  /* enough axes and buttons */
        if(score>bestscore){ bestscore=score; best=(int)id; for(k=0;k<728;k++) bc[k]=caps[k]; }
    }
    if(best<0) return;
    W.id=best; W.vid=*(unsigned short*)bc; W.pid=*(unsigned short*)(bc+2);
    W.mn[0]=rdu(bc+68); W.mx[0]=rdu(bc+72); W.mn[1]=rdu(bc+76); W.mx[1]=rdu(bc+80); W.mn[2]=rdu(bc+84); W.mx[2]=rdu(bc+88);
    W.mn[3]=rdu(bc+104); W.mx[3]=rdu(bc+108); W.mn[4]=rdu(bc+112); W.mx[4]=rdu(bc+116); W.mn[5]=rdu(bc+120); W.mx[5]=rdu(bc+124);
    { char l[120], t[12]; l[0]=0; u_cat(l,sizeof l,"Wheel found: VID "); u_hex(t,W.vid,4); u_cat(l,sizeof l,t);
      u_cat(l,sizeof l," PID "); u_hex(t,W.pid,4); u_cat(l,sizeof l,t);
      u_cat(l,sizeof l,bestscore==99?" (the one in WheelModCE.ini)":" (picked automatically)"); logl(l,0); }
}
static int wheel_poll(void){
    unsigned j[13]; int i;
    if(W.id<0) return 0;
    for(i=0;i<13;i++) j[i]=0; j[0]=52; j[1]=0xFF;              /* JOYINFOEX, JOY_RETURNALL */
    if(joyGetPosEx((unsigned)W.id,j)!=0){ W.id=-1; logl("Wheel disconnected",0); return 0; }
    for(i=0;i<6;i++) W.ax[i]=j[2+i]; W.buttons=j[8]; return 1;
}
static float axis01(int i){ float r,f; if(i<0||i>5) return 0; r=(float)W.mx[i]-(float)W.mn[i]; if(r<=0) return 0;
    f=((float)W.ax[i]-(float)W.mn[i])/r; return clampf(f,0,1); }
static int button(int n){ return n>=1&&n<=32&&(W.buttons&(1u<<(n-1))); }
static float pedal(int ax,int inv){ float f; if(ax<0) return 0; f=axis01(ax); if(inv) f=1-f; if(f<=C.pedal_dz) return 0;
    f=(f-C.pedal_dz)/maxf(0.01f,C.pedal_sat-C.pedal_dz); return minf(f,1); }
static float steer_in(void){ float s,a; if(C.ax_steer<0) return 0; s=axis01(C.ax_steer)*2-1; if(C.inv_steer) s=-s;
    a=fabsf_(s); if(a<=C.steer_dz) return 0; s=(s<0?-1:1)*(a-C.steer_dz)/(1-C.steer_dz); return clampf(s,-1,1); }

/* ---------- game hooks ---------- */
static u8 *g_text; static unsigned long g_textlen;
static void *(__cdecl *g_find_player)(void);
void *g_orig_process;                     /* used by the asm stub */
static u8 *g_up, *g_down; static u8 g_up_orig[6], g_down_orig[2], g_up_new[6], g_down_new[2];
static int g_gear_patch_ok, g_gear_patched;

static void gear_patch(int on){
    int i; if(!g_gear_patch_ok||on==g_gear_patched) return;
    for(i=0;i<6;i++) g_up[i]=on?g_up_new[i]:g_up_orig[i];
    for(i=0;i<2;i++) g_down[i]=on?g_down_new[i]:g_down_orig[i];
    g_gear_patched=on;
}

/* ---------- driving state ---------- */
static u8 *s_car;                  /* the player's car we last drove */
static int s_took_over, s_sel=1, s_up_was, s_down_was, s_active_frame;
static float s_ref_steer=-2, s_mod_clutch=1, s_speed, s_last_pos[3];
static DWORD s_shift_until, s_last_ms, s_last_pos_ms;
static int s_logged_drive;

static int wheel_controls(u8 *veh){
    u8 *ped, *pi;
    if(!g_find_player||W.id<0) return 0;
    ped=(u8*)g_find_player(); if(!ped) return 0;
    if(*(u8**)(veh+V_DRIVER)!=ped) return 0;
    pi=*(u8**)(ped+P_PLAYERINFO);
    if(pi&&*(unsigned*)(pi+PI_CONTROL)!=0) return 0;          /* cutscene, arrest, mission takes over */
    return 1;
}

/* before CAutomobile::Process: GTA's own shifting off for the player's car only */
void __cdecl wm_pre(u8 *veh){
    gear_patch(C.sequential&&C.patch_gearbox&&s_took_over&&veh==s_car&&s_active_frame&&wheel_controls(veh));
}

/* after CAutomobile::Process: our steering and pedals overwrite the game's */
void __cdecl wm_post(u8 *veh){
    DWORD now=GetTickCount(); float inS,inT,inB,inC,gas,brake,steer,lock,half,lockdeg,frac,ce; u8 *hd; int maxg,up,down,patched;
    gear_patch(0);
    if(W.id<0&&now>=g_next_search){ static int said; wheel_find(); g_next_search=now+5000;
        if(W.id<0&&!said){ logl("No wheel found yet (checked again every 5 seconds).",0); said=1; } }
    if(!wheel_controls(veh)){ if(veh==s_car){ s_active_frame=0; s_car=0; } return; }   /* left the car or the game took over: move the wheel again to take over */
    if(veh!=s_car){ s_car=veh; s_took_over=0; s_ref_steer=-2; s_sel=1; s_speed=0; s_last_pos_ms=0; s_mod_clutch=1; }
    if(!wheel_poll()) return;

    /* speed from the car's movement */
    { float *m=*(float**)(veh+V_MATRIX);
      if(m){ float *p=m+12; if(s_last_pos_ms&&now>s_last_pos_ms){ float dx=p[0]-s_last_pos[0],dy=p[1]-s_last_pos[1],dz=p[2]-s_last_pos[2];
                float v=sqrtf_(dx*dx+dy*dy+dz*dz)/((float)(now-s_last_pos_ms)/1000.0f); if(v<200) s_speed=s_speed*0.7f+v*0.3f; }
             if(now!=s_last_pos_ms){ s_last_pos[0]=p[0]; s_last_pos[1]=p[1]; s_last_pos[2]=p[2]; s_last_pos_ms=now; } } }

    inS=steer_in(); inT=pedal(C.ax_thr,C.inv_thr); inB=pedal(C.ax_brake,C.inv_brake); inC=C.ax_clutch>=0?pedal(C.ax_clutch,C.inv_clutch):0;
    if(!s_took_over){
        if(!C.takeover_on_move) s_took_over=1;
        else { if(s_ref_steer<-1.5f) s_ref_steer=inS; if(fabsf_(inS-s_ref_steer)>0.05f||inT>0.1f||inB>0.1f) s_took_over=1; }
        if(!s_took_over) return;
        if(!s_logged_drive){ logl("Wheel took over the car - driving with the wheel",0); s_logged_drive=1; }
    }
    s_active_frame=1;

    /* gearbox: R - N - 1 - 2 ...; R <-> N only when (nearly) stopped */
    hd=*(u8**)(veh+V_HANDLING);
    maxg=hd?(int)*(unsigned*)(hd+H_DRIVEGEARS):5; if(maxg<1) maxg=1; if(maxg>7) maxg=7;
    if(!C.sequential) maxg=1;
    if(s_sel>maxg) s_sel=maxg;
    up=C.sequential&&button(C.btn_up); down=C.sequential&&button(C.btn_down);
    { int shifted=0;
      if(up&&!s_up_was){ if(s_sel==-1){ if(s_speed<C.reverse_speed) s_sel=0; } else if(s_sel==0) s_sel=1;
                         else if(s_sel<maxg){ s_sel++; shifted=1; if(C.throttle_cut) s_shift_until=now+(DWORD)C.shift_ms; } }
      if(down&&!s_down_was){ if(s_sel>0){ s_sel--; shifted=1; } else if(s_sel==0&&s_speed<C.reverse_speed) s_sel=-1; }
      if(shifted) s_mod_clutch=0.1f;
      s_up_was=up; s_down_was=down; }
    patched=g_gear_patch_ok&&C.sequential&&C.patch_gearbox;

    gas = s_sel==-1 ? -inT : (s_sel==0 ? 0 : inT);
    brake=inB;
    if(now<s_shift_until) gas=0;
    ce = C.manual_clutch ? 1-inC : minf(now<s_shift_until?0:1, 1-inC);
    if(s_sel>0&&!patched) gas*=maxf(0,(ce-0.1f)/0.9f);

    /* steering: the wheel's range is matched to this car's steering lock */
    lock=hd?*(float*)(hd+H_STEERLOCK):0.6f; if(lock>3.2f) lock=lock*PI_/180; if(lock<=0) lock=0.6f;
    lockdeg=lock*180/PI_; half=maxf(90,C.rot_deg/2);
    lockdeg=minf(half,maxf(30,lockdeg*C.ratio/maxf(0.1f,C.quick)));
    frac=clampf(inS*half/lockdeg,-1,1);
    steer=-frac*lock;                                          /* GTA: positive = left */

    *(float*)(veh+V_STEER)=steer; *(float*)(veh+V_GAS)=gas; *(float*)(veh+V_BRAKE)=brake;
    if(s_sel==0||(ce<0.1f&&s_sel>0)) *(float*)(veh+V_ENGINE_RPM)=0.2f+0.8f*inT;   /* free revving */
    if(C.sequential&&s_sel>0){
        *(unsigned short*)(veh+V_GEAR)=(unsigned short)s_sel;
        if(patched){
            float dt=clampf((float)(now-s_last_ms)/1000.0f,0,0.1f), p=1-inC;
            s_mod_clutch=minf(1,s_mod_clutch+dt*0.9f/maxf(0.05f,C.clutch_in));
            if(p>0.97f) p=1;
            *(float*)(veh+V_CLUTCH)=minf(s_mod_clutch,p);
        }
    }
    s_last_ms=now;
}

/* the hooked call lands here: run wm_pre, the game's own CAutomobile::Process, then wm_post */
__asm__(
".text\n"
".globl _wm_car_stub\n"
"_wm_car_stub:\n"
"  pushl %ecx\n"
"  pushal\n"
"  pushl %ecx\n"
"  call _wm_pre\n"
"  addl $4, %esp\n"
"  popal\n"
"  movl (%esp), %ecx\n"
"  call *_g_orig_process\n"
"  pushal\n"
"  pushl 32(%esp)\n"
"  call _wm_post\n"
"  addl $4, %esp\n"
"  popal\n"
"  addl $4, %esp\n"
"  ret\n");
extern void wm_car_stub(void);

/* ---------- start-up ---------- */
static u8 *find(const wm_sig *s){
    unsigned long at=0; int n=ss_find(g_text,g_textlen,s,&at); char l[160], t[12];
    l[0]=0; u_cat(l,sizeof l,"  "); u_cat(l,sizeof l,s->name); u_cat(l,sizeof l,": ");
    if(n==1){ u_cat(l,sizeof l,"found at offset "); u_hex(t,(unsigned)(g_text+at-(u8*)GetModuleHandleA(0)),8); u_cat(l,sizeof l,t); logl(l,0); return g_text+at; }
    u_dec(t,(unsigned)n); u_cat(l,sizeof l,t); u_cat(l,sizeof l," matches - NOT USABLE"); logl(l,0); return 0;
}

static void start(void){
    u8 *base=(u8*)GetModuleHandleA(0), *sh, *site, *fp; unsigned pe, nsec, i; DWORD old; char exe[600];
    pe=*(unsigned*)(base+0x3c); nsec=*(unsigned short*)(base+pe+6); sh=base+pe+24+*(unsigned short*)(base+pe+20);
    logl("=== WheelModCE " VERSION " starting",0);
    GetModuleFileNameA(0,exe,sizeof exe); logl("Game exe: ",exe);
    load_settings();
    for(i=0;i<nsec;i++,sh+=40) if(sh[0]=='.'&&sh[1]=='t'&&sh[2]=='e'&&sh[3]=='x'&&sh[4]=='t'){ g_text=base+*(unsigned*)(sh+12); g_textlen=*(unsigned*)(sh+8); break; }
    if(!g_text){ logl("No code section found - mod stays off.",0); return; }
    logl("Looking for the game's code:",0);
    site=find(&WM_SIG_CAR_PROCESS); fp=find(&WM_SIG_FIND_PLAYER);
    g_up=find(&WM_SIG_SHIFT_UP); g_down=find(&WM_SIG_SHIFT_DOWN);
    if(!site||!fp||*site!=0xE8){ logl("Cannot hook the car processing - mod stays off for this game version.",0); return; }
    g_find_player=(void*(__cdecl*)(void))fp;

    /* gearbox jumps: jge rel32 -> jmp rel32+1 ; jle rel8 -> jmp rel8 */
    if(g_up&&g_down&&g_up[0]==0x0F&&g_up[1]==0x8D&&g_down[0]==0x7E){
        int rel=*(int*)(g_up+2)+1;
        for(i=0;i<6;i++) g_up_orig[i]=g_up[i]; for(i=0;i<2;i++) g_down_orig[i]=g_down[i];
        g_up_new[0]=0xE9; *(int*)(g_up_new+1)=rel; g_up_new[5]=0x90; g_down_new[0]=0xEB; g_down_new[1]=g_down[1];
        if(VirtualProtect(g_up,6,PAGE_EXECUTE_READWRITE,&old)&&VirtualProtect(g_down,2,PAGE_EXECUTE_READWRITE,&old)) g_gear_patch_ok=1;
    }
    logl(g_gear_patch_ok?"Gearbox: GTA's own shifting can be switched off for your car":"Gearbox: patch not possible here, GTA keeps shifting by itself",0);

    /* hook: call CAutomobile::Process -> call wm_car_stub */
    g_orig_process=site+5+*(int*)(site+1);
    if(!VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&old)){ logl("Cannot write the hook - mod stays off.",0); return; }
    *(int*)(site+1)=(int)((u8*)wm_car_stub-(site+5));
    VirtualProtect(site,5,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,5);
    logl("Hook installed. The wheel is looked for once the game is running.",0);
    /* NOT here: the joystick functions load other DLLs, which can freeze the game while it starts
       (Windows loader lock). The first search happens in wm_post, inside the running game. */
}

__declspec(dllexport) int __stdcall WheelModCE_Init(void){ return 0; }   /* referenced by the patched exe */

BOOL __stdcall DllMain(HMODULE hinst, DWORD reason, void *res){
    (void)res;
    if(reason==1){ g_self=hinst; DisableThreadLibraryCalls(hinst);
        GetModuleFileNameA(hinst,g_dir,sizeof g_dir); u_dirname(g_dir); start(); }
    if(reason==0) gear_patch(0);
    return 1;
}
