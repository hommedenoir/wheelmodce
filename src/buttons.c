/* Button actions without IV-SDK. The light/siren flags were read from the game's own
   natives in GTAIV.exe 1.0.7.0 (SET_VEH_HAZARDLIGHTS etc.):
     car+0xF6C bit 0x01 right indicator, 0x02 hazards, 0x04 "indicator lights" (all four), 0x10 interior light
     car+0xF6B bit 0x80 left indicator (from the light-drawing code at 0x9D1D20/0x9D1D37 in 1.0.7.0;
               only drawn while the engine runs; the side flags light steadily, so the mod blinks them)
     car+0xF69 bit 0x10 siren on (needs car+0xF6E bit 0x20 "has siren"); off clears 0x70
     car+0x1112 low 2 bits: FORCE_CAR_LIGHTS (0 = game decides, 1 = off, 2 = on)
   Horn and Key:<name> press a real key (scan code via SendInput), so the game reacts as to the keyboard. */
#include "win.h"
#include "util.h"
#include "buttons.h"

typedef unsigned char u8;
extern int g_vd;   /* 0 on 1.0.7.0/EFLC, 0x50 on Complete Edition 1.2 (fields moved down) */
enum { A_NONE, A_HORN, A_HAZARDS, A_IND_L, A_IND_R, A_LIGHTS, A_SIREN, A_INTERIOR, A_WHEEL, A_KEY, A_INPUTS };
static struct { int action; int vk; int held, was; } M[36];      /* 0..31 buttons, 32..35 POV up/right/down/left */
static int g_inputs_toggle; static int g_horn_vk='G', g_last, g_toggle, g_ind, g_haz, g_lights, g_interior, g_blink_start, g_last_ind;
static DWORD g_last_t;

static const struct { const char *n; int vk; } KEYS[]={
 {"Up",0x26},{"Down",0x28},{"Left",0x25},{"Right",0x27},{"Space",0x20},{"Return",0x0D},{"Enter",0x0D},{"Escape",0x1B},{"Esc",0x1B},
 {"Tab",0x09},{"LShiftKey",0xA0},{"Shift",0xA0},{"LControlKey",0xA2},{"Ctrl",0xA2},{"Alt",0xA4},{"Back",0x08},{"Backspace",0x08},
 {"Insert",0x2D},{"Delete",0x2E},{"Home",0x24},{"End",0x23},{"PageUp",0x21},{"PageDown",0x22},
 {"NumPad0",0x60},{"NumPad1",0x61},{"NumPad2",0x62},{"NumPad3",0x63},{"NumPad4",0x64},{"NumPad5",0x65},{"NumPad6",0x66},{"NumPad7",0x67},{"NumPad8",0x68},{"NumPad9",0x69},
 {"Add",0x6B},{"Subtract",0x6D},{"Multiply",0x6A},{"Divide",0x6F}};
static int key_of(const char *s){
    unsigned i; while(*s==' ') s++;
    if(s[0]&&!s[1]){ char c=s[0]; if(c>='a'&&c<='z') c-=32; if((c>='A'&&c<='Z')||(c>='0'&&c<='9')) return c; }
    if((s[0]=='D'||s[0]=='d')&&s[1]>='0'&&s[1]<='9'&&!s[2]) return s[1];               /* D0..D9 */
    if((s[0]=='F'||s[0]=='f')&&s[1]>='1'&&s[1]<='9'){ int n=s[1]-'0'; if(s[2]>='0'&&s[2]<='9'&&!s[3]) n=n*10+s[2]-'0'; else if(s[2]) n=0; if(n>=1&&n<=12) return 0x6F+n; }
    for(i=0;i<sizeof KEYS/sizeof KEYS[0];i++) if(u_ieq(s,KEYS[i].n)) return KEYS[i].vk;
    return 0;
}
static int ext(int vk){ return vk>=0x21&&vk<=0x2E&&vk!=0x2C?1:(vk==0x6F||vk==0xA3||vk==0xA5); }
static void send_key(int vk,int down){
    unsigned in[7]; unsigned sc=MapVirtualKeyA((unsigned)vk,0); int i; if(!sc) return;
    for(i=0;i<7;i++) in[i]=0; in[0]=1;                                  /* INPUT_KEYBOARD */
    in[1]=sc<<16;                                                        /* wVk 0, wScan */
    in[2]=8u|(ext(vk)?1u:0u)|(down?0u:2u);                               /* SCANCODE | EXTENDED | KEYUP */
    SendInput(1,in,28);
}
static void parse(int idx,const char *v){
    char t[64]; int i=0; while(v[i]&&i<63){ t[i]=v[i]; i++; } t[i]=0;
    M[idx].action=A_NONE; M[idx].vk=0;
    if(u_ieq(t,"Horn")) M[idx].action=A_HORN; else if(u_ieq(t,"Hazards")) M[idx].action=A_HAZARDS;
    else if(u_ieq(t,"IndicatorLeft")) M[idx].action=A_IND_L; else if(u_ieq(t,"IndicatorRight")) M[idx].action=A_IND_R;
    else if(u_ieq(t,"Headlights")) M[idx].action=A_LIGHTS; else if(u_ieq(t,"Siren")) M[idx].action=A_SIREN;
    else if(u_ieq(t,"InteriorLight")) M[idx].action=A_INTERIOR; else if(u_ieq(t,"InputsOnOff")) M[idx].action=A_INPUTS; else if(u_ieq(t,"WheelOnOff")) M[idx].action=A_WHEEL;
    else if((t[0]=='K'||t[0]=='k')&&(t[1]=='E'||t[1]=='e')&&(t[2]=='Y'||t[2]=='y')&&t[3]==':'){ M[idx].vk=key_of(t+4); if(M[idx].vk) M[idx].action=A_KEY; }
}
static void rd(const char *ini,const char *key,const char *def,char *out,int cap){
    int i; GetPrivateProfileStringA("ButtonMap",key,def,out,(DWORD)cap,ini);
    for(i=0;out[i];i++) if(out[i]==';'||out[i]=='\t'){ out[i]=0; break; }
    for(i=(int)u_len(out)-1;i>=0&&out[i]==' ';i--) out[i]=0;
}
/* default layout for the Thrustmaster T248 (PC mode, VID 044F PID B696): button numbers are per wheel model */
static const char *T248_DEF(int b){ switch(b){ case 6: return "Siren"; case 7: return "InputsOnOff"; case 8: return "Key:F"; case 10: return "Headlights";
    case 13: return "Key:V"; case 21: return "Key:Up"; case 22: return "Horn"; default: return "none"; } }
void buttons_load(const char *ini, int is_t248){
    char k[16], v[64], n[4]; int i; static const char *pov[4]={"PovUp","PovRight","PovDown","PovLeft"};
    for(i=0;i<32;i++){ u_cpy(k,16,"Button"); u_dec(n,(unsigned)i+1); u_cat(k,16,n); rd(ini,k,is_t248?T248_DEF(i+1):"none",v,64); parse(i,v); }
    for(i=0;i<4;i++){ rd(ini,pov[i],i==0?"Hazards":(i==1?"IndicatorRight":(i==3?"IndicatorLeft":"none")),v,64); parse(32+i,v); }
    rd(ini,"HornKey","G",v,64); g_horn_vk=key_of(v); if(!g_horn_vk) g_horn_vk='G';
}
static int pov_dir(unsigned pov,int dir){ int d; if(pov>35999) return 0; d=(int)pov-dir*9000; if(d<0) d=-d; if(d>18000) d=36000-d; return d<=6750; }

void buttons_check_toggle(unsigned buttons,unsigned pov){   /* while the wheel is switched off: only WheelOnOff works */
    int i; for(i=0;i<36;i++){ int down=i<32?((buttons>>i)&1):pov_dir(pov,i-32); if(down&&!M[i].was&&M[i].action==A_WHEEL) g_toggle=1; M[i].was=down; }
}
void buttons_update(u8 *veh,unsigned buttons,unsigned pov,int new_car){
    int i; DWORD now=GetTickCount(); u8 *f3=veh+0xF6C-g_vd;
    if(new_car){ g_ind=0; g_haz=0; g_lights=0; g_interior=0; }
    for(i=0;i<36;i++){
        int down=i<32?((buttons>>i)&1):pov_dir(pov,i-32), act=M[i].action;
        if(down&&!M[i].was){ g_last=i<32?i+1:101+(i-32); g_last_t=now;
            switch(act){
            case A_HAZARDS: g_haz=!g_haz; break;
            case A_IND_L: g_ind=g_ind==-1?0:-1; break;
            case A_IND_R: g_ind=g_ind==1?0:1; break;
            case A_LIGHTS: g_lights=(g_lights+1)%3; veh[0x1112-g_vd]=(u8)((veh[0x1112-g_vd]&~3)|(g_lights==1?2:(g_lights==2?1:0))); break;
            case A_SIREN: if(veh[0xF6E-g_vd]&0x20){ if((veh[0xF69-g_vd]&0x10)&&!(veh[0xF69-g_vd]&0x20)) veh[0xF69-g_vd]&=0x8F; else veh[0xF69-g_vd]=(u8)((veh[0xF69-g_vd]&0x9F)|0x10); } break;
            case A_INTERIOR: g_interior=!g_interior; if(g_interior) *f3|=0x10; else *f3&=~0x10; break;
            case A_WHEEL: g_toggle=1; break;
            case A_INPUTS: g_inputs_toggle=1; break;
            case A_HORN: send_key(g_horn_vk,1); M[i].held=g_horn_vk; break;
            case A_KEY: send_key(M[i].vk,1); M[i].held=M[i].vk; break; }
        }
        if(!down&&M[i].was&&M[i].held){ send_key(M[i].held,0); M[i].held=0; }
        M[i].was=down;
    }
    /* hazards and indicators are written every frame (the game would switch them off);
       the side flags alone light steadily, so they are blinked here: 0.4 s on, 0.4 s off */
    if(g_ind!=g_last_ind){ g_blink_start=(int)now; g_last_ind=g_ind; }
    { int lit=((now-(DWORD)g_blink_start)/400)%2==0; u8 *fl=veh+0xF6B-g_vd;
      if(g_haz||g_ind||(*f3&0x03)||(*fl&0x80)){
          *f3=(u8)((*f3&~0x03)|(g_haz?0x02:0)|(!g_haz&&g_ind==1&&lit?0x01:0));
          *fl=(u8)((*fl&~0x80)|(!g_haz&&g_ind==-1&&lit?0x80:0)); } }
}
void buttons_release(void){ int i; for(i=0;i<36;i++){ if(M[i].held){ send_key(M[i].held,0); M[i].held=0; } M[i].was=0; } g_ind=0; g_haz=0; }
int buttons_last_pressed(void){ return g_last; }
unsigned buttons_last_time(void){ return g_last_t; }
int buttons_inputs_toggle(void){ int t=g_inputs_toggle; g_inputs_toggle=0; return t; }
int buttons_toggle_requested(void){ int t=g_toggle; g_toggle=0; return t; }
int buttons_used(int b){ return b>=1&&b<=32&&M[b-1].action!=A_NONE; }
