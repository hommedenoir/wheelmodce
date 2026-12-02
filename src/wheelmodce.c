/* WheelModCE.dll - steering wheel, pedals and paddle gearbox for GTA IV / EFLC, without IV-SDK .NET.
   Loaded by the game itself (after WheelModCE-Patcher). Finds everything it needs in the game by
   signature scan, so it does not depend on one exe version.
   Build 0.3: steering, throttle, brake, clutch pedal, sequential gearbox on the paddles, force feedback.
   Not yet: button actions, on-screen display (see README). */
#include "win.h"
#include "util.h"
#include "sigscan.h"
#include "ffb.h"
#include "hud.h"
#include "buttons.h"

typedef unsigned char u8;
#define VERSION "1.1.0-beta"

/* ---------- car / ped layout (same in GTAIV.exe 1.0.7.0 and EFLC.exe 1.1.2.0, from IV-SDK) ---- */
#define V_MATRIX     0x20     /* CEntity::m_pMatrix, position at +0x30 */
#define V_ENGINE_RPM 0x688
/* Complete Edition 1.2 moved everything from about car+0xDC0 up by -0x50 (g_vd = 0x50 there, 0 on 1.0.7.0/EFLC) */
int g_vd, g_pid;
#define V_HANDLING   (0xE18-g_vd)
#define V_DRIVER     (0xFA0-g_vd)
#define V_GAS        (0x10C8-g_vd)
#define V_BRAKE      (0x10CC-g_vd)
#define V_STEER      (0x10D8-g_vd)   /* m_fSteerActual */
#define V_GEAR       (0x10E0-g_vd)
#define V_CLUTCH     (0x10F0-g_vd)
#define V_FLAGS      (0xF64-g_vd)
#define H_DRIVEGEARS 0x40
#define H_STEERLOCK  0x84
#define H_TRACTION_LAT 0x9C
#define V_WHEELS     (0xFD0-g_vd)    /* CVehicleWheel*, count at +0xFD4, wheel size 0x170, flags at +0x164 */
#define V_WHEELCOUNT (0xFD4-g_vd)
#define P_PLAYERINFO 0x228
#define PI_CONTROL   (0x4BC+g_pid)   /* non-zero = game has taken control away (cutscene, arrest, ...) */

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
static float atan2f_(float y,float x){ float r; __asm__("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)"); return r; }
static float sinf_(float x){ float r; __asm__("fsin" : "=t"(r) : "0"(x)); return r; }
static float signf(float x){ return x<0?-1.0f:(x>0?1.0f:0.0f); }
static long long g_qpf;
static double now_s(void){ long long c; QueryPerformanceCounter(&c); return (double)c/(double)g_qpf; }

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
    int takeover_on_move, debug_log, ffb_log, show_hud, show_inputs, hud_hidden; float hud_scale, hud_x, hud_y;
    int ffb_on, ffb_invert, air_light; float ffb_gain, spring_min, spring_max, spring_full, damper_max, damper_min, damper_fade,
          lock_str, sat_damp, sat_wheel_deg, sat_gain, sat_full, sat_peak, detail_gain, coll_gain, coll_g;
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
"TakeOverOnlyWhenMoved=1   ; the wheel takes over the car once you move it, so a controller still works\r\n"
"DebugLog=0   ; 1 = write what the car does twice a second to WheelModCE-drive.log (for testing)\r\n"
"FfbLog=0   ; 1 = write every part of the force 25 times a second to WheelModCE-ffb.log (for testing)\r\n"
"\r\n[ButtonMap]\r\n"
"; Wheel buttons (Button1..Button32) and D-pad (PovUp, PovRight, PovDown, PovLeft). The gear display shows the number\r\n"
"; of the last button you pressed for 3 seconds (D-pad = P1 up, P2 right, P3 down, P4 left).\r\n"
"; Actions: none, Horn, Hazards, IndicatorLeft, IndicatorRight, Headlights (auto/on/off), Siren, InteriorLight,\r\n"
";          WheelOnOff (same as F7), InputsOnOff (display: everything -> gear only -> off), Key:<key> = hold that key,\r\n"
";          e.g. Key:Up (phone), Key:V (camera), Key:F (get out)\r\n"
"; Thrustmaster T248: buttons not listed here use the T248 layout (Cross = siren, Share = display mode, Options = get out,\r\n"
";   L2 = headlights, PS = camera, E+ = phone, L3 = horn). Set a button to none to switch its action off.\r\n"
"HornKey=G   ; the game's horn key (GTA IV settings > controls)\r\n"
"PovUp=Hazards\r\nPovRight=IndicatorRight\r\nPovDown=none\r\nPovLeft=IndicatorLeft\r\n"
"\r\n[Display]\r\n"
"ShowHud=1   ; gear, speed and rev bar in the bottom right corner while you drive with the wheel\r\n"
"HudScale=1   ; size of the display\r\n"
"HudX=91.9   ; where the middle of the display sits: 0 = left edge, 50 = middle, 100 = right edge of the screen\r\n"
"HudY=88.5   ; 0 = top, 100 = bottom. Example: HudX=50 HudY=92 = bottom middle, clear of the radar and the phone\r\n"
"ShowInputs=0   ; 1 = bars for clutch (blue), brake (red), throttle (green), force feedback (orange) and steering next to the display\r\n"
"\r\n[ForceFeedback]\r\n"
"FfbEnabled=1\r\nFfbGain=0.4   ; overall strength. Tested with the Thrustmaster panel at 100% (Overall + Constant). Raise it if the wheel feels loose\r\n"
"FfbInvert=0   ; set to 1 if the wheel pushes AWAY from the centre instead of towards it\r\n"
"SpringMin=0.2   ; centring force when standing still (0..1)\r\nSpringMax=0.7   ; centring at speed (0..1)\r\nSpringFullSpeed=30   ; m/s\r\n"
"DamperMax=0.8   ; heaviness when standing still (0..1)\r\nDamperMin=0.18   ; heaviness at speed\r\nDamperFadeSpeed=15   ; m/s\r\n"
"SoftLockStrength=1   ; resistance at the car's steering lock\r\n"
"SatGain=0.8   ; tyre force: weight in corners, goes light when the front slides\r\n"
"SatDamping=0.6   ; damping that grows with speed and with quick steering, stops the wheel swinging past the centre\r\n"
"SatWheelDeg=45   ; the tyre force needs at least this many degrees of steering-wheel movement to build up fully\r\nSatFullSpeed=12   ; m/s\r\nSatPeakDeg=0   ; 0 = from the car's handling\r\n"
"DetailGain=0.4   ; bumps and body movement\r\nCollisionGain=0.8   ; jolt when you hit something\r\nCollisionG=3   ; how hard an impact must be, in g\r\n"
"AirMakesLight=1   ; steering goes light when the front wheels leave the ground\r\n";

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
    buttons_load(g_ini,0);
    C.debug_log=ini_i("Behaviour","DebugLog",0);
    C.ffb_log=ini_i("Behaviour","FfbLog",0);
    C.show_hud=ini_i("Display","ShowHud",1); C.hud_scale=ini_f("Display","HudScale",1); C.hud_x=ini_f("Display","HudX",91.9f); C.hud_y=ini_f("Display","HudY",88.5f); C.show_inputs=ini_i("Display","ShowInputs",0);
    C.ffb_on=ini_i("ForceFeedback","FfbEnabled",1); C.ffb_gain=ini_f("ForceFeedback","FfbGain",0.4f); C.ffb_invert=ini_i("ForceFeedback","FfbInvert",0);
    C.spring_min=ini_f("ForceFeedback","SpringMin",0.2f); C.spring_max=ini_f("ForceFeedback","SpringMax",0.7f); C.spring_full=ini_f("ForceFeedback","SpringFullSpeed",30);
    C.damper_max=ini_f("ForceFeedback","DamperMax",0.8f); C.damper_min=ini_f("ForceFeedback","DamperMin",0.18f); C.damper_fade=ini_f("ForceFeedback","DamperFadeSpeed",15);
    C.lock_str=ini_f("ForceFeedback","SoftLockStrength",1); C.sat_gain=ini_f("ForceFeedback","SatGain",0.8f); C.sat_damp=ini_f("ForceFeedback","SatDamping",0.6f); C.sat_wheel_deg=ini_f("ForceFeedback","SatWheelDeg",45); C.sat_full=ini_f("ForceFeedback","SatFullSpeed",12);
    C.sat_peak=ini_f("ForceFeedback","SatPeakDeg",0); C.detail_gain=ini_f("ForceFeedback","DetailGain",0.4f);
    C.coll_gain=ini_f("ForceFeedback","CollisionGain",0.8f); C.coll_g=ini_f("ForceFeedback","CollisionG",3); C.air_light=ini_i("ForceFeedback","AirMakesLight",1);
}

/* ---------- wheel input (winmm joystick API: works with any DirectInput wheel) ---------- */
static const unsigned short WHEEL_MAKERS[]={0x044F,0x046D,0x0EB7,0x346E,0x16D0,0x0483,0x3670,0x2433,0x3416,0x11FF};
static struct { int id; unsigned vid,pid; unsigned mn[6],mx[6]; unsigned ax[6]; unsigned buttons, pov; } W={-1};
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
    W.id=best;
    if(*(unsigned short*)bc==0x044F&&*(unsigned short*)(bc+2)==0xB696) buttons_load(g_ini,1); W.vid=*(unsigned short*)bc; W.pid=*(unsigned short*)(bc+2);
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
    for(i=0;i<6;i++) W.ax[i]=j[2+i]; W.buttons=j[8]; W.pov=j[10]; return 1;
}
static float axis01(int i){ float r,f; if(i<0||i>5) return 0; r=(float)W.mx[i]-(float)W.mn[i]; if(r<=0) return 0;
    f=((float)W.ax[i]-(float)W.mn[i])/r; return clampf(f,0,1); }
static int button(int n){ return n>=1&&n<=32&&(W.buttons&(1u<<(n-1))); }
static float pedal(int ax,int inv){ float f; if(ax<0) return 0; f=axis01(ax); if(inv) f=1-f; if(f<=C.pedal_dz) return 0;
    f=(f-C.pedal_dz)/maxf(0.01f,C.pedal_sat-C.pedal_dz); return minf(f,1); }
static float steer_in(void){ float s,a; if(C.ax_steer<0) return 0; s=axis01(C.ax_steer)*2-1; if(C.inv_steer) s=-s;
    a=fabsf_(s); if(a<=C.steer_dz) return 0; s=(s<0?-1:1)*(a-C.steer_dz)/(1-C.steer_dz); return clampf(s,-1,1); }

/* ---------- game hooks ---------- */
static u8 *g_text; static unsigned long g_textlen; static void **g_pdev;
static void *(__cdecl *g_find_player)(void);
void *g_orig_process;                     /* used by the asm stub */
static u8 *g_up, *g_down; static int g_gear_patch_ok, g_v12;
/* GTA's gear selection (runs in the physics step, not inside our hook) jumps to these stubs at
   its "shift up" and "shift down" decisions. They skip the shift only for g_block_car, the
   player's car while it is driven with the wheel in sequential mode; every other car shifts as usual. */
void *g_block_car, *g_block_trans, *g_up_cont, *g_up_skip, *g_down_cont, *g_down_skip;
static void gear_patch(int on){ (void)on; }   /* kept for the call sites; blocking is per car via g_block_car */

/* ---------- driving state ---------- */
static float g_lock_rad=0.6f;
static volatile DWORD g_post_ms;   /* this car's steering lock in radians (for the force feedback) */
static u8 *s_car;                  /* the player's car we last drove */
static int s_took_over, s_sel=1, s_up_was, s_down_was, s_active_frame;
static float s_ref_steer=-2, s_mod_clutch=1, s_speed, s_last_pos[3];
static DWORD s_shift_until, s_last_ms, s_last_pos_ms;
static int s_logged_drive, s_enabled=1, s_f7_was, s_new_car_btn;

static int wheel_controls(u8 *veh){
    u8 *ped, *pi;
    if(!g_find_player||W.id<0) return 0;
    ped=(u8*)g_find_player(); if(!ped) return 0;
    if(*(u8**)(veh+V_DRIVER)!=ped) return 0;
    pi=*(u8**)(ped+P_PLAYERINFO);
    if(pi&&*(unsigned*)(pi+PI_CONTROL)!=0) return 0;          /* cutscene, arrest, mission takes over */
    return 1;
}


static float snap_pre[8], snap_post[8];
/* ---------- test log: what the pedals say and what the car does, twice a second ---------- */
static void ftoa2(char *o, float v){ char t[16]; int neg=v<0; unsigned w, f; if(neg) v=-v; if(v>99999) v=99999;
    w=(unsigned)v; f=(unsigned)((v-(float)w)*100+0.5f); if(f>=100){ w++; f-=100; }
    o[0]=0; if(neg) u_cat(o,16,"-"); u_dec(t,w); u_cat(o,16,t); u_cat(o,16,"."); if(f<10) u_cat(o,16,"0"); u_dec(t,f); u_cat(o,16,t); }
static DWORD d_next;
static void drive_log(u8 *veh, float inT, float inB, float inC, float gas, float brake){
    char l[900], n[16], p[700]; HANDLE h; DWORD w, now=GetTickCount(); unsigned short gg; float gc, rpm;
    if(!C.debug_log||now<d_next) return; d_next=now+500;
    gg=*(unsigned short*)(veh+V_GEAR); gc=*(float*)(veh+V_CLUTCH); rpm=*(float*)(veh+V_GEAR+4);   /* transmission revs */
    l[0]=0;
    u_cat(l,sizeof l,"t="); u_dec(n,now/100%100000); u_cat(l,sizeof l,n);
    u_cat(l,sizeof l," speed="); ftoa2(n,s_speed); u_cat(l,sizeof l,n);
    u_cat(l,sizeof l," pedals T/B/C="); ftoa2(n,inT); u_cat(l,sizeof l,n); u_cat(l,sizeof l,"/"); ftoa2(n,inB); u_cat(l,sizeof l,n); u_cat(l,sizeof l,"/"); ftoa2(n,inC); u_cat(l,sizeof l,n);
    u_cat(l,sizeof l," raw Y/Z/R="); u_dec(n,W.ax[1]); u_cat(l,sizeof l,n); u_cat(l,sizeof l,"/"); u_dec(n,W.ax[2]); u_cat(l,sizeof l,n); u_cat(l,sizeof l,"/"); u_dec(n,W.ax[3]); u_cat(l,sizeof l,n);
    u_cat(l,sizeof l," out gas/brake="); ftoa2(n,gas); u_cat(l,sizeof l,n); u_cat(l,sizeof l,"/"); ftoa2(n,brake); u_cat(l,sizeof l,n);
    u_cat(l,sizeof l," gear mine/game="); if(s_sel<0) u_cat(l,sizeof l,"R"); else { u_dec(n,(unsigned)s_sel); u_cat(l,sizeof l,n); }
    u_cat(l,sizeof l,"/"); u_dec(n,gg); u_cat(l,sizeof l,n);
    u_cat(l,sizeof l," clutch="); ftoa2(n,gc); u_cat(l,sizeof l,n);
    u_cat(l,sizeof l," rpm="); ftoa2(n,rpm); u_cat(l,sizeof l,n);
    u_cat(l,sizeof l," ffb="); ftoa2(n,ffb_last_force()); u_cat(l,sizeof l,n);
    { int k, j; float *sn[2]={snap_pre,snap_post}; const char *nm[2]={" | before-process: "," | after-process: "};
      const char *lab[8]={"gear=","flags=","revs=","clutch=","thr_used=","gas=","brake=","vflags="};
      for(k=0;k<2;k++){ u_cat(l,sizeof l,nm[k]); for(j=0;j<8;j++){ u_cat(l,sizeof l,lab[j]); ftoa2(n,sn[k][j]); u_cat(l,sizeof l,n); u_cat(l,sizeof l," "); } } }
    u_cpy(p,sizeof p,g_dir); u_cat(p,sizeof p,"WheelModCE-drive.log");
    h=CreateFileA(p,GENERIC_WRITE,FILE_SHARE_READ,0,OPEN_ALWAYS,0,0); if(h==INVALID_HANDLE_VALUE) return;
    SetFilePointer(h,0,0,FILE_END); WriteFile(h,l,u_len(l),&w,0); WriteFile(h,"\r\n",2,&w,0); CloseHandle(h);
}
static void motion_update(u8 *veh, float gas_in, float steer_in_, int gear);
static int m_valid; static float m_vslow[3];
static void ffb_frame(u8 *veh, u8 *hd, float steer_rad, float lockdeg, float half);

static void snap(u8 *veh, float *o){ u8 *t=veh+V_GEAR;
    o[0]=*(unsigned short*)t; o[1]=*(unsigned short*)(t+2); o[2]=*(float*)(t+4); o[3]=*(float*)(t+0x10);
    o[4]=*(float*)(t+0x14); o[5]=*(float*)(veh+V_GAS); o[6]=*(float*)(veh+V_BRAKE); o[7]=(float)((*(unsigned*)(veh+V_FLAGS))&0xFF); }
void __cdecl wm_pre(u8 *veh){ if(veh==s_car&&s_active_frame) snap(veh,snap_pre); }

/* after CAutomobile::Process: our steering and pedals overwrite the game's */
void __cdecl wm_post(u8 *veh){
    DWORD now=GetTickCount(); float inS,inT,inB,inC,gas,brake,steer,lock,half,lockdeg,frac,ce; u8 *hd; int maxg,up,down,patched;
    gear_patch(0);
    if(veh==s_car&&s_active_frame) snap(veh,snap_post);
    if(W.id<0&&now>=g_next_search){ static int said; wheel_find(); g_next_search=now+5000;
        if(W.id<0&&!said){ logl("No wheel found yet (checked again every 5 seconds).",0); said=1; } }
    /* F7 or a WheelOnOff button: wheel on/off */
    if(W.id>=0&&g_find_player&&*(u8**)(veh+V_DRIVER)==(u8*)g_find_player()){
        int f7=(GetAsyncKeyState(0x76)&0x8000)!=0;
        if(!s_enabled&&wheel_poll()) buttons_check_toggle(W.buttons,W.pov);
        if((f7&&!s_f7_was)||buttons_toggle_requested()){ s_enabled=!s_enabled; logl(s_enabled?"Wheel switched on":"Wheel switched off (F7 or WheelOnOff to switch back on)",0);
            if(!s_enabled){ s_active_frame=0; s_car=0; g_block_car=0; g_block_trans=0; ffb_set(0); HUD.visible=0; buttons_release(); } }
        s_f7_was=f7;
        if(!s_enabled) return; }
    if(!wheel_controls(veh)){ if(veh==s_car){ s_active_frame=0; s_car=0; g_block_car=0; g_block_trans=0; ffb_set(0); HUD.visible=0; buttons_release(); } return; }   /* left the car or the game took over: move the wheel again to take over */
    { static u8 *last_btn_car; if(veh!=last_btn_car){ last_btn_car=veh; s_new_car_btn=1; } }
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
        if(!s_took_over){ g_block_car=0; g_block_trans=0; ffb_set(0); HUD.visible=0; return; }
        if(!s_logged_drive){ logl("Wheel took over the car - driving with the wheel",0); s_logged_drive=1; }
    }
    s_active_frame=1;
    buttons_update(veh,W.buttons,W.pov,s_new_car_btn); s_new_car_btn=0;
    g_block_car=(C.sequential&&C.patch_gearbox&&g_gear_patch_ok)?veh:0;
    g_block_trans=g_block_car?veh+V_GEAR:0;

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
    g_lock_rad=lock;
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
    motion_update(veh,inT,inS,s_sel);
    if(m_valid) s_speed=sqrtf_(m_vslow[0]*m_vslow[0]+m_vslow[1]*m_vslow[1]+m_vslow[2]*m_vslow[2]);   /* steadier than the per-frame estimate */
    ffb_frame(veh,hd,steer,lockdeg,half);
    if(C.show_hud){ static int tried; if(!tried){ char st[120]; tried=1;
            if(hud_install(g_pdev,st,sizeof st)) logl("Gear display ready",0); else logl("Gear display not available: ",st); }
        HUD.gear=s_sel; HUD.maxgear=maxg; HUD.speed_kmh=s_speed*3.6f; HUD.revs=*(float*)(veh+V_GEAR+4); HUD.scale=C.hud_scale; HUD.posx=C.hud_x; HUD.posy=C.hud_y;
        if(buttons_inputs_toggle()){                 /* Share/Create: everything -> gear display only -> nothing -> everything */
            if(!C.hud_hidden&&C.show_inputs) C.show_inputs=0; else if(!C.hud_hidden) C.hud_hidden=1; else { C.hud_hidden=0; C.show_inputs=1; } }
        HUD.show_inputs=C.show_inputs; HUD.in_t=inT; HUD.in_b=inB; HUD.in_c=inC; HUD.ffb=ffb_last_force(); HUD.steer=inS; HUD.last_btn=(buttons_last_pressed()&&GetTickCount()-buttons_last_time()<3000)?buttons_last_pressed():0;
        HUD.visible=!C.hud_hidden; g_post_ms=GetTickCount(); }
    { static DWORD chk; static int said; if(C.show_hud&&!said){ if(!chk) chk=GetTickCount()+5000; else if(GetTickCount()>chk){ char b[80], n[12];
          int d_,sc_,es_; char b2[200];
          b[0]=0; u_cat(b,80,"Gear display: drawn "); u_dec(n,(unsigned)hud_frames()); u_cat(b,80,n); u_cat(b,80," times in 5 s"); logl(b,0);
          hud_counts(&d_,&sc_,&es_); b2[0]=0; u_cat(b2,200,"  calls seen: device Present "); u_dec(n,(unsigned)d_); u_cat(b2,200,n);
          u_cat(b2,200,", swap chain Present "); u_dec(n,(unsigned)sc_); u_cat(b2,200,n); u_cat(b2,200,", EndScene "); u_dec(n,(unsigned)es_); u_cat(b2,200,n); logl(b2,0); said=1; } } }
    drive_log(veh,inT,inB,inC,gas,brake);
    s_last_ms=now;
}

/* ---------- car motion: from the car's matrix (position + orientation), no game script functions ---- */
static u8 *m_car; static double m_start, m_crash_until;
static float m_lng, m_lat, m_yaw, m_rollrate, m_rollsmooth, m_crash;
static int cal_row=1, cal_sign=1, cal_done, cal_n; static float cal_sum[2];
/* history of the car's position and orientation. Speeds are measured over a time window
   (frame-to-frame differences jitter badly: the game's physics step and our clock don't line up,
   which made fake "crashes" fire constantly and the wheel shake) */
#define HN 64
static struct { double t; float p[3], head, roll; } H[HN]; static int h_n, h_i;
static struct { double t; float lng, lat; } A[HN]; static int a_n, a_i;
static int hist_back(double age){ int k, j; for(k=1;k<h_n;k++){ j=(h_i-k+HN)%HN; if(H[(h_i+HN)%HN].t-H[j].t>=age) return j; } return -1; }

static void motion_update(u8 *veh, float gas_in, float steer_in_, int gear){
    float *m=*(float**)(veh+V_MATRIX), *f, *r, fx, fy, fl, head, roll; double t=now_s(); int i, cur, jf, js;
    if(!m){ m_valid=0; return; }
    if(veh!=m_car||(h_n&&t-H[h_i].t>0.25)){ m_car=veh; m_start=t; h_n=0; a_n=0; m_valid=0; m_yaw=m_rollrate=m_rollsmooth=0; }

    f=m+4*cal_row; r=m+4*(1-cal_row);
    fl=sqrtf_(f[0]*f[0]+f[1]*f[1]); if(fl<0.01f) fl=1;
    fx=f[0]/fl*cal_sign; fy=f[1]/fl*cal_sign;
    head=atan2f_(fy,fx);
    roll=atan2f_(r[2],sqrtf_(r[0]*r[0]+r[1]*r[1]))*180/PI_;

    /* only store a new sample when the car has actually moved or 20 ms passed */
    cur=h_i;
    if(!h_n||H[cur].p[0]!=m[12]||H[cur].p[1]!=m[13]||t-H[cur].t>0.02){
        h_i=h_n?(h_i+1)%HN:0; if(h_n<HN) h_n++;
        H[h_i].t=t; for(i=0;i<3;i++) H[h_i].p[i]=m[12+i]; H[h_i].head=head; H[h_i].roll=roll; }
    jf=hist_back(0.06); js=hist_back(0.25);
    if(jf<0){ m_valid=0; return; }

    { float dt=(float)(H[h_i].t-H[jf].t), v[3], dh, dr;
      for(i=0;i<3;i++) v[i]=(H[h_i].p[i]-H[jf].p[i])/dt;
      m_lng=v[0]*fx+v[1]*fy; m_lat=v[0]*fy-v[1]*fx;
      dh=H[h_i].head-H[jf].head; if(dh>PI_) dh-=2*PI_; if(dh<-PI_) dh+=2*PI_;
      m_yaw=-dh/dt;                                         /* heading grows to the left */
      dr=H[h_i].roll-H[jf].roll; m_rollrate=dr/dt; m_rollsmooth=m_rollsmooth*0.9f+m_rollrate*0.1f;
      /* forward axis check while driving straight (default row 1) */
      { float vxy=sqrtf_(v[0]*v[0]+v[1]*v[1]);
        if(!cal_done&&vxy>8&&gas_in>0.3f&&gear>=1&&fabsf_(steer_in_)<0.15f){ int k;
          for(k=0;k<2;k++){ float *row=m+4*k, l=sqrtf_(row[0]*row[0]+row[1]*row[1]); if(l>0.01f) cal_sum[k]+=(row[0]*v[0]+row[1]*v[1])/(l*vxy); }
          if(++cal_n>=90){ int best=fabsf_(cal_sum[0])>fabsf_(cal_sum[1])?0:1; float avg=fabsf_(cal_sum[best])/cal_n;
            if(avg>0.85f){ cal_row=best; cal_sign=cal_sum[best]<0?-1:1; cal_done=1;
              logl(best==1&&cal_sign==1?"Motion check OK: forward = matrix row 1":"Motion check: forward direction corrected",0); }
            cal_n=0; cal_sum[0]=cal_sum[1]=0; } } } }

    /* crashes: change of the 200 ms-averaged velocity over 200 ms */
    if(js>=0){ float dt=(float)(H[h_i].t-H[js].t), vs[3], lng, lat; int ja, k;
      for(i=0;i<3;i++) vs[i]=(H[h_i].p[i]-H[js].p[i])/dt;
      for(i=0;i<3;i++) m_vslow[i]=vs[i];
      lng=vs[0]*fx+vs[1]*fy; lat=vs[0]*fy-vs[1]*fx;
      a_i=a_n?(a_i+1)%HN:0; if(a_n<HN) a_n++; A[a_i].t=t; A[a_i].lng=lng; A[a_i].lat=lat;
      ja=-1; for(k=1;k<a_n;k++){ int j=(a_i-k+HN)%HN; if(t-A[j].t>=0.2){ ja=j; break; } }
      if(ja>=0){ float da=(float)(t-A[ja].t), al=(lng-A[ja].lng)/da, at=(lat-A[ja].lat)/da, g=sqrtf_(al*al+at*at)/9.81f;
        if(t-m_start>1.5&&g>C.coll_g&&t>m_crash_until+0.3){
            float strength=minf(1,0.4f+maxf(0,g-C.coll_g)/6), dir=fabsf_(at)>2?-signf(at):1.0f;
            m_crash=dir*strength; m_crash_until=t+0.25;
            { static int nlog; if(nlog<20){ char b[60], n[16]; b[0]=0; u_cat(b,60,"Crash jolt: "); ftoa2(n,g); u_cat(b,60,n); u_cat(b,60," g"); logl(b,0); nlog++; } } } } }
    m_valid=1;
}

/* front wheels on the ground (for "steering goes light in the air"); -1 if unknown */
static int readable(const void *a, unsigned long len){
    unsigned mbi[7]; if(!a) return 0;
    if(VirtualQuery(a,mbi,sizeof mbi)!=sizeof mbi) return 0;
    if(mbi[4]!=0x1000) return 0; if(mbi[5]&0x101) return 0; if(!(mbi[5]&0xEE)) return 0;
    return (unsigned long)a+len<=mbi[0]+mbi[3];
}
static u8 *w_car; static int w_mode;   /* 0 unknown, 1 array of wheels, 2 array of pointers, -1 none */
static float front_grounded(u8 *veh){
    u8 *wp=*(u8**)(veh+V_WHEELS); unsigned n=*(unsigned*)(veh+V_WHEELCOUNT), i; int front=0, ground=0;
    if(veh!=w_car){ w_car=veh; w_mode=0; }
    if(w_mode<0||!wp||n<2||n>10) return -1;
    if(w_mode==0){
        int ok=1; for(i=0;i<n&&ok;i++){ u8 *w=((u8**)wp)[i]; float rad; if(!readable(w,0x170)){ ok=0; break; } rad=*(float*)(w+8); if(!(rad>0.1f&&rad<2.5f)) ok=0; }
        if(ok&&readable(wp,n*4)) w_mode=2;
        else { ok=readable(wp,n*0x170); for(i=0;i<n&&ok;i++){ float rad=*(float*)(wp+i*0x170+8); if(!(rad>0.1f&&rad<2.5f)) ok=0; } w_mode=ok?1:-1; }
        { static int said; if(!said){ logl(w_mode==2?"Wheels: list of pointers":w_mode==1?"Wheels: array":"Wheels: layout not recognised, AirMakesLight off",0); said=1; } }
        if(w_mode<0) return -1;
    }
    for(i=0;i<n;i++){ u8 *w=w_mode==2?((u8**)wp)[i]:wp+i*0x170; unsigned fl=*(unsigned*)(w+0x164);
        if(fl&(1u<<12)) continue; front++; if(fl&2u) ground++; }
    return front?(float)ground/front:-1;
}

/* ---------- force model (same as wheelmodIV) ---------- */
static float f_lastx, f_vel; static double f_t; static DWORD g_next_ffb; static volatile DWORD g_drive_ms; static int f_seen_ground;
static char g_ffb_status[120];
static float sat_curve(float u){ float a=fabsf_(u), mm; if(a<=1) mm=sinf_(a*PI_/2); else mm=maxf(0.25f,1-(a-1)*0.75f); return signf(u)*mm; }

static DWORD fl_next; static HANDLE fl_h;
static void ffb_log(float x,float vel,float fs,float fd,float fk,float fsat,float fdet,float fc,float force,float steer_rad,float slip){
    char l[400], n[16], p[700]; DWORD w, now=GetTickCount(); float v[13]; const char *lab[13]={"x=","vel=","spring=","damp=","lock=","tyre=","detail=","crash=","total=","steer=","slip=","lat=","yaw="}; int i;
    if(!C.ffb_log||now<fl_next) return; fl_next=now+40;
    if(!fl_h){ u_cpy(p,sizeof p,g_dir); u_cat(p,sizeof p,"WheelModCE-ffb.log");
        fl_h=CreateFileA(p,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_ALWAYS,0,0); if(fl_h==INVALID_HANDLE_VALUE){ fl_h=0; C.ffb_log=0; return; } }
    v[0]=x; v[1]=vel; v[2]=fs; v[3]=fd; v[4]=fk; v[5]=fsat; v[6]=fdet; v[7]=fc; v[8]=force; v[9]=steer_rad; v[10]=slip; v[11]=m_lat; v[12]=m_yaw;
    l[0]=0; u_cat(l,sizeof l,"ms="); u_dec(n,now%10000000); u_cat(l,sizeof l,n); u_cat(l,sizeof l," v="); ftoa2(n,m_lng); u_cat(l,sizeof l,n);
    for(i=0;i<13;i++){ u_cat(l,sizeof l," "); u_cat(l,sizeof l,lab[i]); ftoa2(n,v[i]*(i==0||i==1||i==9||i==10?100:1)); u_cat(l,sizeof l,n); }
    u_cat(l,sizeof l,"\r\n"); WriteFile(fl_h,l,u_len(l),&w,0);
}
static void ffb_frame(u8 *veh, u8 *hd, float steer_rad, float lockdeg, float half){
    float x, dt, vel, speed, spring, damper, lockfrac, fs, fd, fk, fsat=0, fdet=0, fc=0, over, force, slip_l=0; double t=now_s();
    if(!C.ffb_on) return;
    if(!ffb_ready()){
        DWORD now=GetTickCount(); HWND h; DWORD pid=0; char st[120];
        if(now<g_next_ffb) return; g_next_ffb=now+5000;
        h=GetForegroundWindow(); if(h) GetWindowThreadProcessId(h,&pid);
        if(!h||pid!=GetCurrentProcessId()){ return; }
        if(ffb_init(W.vid,W.pid,h,st,sizeof st)) logl("Force feedback running",0);
        else if(!u_ieq(st,g_ffb_status)){ logl("Force feedback not started: ",st); }
        u_cpy(g_ffb_status,sizeof g_ffb_status,st);
        return;
    }
    x=axis01(C.ax_steer<0?0:C.ax_steer)*2-1;                     /* raw device direction */
    dt=(float)(t-f_t); if(f_t==0||dt>0.25f||dt<=0){ f_lastx=x; dt=0.016f; }
    vel=(x-f_lastx)/dt; f_vel=f_vel*0.6f+vel*0.4f; f_lastx=x; f_t=t;

    speed=fabsf_(s_speed);
    spring=C.spring_min+(C.spring_max-C.spring_min)*minf(1,speed/maxf(1,C.spring_full));
    damper=C.damper_max+(C.damper_min-C.damper_max)*minf(1,speed/maxf(1,C.damper_fade));
    lockfrac=minf(1,lockdeg/half);
    fs=-spring*clampf(x/lockfrac,-1,1);
    fd=-damper*clampf(f_vel*0.5f,-1,1);
    /* damping against the tyre force: measured in "full locks per second", so quick steering
       (small lock in wheel degrees, stiff tyre force at the wheel) gets more damping */
    fd+=-C.sat_damp*clampf((m_lng-1)/maxf(1,C.sat_full-1),0,1)*clampf(f_vel*0.25f/maxf(0.02f,lockfrac),-1,1);
    over=fabsf_(x)-lockfrac; fk=over>0?-signf(x)*minf(1,over*25)*C.lock_str:0;
    if(m_valid){
        float raw=hd?*(float*)(hd+H_TRACTION_LAT):0, peak=C.sat_peak>0?C.sat_peak*PI_/180:(raw>1.5f?raw*PI_/180:raw);
        float latf, travel, slip, fade, grip=1, hp;
        if(peak<0.1f||peak>0.6f) peak=0.3f;
        /* spread the tyre force over at least SatWheelDeg of steering-wheel movement:
           road-wheel radians per steering-wheel degree = lock / lockdeg */
        peak=maxf(peak,C.sat_wheel_deg*(g_lock_rad/maxf(1,lockdeg)));
        latf=m_lat+m_yaw*1.3f;                                     /* front axle ~1.3 m ahead */
        travel=atan2f_(latf,maxf(2,fabsf_(m_lng)));
        slip=travel-(-steer_rad);                                  /* wheel angle, right = positive */
        slip_l=slip;
        fade=clampf((m_lng-1)/maxf(1,C.sat_full-1),0,1);
        if(C.air_light){ float g=front_grounded(veh); if(g>0) f_seen_ground=1; if(g>=0&&f_seen_ground) grip=g; }
        fsat=C.sat_gain*sat_curve(slip/peak)*fade*grip;
        hp=m_rollrate-m_rollsmooth;
        fdet=-C.detail_gain*clampf(hp/40,-1,1)*minf(1,speed/5);
        if(t<m_crash_until) fc=m_crash*C.coll_gain*(float)((m_crash_until-t)/0.25);
    }
    force=(fs+fd+fk+fsat+fdet+fc)*C.ffb_gain;
    if(C.ffb_invert) force=-force;
    ffb_set(force);
    ffb_log(x,f_vel,fs,fd,fk,fsat,fdet,fc,force,steer_rad,slip_l);
    g_drive_ms=GetTickCount();
}

/* zero the force when the game stops processing the car (pause menu, loading, alt-tab, ...) */
static DWORD WINAPI watchdog(void *arg){
    (void)arg;
    for(;;){ Sleep(50); if(ffb_ready()&&GetTickCount()-g_drive_ms>300&&ffb_last_force()!=0) ffb_set(0);
        if(HUD.visible&&GetTickCount()-g_post_ms>300) HUD.visible=0; }   /* pause menu, loading, cutscene */
    return 0;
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
/* At both spots ecx = the car's gearbox (car + 0x10E0, the function's "this").
   (The car argument on the stack can't be used: GTA reuses that slot for a flag in this function.) */
__asm__(
".globl _wm_up_stub\n"
"_wm_up_stub:\n"
"  cmpl _g_block_trans, %ecx\n"
"  je 1f\n"
"  cmpl %esi, %eax\n"
"  jge 1f\n"
"  jmp *_g_up_cont\n"
"1:\n"
"  jmp *_g_up_skip\n"
/* 1.2: "movzx eax,byte [esi+0x40] / cmp edi,eax / jge skip" (6 bytes) is replaced */
".globl _wm_up_stub12\n"
"_wm_up_stub12:\n"
"  cmpl _g_block_trans, %ecx\n"
"  je 3f\n"
"  movzbl 0x40(%esi), %eax\n"
"  cmpl %eax, %edi\n"
"  jge 3f\n"
"  jmp *_g_up_cont\n"
"3:\n"
"  jmp *_g_up_skip\n"
".globl _wm_down_stub\n"
"_wm_down_stub:\n"
"  cmpl _g_block_trans, %ecx\n"
"  je 2f\n"
"  cmpw $1, %dx\n"
"  jle 2f\n"
"  jmp *_g_down_cont\n"
"2:\n"
"  jmp *_g_down_skip\n");
extern void wm_up_stub(void); extern void wm_up_stub12(void); extern void wm_down_stub(void);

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
    QueryPerformanceFrequency(&g_qpf); if(!g_qpf) g_qpf=1000;
    for(i=0;i<nsec;i++,sh+=40) if(sh[0]=='.'&&sh[1]=='t'&&sh[2]=='e'&&sh[3]=='x'&&sh[4]=='t'){ g_text=base+*(unsigned*)(sh+12); g_textlen=*(unsigned*)(sh+8); break; }
    if(!g_text){ logl("No code section found - mod stays off.",0); return; }
    logl("Looking for the game's code:",0);
    site=find(&WM_SIG_CAR_PROCESS);
    if(site){ fp=find(&WM_SIG_FIND_PLAYER);
        { u8 *d=find(&WM_SIG_D3D_DEVICE); if(d) g_pdev=*(void***)d; }
        g_up=find(&WM_SIG_SHIFT_UP); g_down=find(&WM_SIG_SHIFT_DOWN); }
    else { logl("Not 1.0.7.0 / EFLC code - trying the Complete Edition 1.2 layout:",0);
        site=find(&WM_SIG_CAR_PROCESS12); fp=find(&WM_SIG_FIND_PLAYER12);
        { u8 *d=find(&WM_SIG_D3D_DEVICE12); if(d) g_pdev=*(void***)d; }
        g_up=find(&WM_SIG_SHIFT_UP12); g_down=find(&WM_SIG_SHIFT_DOWN12);
        if(site){ g_v12=1; g_vd=0x50; g_pid=0x0C; logl("Game layout: Complete Edition 1.2",0); } }
    if(!site||!fp||*site!=0xE8){ logl("Cannot hook the car processing - mod stays off for this game version.",0); return; }
    g_find_player=(void*(__cdecl*)(void))fp;

    /* shift up: 1.0.7.0 "cmp eax,esi / jge skip" (jge is 6 bytes), 1.2 "movzx eax,[esi+0x40] / cmp edi,eax / jge short skip";
       shift down (both): "cmp dx,1 / jle skip" -> jmp to our stubs */
    if(g_up&&g_down&&g_down[0]==0x7E&&g_down[-4]==0x66&&g_down[-3]==0x83&&g_down[-2]==0xFA&&g_down[-1]==0x01&&
       ((!g_v12&&g_up[0]==0x0F&&g_up[1]==0x8D)||(g_v12&&g_up[0]==0x0F&&g_up[1]==0xB6&&g_up[6]==0x7D))){
        u8 *dsite=g_down-4;
        if(!g_v12){ g_up_skip=g_up+6+*(int*)(g_up+2); g_up_cont=g_up+6; }
        else { g_up_skip=g_up+8+(signed char)g_up[7]; g_up_cont=g_up+8; }
        g_down_skip=g_down+2+(signed char)g_down[1]; g_down_cont=g_down+2;
        if(VirtualProtect(g_up,6,PAGE_EXECUTE_READWRITE,&old)&&VirtualProtect(dsite,6,PAGE_EXECUTE_READWRITE,&old)){
            g_up[0]=0xE9; *(int*)(g_up+1)=(int)((u8*)(g_v12?wm_up_stub12:wm_up_stub)-(g_up+5)); g_up[5]=0x90;
            dsite[0]=0xE9; *(int*)(dsite+1)=(int)((u8*)wm_down_stub-(dsite+5)); dsite[5]=0x90;
            FlushInstructionCache(GetCurrentProcess(),g_up,6); FlushInstructionCache(GetCurrentProcess(),dsite,6);
            g_gear_patch_ok=1; }
    }
    logl(g_gear_patch_ok?"Gearbox: GTA's own shifting can be switched off for your car":"Gearbox: patch not possible here, GTA keeps shifting by itself",0);

    /* hook: call CAutomobile::Process -> call wm_car_stub */
    g_orig_process=site+5+*(int*)(site+1);
    if(!VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&old)){ logl("Cannot write the hook - mod stays off.",0); return; }
    *(int*)(site+1)=(int)((u8*)wm_car_stub-(site+5));
    VirtualProtect(site,5,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,5);
    logl("Hook installed. The wheel is looked for once the game is running.",0);
    /* motorbikes: their processing calls the same function; send it through the same stub */
    { u8 *bs=find(g_v12?&WM_SIG_BIKE_PROCESS12:&WM_SIG_BIKE_PROCESS);
      if(bs&&*bs==0xE8&&bs+5+*(int*)(bs+1)==(u8*)g_orig_process&&VirtualProtect(bs,5,PAGE_EXECUTE_READWRITE,&old)){
          *(int*)(bs+1)=(int)((u8*)wm_car_stub-(bs+5)); VirtualProtect(bs,5,old,&old); FlushInstructionCache(GetCurrentProcess(),bs,5);
          logl("Motorbikes: hooked too",0); }
      else logl("Motorbikes: not supported in this game version",0); }
    CreateThread(0,0,watchdog,0,0,0);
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
