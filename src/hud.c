/* Gear display: hooks IDirect3DDevice9::Present (and Reset) through the shared d3d9 vtable,
   found with a throw-away NULLREF device. Draws coloured rectangles with pre-transformed
   vertices; the game's render state is saved/restored with a state block. */
#include "win.h"
#include "util.h"
#include "hud.h"

hud_state HUD;
typedef long HR;
#define VT(o,i) ((*(void***)(o))[i])
typedef HR (__stdcall *fn_present)(void*,const void*,const void*,HWND,const void*);
typedef HR (__stdcall *fn_reset)(void*,void*);
typedef HR (__stdcall *fn_u)(void*);
typedef HR (__stdcall *fn_rs)(void*,DWORD,DWORD);
typedef HR (__stdcall *fn_tss)(void*,DWORD,DWORD,DWORD);
typedef HR (__stdcall *fn_ptr)(void*,void*);
typedef HR (__stdcall *fn_idxptr)(void*,DWORD,void*);
typedef HR (__stdcall *fn_getbb)(void*,unsigned,unsigned,DWORD,void**);
typedef HR (__stdcall *fn_getrt)(void*,DWORD,void**);
typedef HR (__stdcall *fn_dpup)(void*,DWORD,unsigned,const void*,unsigned);
typedef HR (__stdcall *fn_csb)(void*,DWORD,void**);
typedef HR (__stdcall *fn_d)(void*,DWORD);

static fn_present o_present; static fn_reset o_reset;
static void *g_sb; static unsigned g_w, g_h; static volatile int g_frames;
int hud_frames(void){ return g_frames; }

typedef struct { float x,y,z,rhw; DWORD c; } V;
static V vb[3000]; static int nv;
static void rect(float x,float y,float w,float h,DWORD c){
    V *v; if(nv+6>3000) return; v=vb+nv; nv+=6;
    v[0].x=x; v[0].y=y; v[1].x=x+w; v[1].y=y; v[2].x=x; v[2].y=y+h;
    v[3].x=x+w; v[3].y=y; v[4].x=x+w; v[4].y=y+h; v[5].x=x; v[5].y=y+h;
    { int i; for(i=0;i<6;i++){ v[i].z=0; v[i].rhw=1; v[i].c=c; } }
}
/* 7-segment glyphs: bits a b c d e f g */
static unsigned char seg_of(char ch){
    switch(ch){ case '0': return 0x3F; case '1': return 0x06; case '2': return 0x5B; case '3': return 0x4F; case '4': return 0x66;
        case '5': return 0x6D; case '6': return 0x7D; case '7': return 0x07; case '8': return 0x7F; case '9': return 0x6F;
        case 'r': return 0x50; case 'P': return 0x73; case 'n': return 0x54; case '-': return 0x40; default: return 0; }
}
static void diag(float x1,float y1,float x2,float y2,float t,DWORD on){   /* stepped diagonal */
    int i, n=8; for(i=0;i<n;i++){ float f=(float)i/(n-1); rect(x1+(x2-x1)*f-t/2,y1+(y2-y1)*f-t/2,t,(y2-y1)/n+t,on); }
}
static void glyph(char ch,float x,float y,float w,float h,float t,DWORD on){
    unsigned char s=seg_of(ch); float hh=h/2;
    if(ch=='N'){ rect(x,y,t,h,on); rect(x+w-t,y,t,h,on); diag(x+t*1.5f,y+t*0.8f,x+w-t*1.5f,y+h-t*0.8f,t,on); return; }
    if(ch=='R'){ rect(x,y,t,h,on); rect(x+t,y,w-2*t,t,on); rect(x+w-t,y+t,t,hh-t*1.5f,on); rect(x+t,y+hh-t*0.5f,w-2*t,t,on);
                 diag(x+w*0.45f,y+hh+t*0.5f,x+w-t*0.5f,y+h-t*0.5f,t,on); return; }
    if(s&0x01) rect(x+t,y,w-2*t,t,on);                 /* a */
    if(s&0x02) rect(x+w-t,y+t,t,hh-t*1.5f,on);           /* b */
    if(s&0x04) rect(x+w-t,y+hh+t*0.5f,t,hh-t*1.5f,on);   /* c */
    if(s&0x08) rect(x+t,y+h-t,w-2*t,t,on);             /* d */
    if(s&0x10) rect(x,y+hh+t*0.5f,t,hh-t*1.5f,on);       /* e */
    if(s&0x20) rect(x,y+t,t,hh-t*1.5f,on);               /* f */
    if(s&0x40) rect(x+t,y+hh-t*0.5f,w-2*t,t,on);         /* g */
}
static void build(void){
    float sc=(HUD.scale>0.3f?HUD.scale:1)*(float)g_h/1080.0f, W=230*sc, Hh=128*sc,
          /* HudX / HudY: where the middle of the display sits, in percent of the screen */
          x0=(HUD.posx>0?HUD.posx:91.9f)/100*(float)g_w-W/2, y0=(HUD.posy>0?HUD.posy:88.5f)/100*(float)g_h-Hh/2;
    float revs=HUD.revs; int g=HUD.gear, i, kmh=(int)(HUD.speed_kmh+0.5f); char gc, d[8]; int nd=0;
    DWORD white=0xF0FFFFFF, dim=0x30FFFFFF;
    if(x0<0) x0=0; if(y0<0) y0=0; if(x0+W>(float)g_w) x0=(float)g_w-W; if(y0+Hh>(float)g_h) y0=(float)g_h-Hh;
    nv=0;
    rect(x0,y0,W,Hh,0x90000000);                                         /* background */
    /* rev bar: 20 blocks, green -> yellow -> red; whole bar red near the limiter */
    for(i=0;i<20;i++){ float f=(i+1)/20.0f; DWORD c=f<0.6f?0xFF30D040:(f<0.85f?0xFFF0D020:0xFFF03020);
        if(revs>=0.9f) c=0xFFFF2020;
        rect(x0+10*sc+i*(W-20*sc)/20,y0+10*sc,(W-20*sc)/20-2*sc,14*sc,revs>=f-0.025f?c:dim); }
    /* gear */
    gc= g<0?'R':(g==0?'N':(char)('0'+(g>9?9:g)));
    glyph(gc,x0+16*sc,y0+36*sc,52*sc,80*sc,9*sc,revs>=0.9f?0xFFFF4040:white);
    /* speed km/h, right aligned, 3 digits */
    if(kmh<0) kmh=-kmh; if(kmh>999) kmh=999;
    do{ d[nd++]=(char)('0'+kmh%10); kmh/=10; }while(kmh&&nd<3);
    for(i=0;i<nd;i++) glyph(d[i],x0+W-(i+1)*38*sc-10*sc,y0+50*sc,30*sc,52*sc,6*sc,white);
    /* last wheel button pressed (shown 3 s): its number for [ButtonMap]; D-pad = P1..P4 (up, right, down, left) */
    if(HUD.last_btn>0){ int b=HUD.last_btn; float bx=x0+W-12*sc, by=y0+29*sc, cw=11*sc, ch=17*sc; DWORD y=0xFFF0D020; char c3[3]; int n=0, j;
        if(b>100){ c3[n++]=(char)('0'+(b-100)); c3[n++]='P'; } else { do{ c3[n++]=(char)('0'+b%10); b/=10; }while(b&&n<2); }
        for(j=0;j<n;j++) glyph(c3[j],bx-(j+1)*(cw+3*sc),by,cw,ch,2.5f*sc,y); }
    /* little "km/h" marker under the speed */
    rect(x0+W-40*sc,y0+110*sc,30*sc,4*sc,0x80FFFFFF);
    /* inputs panel on the left: clutch, brake, throttle, force feedback; steering bar underneath */
    if(HUD.show_inputs){
        float pw=118*sc, px=x0-pw-6*sc, bh=Hh-42*sc, bw=18*sc, gap=(pw-4*bw)/5, st;
        float v[4]; DWORD col[4]={0xFF3080F0,0xFFF03030,0xFF30D040,0xFFF0A020}; int k;
        if(px<0) px=x0+W+6*sc;                                         /* no room on the left: go right */
        v[0]=HUD.in_c; v[1]=HUD.in_b; v[2]=HUD.in_t; v[3]=HUD.ffb<0?-HUD.ffb:HUD.ffb;
        rect(px,y0,pw,Hh,0x90000000);
        for(k=0;k<4;k++){ float bx=px+gap+k*(bw+gap), f=v[k]<0?0:(v[k]>1?1:v[k]);
            rect(bx,y0+10*sc,bw,bh,dim);
            rect(bx,y0+10*sc+bh*(1-f),bw,bh*f,col[k]); }
        /* steering: centre line plus marker */
        st=HUD.steer<-1?-1:(HUD.steer>1?1:HUD.steer);
        rect(px+8*sc,y0+Hh-22*sc,pw-16*sc,10*sc,dim);
        rect(px+pw/2-1*sc,y0+Hh-25*sc,2*sc,16*sc,0x80FFFFFF);
        rect(px+pw/2+st*(pw/2-14*sc)-5*sc,y0+Hh-24*sc,10*sc,14*sc,white);
    }
}

static void draw(void *dev){
    void *bb=0, *oldrt=0; unsigned desc[8];
    if(!HUD.visible) return;
    if(((fn_getbb)VT(dev,18))(dev,0,0,0,&bb)<0||!bb) return;
    if(((fn_ptr)VT(bb,12))(bb,desc)>=0){ g_w=desc[6]; g_h=desc[7]; }
    if(!g_sb&&((fn_csb)VT(dev,59))(dev,1 /*D3DSBT_ALL*/,&g_sb)<0){ g_sb=0; ((fn_u)VT(bb,2))(bb); return; }
    if(g_w<64||g_h<64){ ((fn_u)VT(bb,2))(bb); return; }
    build();
    ((fn_u)VT(g_sb,4))(g_sb);                                       /* Capture */
    ((fn_getrt)VT(dev,38))(dev,0,&oldrt);
    ((fn_idxptr)VT(dev,37))(dev,0,bb);                              /* draw on the back buffer */
    { unsigned vp[6]; float *f=(float*)vp; vp[0]=0; vp[1]=0; vp[2]=g_w; vp[3]=g_h; f[4]=0; f[5]=1; ((fn_ptr)VT(dev,47))(dev,vp); }
    if(((fn_u)VT(dev,41))(dev)>=0){                                 /* BeginScene */
        fn_rs rs=(fn_rs)VT(dev,57); fn_tss ts=(fn_tss)VT(dev,67);
        ((fn_ptr)VT(dev,92))(dev,0); ((fn_ptr)VT(dev,107))(dev,0);    /* no shaders */
        ((fn_idxptr)VT(dev,65))(dev,0,0);                           /* no texture */
        ((fn_d)VT(dev,89))(dev,0x44);                               /* SetFVF XYZRHW|DIFFUSE */
        rs(dev,7,0); rs(dev,14,0); rs(dev,15,0); rs(dev,22,1); rs(dev,8,3); rs(dev,27,1); rs(dev,19,5); rs(dev,20,6);
        rs(dev,171,1); rs(dev,28,0); rs(dev,52,0); rs(dev,137,0); rs(dev,168,0xF); rs(dev,174,0); rs(dev,194,0); rs(dev,206,0);
        ts(dev,0,1,2); ts(dev,0,2,0); ts(dev,0,4,2); ts(dev,0,5,0); ts(dev,1,1,1); ts(dev,1,4,1);
        ((fn_dpup)VT(dev,83))(dev,4 /*TRIANGLELIST*/,(unsigned)nv/3,vb,sizeof(V));
        ((fn_u)VT(dev,42))(dev);                                    /* EndScene */
    }
    if(oldrt){ ((fn_idxptr)VT(dev,37))(dev,0,oldrt); ((fn_u)VT(oldrt,2))(oldrt); }
    ((fn_u)VT(g_sb,5))(g_sb);                                       /* Apply */
    ((fn_u)VT(bb,2))(bb);
}

typedef HR (__stdcall *fn_scp)(void*,const void*,const void*,HWND,const void*,DWORD); static fn_scp o_sc;
static fn_u o_endscene; static void *g_dev;
static volatile int n_dev, n_sc, n_es; static volatile DWORD last_present;

static HR __stdcall my_present(void *dev,const void *a,const void *b,HWND w,const void *r){
    n_dev++; last_present=GetTickCount(); draw(dev); g_frames++;
    return o_present(dev,a,b,w,r);
}
static HR __stdcall my_sc_present(void *sc,const void *a,const void *b,HWND w,const void *r,DWORD fl){
    n_sc++; if(GetTickCount()-last_present>200&&g_dev){ draw(g_dev); g_frames++; }   /* only if the device Present isn't used */
    return o_sc(sc,a,b,w,r,fl);
}
static DWORD es_last;
static HR __stdcall my_endscene(void *dev){
    n_es++;
    if(n_dev==0&&n_sc==0&&GetTickCount()-es_last>8){ es_last=GetTickCount(); draw(dev); g_frames++; }   /* last resort */
    return o_endscene(dev);
}
static HR __stdcall my_reset(void *dev,void *pp){
    if(g_sb){ ((fn_u)VT(g_sb,2))(g_sb); g_sb=0; }                   /* state blocks must go before Reset */
    return o_reset(dev,pp);
}
void hud_counts(int *d,int *sc,int *es){ *d=n_dev; *sc=n_sc; *es=n_es; }

static int patch_slot(void **vt,int slot,void *fn,void **orig){
    DWORD old; if(!VirtualProtect(&vt[slot],4,PAGE_READWRITE,&old)) return 0;
    *orig=vt[slot]; vt[slot]=fn; VirtualProtect(&vt[slot],4,old,&old); return 1;
}

/* pdev: address of the game's IDirect3DDevice9* (found by signature) */
int hud_install(void **pdev, char *st, unsigned cap){
    void *dev, **vt, *sc=0;
    if(!pdev||!(dev=*pdev)){ u_cpy(st,cap,"game device not created yet"); return 0; }
    g_dev=dev; vt=*(void***)dev;
    if(!patch_slot(vt,16,(void*)my_reset,(void**)&o_reset)||!patch_slot(vt,17,(void*)my_present,(void**)&o_present)||!patch_slot(vt,42,(void*)my_endscene,(void**)&o_endscene)){
        u_cpy(st,cap,"could not hook the device"); return 0; }
    if(((HR (__stdcall*)(void*,unsigned,void**))VT(dev,14))(dev,0,&sc)>=0&&sc){
        void **svt=*(void***)sc; if(svt[3]!=(void*)my_sc_present) patch_slot(svt,3,(void*)my_sc_present,(void**)&o_sc);
        ((fn_u)VT(sc,2))(sc); }
    u_cpy(st,cap,"installed"); return 1;
}
