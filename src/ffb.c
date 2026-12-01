/* Force feedback through DirectInput 8, written against the COM vtables directly (no SDK).
   Same approach as wheelmodIV's ForceFeedback.cs, which was measured on the T248:
   - one constant force effect, started once, then only its magnitude is updated
   - DIEP_TYPESPECIFICPARAMS = 0x100 (0x200 was the old bug)
   - a positive DirectInput magnitude turns the T248 towards the axis MINIMUM, so the sign is flipped */
#include "ffb.h"
#include "util.h"

typedef long HR;
#define VT(obj,slot) ((*(void***)(obj))[slot])
typedef HR (__stdcall *fn_release)(void*);
typedef HR (__stdcall *fn_create_device)(void*,const GUID*,void**,void*);
typedef HR (__stdcall *fn_enum)(void*,DWORD,int (__stdcall*)(const unsigned char*,void*),void*,DWORD);
typedef HR (__stdcall *fn_set_prop)(void*,const void*,const void*);
typedef HR (__stdcall *fn_noarg)(void*);
typedef HR (__stdcall *fn_ptr)(void*,const void*);
typedef HR (__stdcall *fn_coop)(void*,HWND,DWORD);
typedef HR (__stdcall *fn_create_effect)(void*,const GUID*,const void*,void**,void*);
typedef HR (__stdcall *fn_set_params)(void*,const void*,DWORD);
typedef HR (__stdcall *fn_start)(void*,DWORD,DWORD);
typedef HR (__stdcall *fn_cmd)(void*,DWORD);

static const GUID IID_IDirectInput8W = {0xBF798031,0x483A,0x4DA2,{0xAA,0x99,0x5D,0x64,0xED,0x36,0x97,0x00}};
static const GUID GUID_ConstantForce = {0x13541C20,0x8E33,0x11D0,{0x9A,0xD0,0x00,0xA0,0xC9,0xA0,0x6E,0x35}};
static const GUID AXG[8] = {
    {0xA36D02E0,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}},  /* X */
    {0xA36D02E1,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}},  /* Y */
    {0xA36D02E2,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}},  /* Z */
    {0xA36D02F4,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}},  /* Rx */
    {0xA36D02F5,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}},  /* Ry */
    {0xA36D02E3,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}},  /* Rz */
    {0xA36D02E4,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}},  /* Slider */
    {0xA36D02F2,0xC9F3,0x11CF,{0xBF,0xC7,0x44,0x45,0x53,0x54,0x00,0x00}}}; /* POV */

static void *g_di, *g_dev, *g_eff;
static unsigned g_vid, g_pid; static int g_found; static GUID g_inst;
static unsigned g_objfmt[44*4], g_datafmt[6];
static int g_eff_buf[14], g_force_val, g_axes_val, g_dir_val=1;
static volatile long g_lock; static volatile int g_ready;
static int g_last_m=0x7fffffff; static DWORD g_last_ms; static float g_last_f;

static int __stdcall on_device(const unsigned char *ddi, void *ref){
    unsigned data1=*(const unsigned*)(ddi+20);          /* guidProduct.Data1 = MAKELONG(VID,PID) */
    (void)ref;
    if(!g_found&&(data1&0xFFFF)==g_vid&&(data1>>16)==g_pid){ unsigned char *d=(unsigned char*)&g_inst; int i; for(i=0;i<16;i++) d[i]=ddi[4+i]; g_found=1; return 0; }
    return 1;
}
static void prop_dword(int which,DWORD val){ unsigned p[5]={20,16,0,0,val}; ((fn_set_prop)VT(g_dev,6))(g_dev,(const void*)(long)which,p); }
static void fill_effect(int magnitude){
    int i; for(i=0;i<14;i++) g_eff_buf[i]=0;
    g_force_val=magnitude; g_axes_val=0 /* DIJOFS_X */; 
    g_eff_buf[0]=56; g_eff_buf[1]=0x10|0x2;        /* DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS */
    g_eff_buf[2]=-1; g_eff_buf[4]=10000; g_eff_buf[5]=-1; g_eff_buf[7]=1;
    g_eff_buf[8]=(int)(long)&g_axes_val; g_eff_buf[9]=(int)(long)&g_dir_val; g_eff_buf[11]=4; g_eff_buf[12]=(int)(long)&g_force_val;
}
static void release_all(void){
    if(g_eff){ ((fn_noarg)VT(g_eff,8))(g_eff); ((fn_release)VT(g_eff,2))(g_eff); g_eff=0; }
    if(g_dev){ ((fn_cmd)VT(g_dev,22))(g_dev,2); ((fn_noarg)VT(g_dev,8))(g_dev); ((fn_release)VT(g_dev,2))(g_dev); g_dev=0; }
    if(g_di){ ((fn_release)VT(g_di,2))(g_di); g_di=0; }
}
static void say(char*s,unsigned cap,const char*a,long hr){ char t[12]; u_cpy(s,cap,a); if(hr){ u_cat(s,cap," (error "); u_hex(t,(unsigned)hr,8); u_cat(s,cap,t); u_cat(s,cap,")"); } }

int ffb_init(unsigned vid, unsigned pid, HWND hwnd, char *st, unsigned cap){
    HR hr; int i,n=0;
    g_ready=0; release_all();
    hr=DirectInput8Create(GetModuleHandleA(0),0x0800,&IID_IDirectInput8W,&g_di,0);
    if(hr<0){ say(st,cap,"DirectInput not available",hr); return 0; }
    g_vid=vid; g_pid=pid; g_found=0;
    ((fn_enum)VT(g_di,4))(g_di,4 /*GAMECTRL*/,on_device,0,1|0x100 /*ATTACHEDONLY|FORCEFEEDBACK*/);
    if(!g_found){ say(st,cap,"this wheel has no force feedback that DirectInput can use",0); release_all(); return 0; }
    hr=((fn_create_device)VT(g_di,3))(g_di,&g_inst,&g_dev,0); if(hr<0){ say(st,cap,"CreateDevice failed",hr); release_all(); return 0; }
    /* data format = c_dfDIJoystick: 6 axes, 2 sliders, 4 POV, 32 buttons, 80 bytes */
    for(i=0;i<6;i++){ g_objfmt[n*4]=(unsigned)(long)&AXG[i]; g_objfmt[n*4+1]=(unsigned)i*4; g_objfmt[n*4+2]=0x80FFFF03; g_objfmt[n*4+3]=0x100; n++; }
    for(i=0;i<2;i++){ g_objfmt[n*4]=(unsigned)(long)&AXG[6]; g_objfmt[n*4+1]=24+(unsigned)i*4; g_objfmt[n*4+2]=0x80FFFF03; g_objfmt[n*4+3]=0x100; n++; }
    for(i=0;i<4;i++){ g_objfmt[n*4]=(unsigned)(long)&AXG[7]; g_objfmt[n*4+1]=32+(unsigned)i*4; g_objfmt[n*4+2]=0x80FFFF10; g_objfmt[n*4+3]=0; n++; }
    for(i=0;i<32;i++){ g_objfmt[n*4]=0; g_objfmt[n*4+1]=48+(unsigned)i; g_objfmt[n*4+2]=0x80FFFF0C; g_objfmt[n*4+3]=0; n++; }
    g_datafmt[0]=24; g_datafmt[1]=16; g_datafmt[2]=1; g_datafmt[3]=80; g_datafmt[4]=(unsigned)n; g_datafmt[5]=(unsigned)(long)g_objfmt;
    hr=((fn_ptr)VT(g_dev,11))(g_dev,g_datafmt); if(hr<0){ say(st,cap,"SetDataFormat failed",hr); release_all(); return 0; }
    hr=((fn_coop)VT(g_dev,13))(g_dev,hwnd,1|8 /*EXCLUSIVE|BACKGROUND*/); if(hr<0){ say(st,cap,"SetCooperativeLevel failed",hr); release_all(); return 0; }
    prop_dword(9,0);        /* DIPROP_AUTOCENTER off */
    prop_dword(7,10000);    /* DIPROP_FFGAIN full */
    hr=((fn_noarg)VT(g_dev,7))(g_dev); if(hr<0){ say(st,cap,"Acquire failed",hr); release_all(); return 0; }
    ((fn_cmd)VT(g_dev,22))(g_dev,0x10);    /* actuators on */
    fill_effect(0);
    hr=((fn_create_effect)VT(g_dev,18))(g_dev,&GUID_ConstantForce,g_eff_buf,&g_eff,0);
    if(hr<0){ say(st,cap,"could not create the force effect",hr); release_all(); return 0; }
    ((fn_start)VT(g_eff,7))(g_eff,1,0);
    g_last_m=0; g_ready=1; say(st,cap,"running",0); return 1;
}

void ffb_set(float force){
    int m; HR hr;
    if(!g_ready) return;
    if(force>1) force=1; if(force<-1) force=-1;
    m=-(int)(force*10000.0f);
    if(InterlockedCompareExchange(&g_lock,1,0)!=0) return;        /* other thread is updating */
    hr=((fn_noarg)VT(g_dev,25))(g_dev);                           /* Poll; grab the wheel again if lost */
    if(hr<0){ if(((fn_noarg)VT(g_dev,7))(g_dev)>=0) ((fn_start)VT(g_eff,7))(g_eff,1,0); }
    if(m!=g_last_m){ fill_effect(m); ((fn_set_params)VT(g_eff,6))(g_eff,g_eff_buf,0x100 /*DIEP_TYPESPECIFICPARAMS*/); g_last_m=m; }
    g_last_ms=GetTickCount(); g_last_f=force;
    InterlockedExchange(&g_lock,0);
}
int ffb_ready(void){ return g_ready; }
DWORD ffb_last_set_ms(void){ return g_last_ms; }
float ffb_last_force(void){ return g_last_f; }
