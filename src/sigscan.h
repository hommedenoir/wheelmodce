/* Byte-pattern search. Pattern text like "0F 8D ?? ?? ?? ??" (?? = any byte). Portable C.
   Every pattern must match exactly once, otherwise the feature that needs it stays off. */
#ifndef SIGSCAN_H
#define SIGSCAN_H
typedef struct { const char *name; const char *pattern; int patch_at; } wm_sig;

/* the two jumps that make GTA shift by itself (see docs/sigscan_notes.md) */
static const wm_sig WM_SIG_SHIFT_UP   = { "gearbox shift up",   "0F 2F F5 76 ?? 0F B6 76 ?? 3B C6 0F 8D ?? ?? ?? ?? 0F 2F DA 76 ??", 11 };
static const wm_sig WM_SIG_SHIFT_DOWN = { "gearbox shift down", "66 83 FA 01 7E ?? F3 0F 10 54 86 ?? F3 0F 59 05 ?? ?? ?? ??", 4 };
/* the call to CAutomobile::Process (same spot IV-SDK hooks); we run right after it */
static const wm_sig WM_SIG_CAR_PROCESS = { "car processing", "8B CE E8 ?? ?? ?? ?? 8B CE E8 ?? ?? ?? ?? 8B 46 28 C1 E8 0A 83 E0 1F 75 ?? 8B 96 1C 0E 00 00", 9 };
/* the same call in the motorbike's processing (CBike), which ends with the same three calls */
static const wm_sig WM_SIG_BIKE_PROCESS = { "motorbike processing", "C6 80 B2 00 00 00 01 8B CE E8 ?? ?? ?? ?? 8B CE E8 ?? ?? ?? ?? 8B CE E8 ?? ?? ?? ?? 5F 5E B0 01 5B C3", 16 };
/* FindPlayerPed(): returns the player's character */
static const wm_sig WM_SIG_FIND_PLAYER = { "find player", "CC CC A1 ?? ?? ?? ?? 83 F8 FF 74 ?? 8B 04 85 ?? ?? ?? ?? 85 C0 74 ?? 8B 80 8C 05 00 00 C3", 2 };

/* reads the game's IDirect3DDevice9* global: "cmp dword [g_pDirect3DDevice],0" at a function start */
static const wm_sig WM_SIG_D3D_DEVICE = { "Direct3D device", "CC CC 83 3D ?? ?? ?? ?? 00 53 55 56 57 8B E9 75", 4 };

/* GTA IV Complete Edition 1.2 (1.2.0.43): rebuilt with a newer compiler, same logic, different bytes
   (found by matching the functions to 1.0.7.0, see docs/ce-1.2-notes.md) */
static const wm_sig WM_SIG_SHIFT_UP12    = { "gearbox shift up (1.2)",   "0F B6 46 40 3B F8 7D ?? 0F 2F DF 76 ?? 8B 44 24 18 3B 44 24 14", 0 };
static const wm_sig WM_SIG_SHIFT_DOWN12  = { "gearbox shift down (1.2)", "66 83 FA 01 7E ?? F3 0F 10 44 BE 50 F3 0F 59 15", 4 };
static const wm_sig WM_SIG_CAR_PROCESS12 = { "car processing (1.2)", "8B CE E8 ?? ?? ?? ?? 8B CE E8 ?? ?? ?? ?? 8B 46 28 C1 E8 0A 83 E0 1F 75 ?? 8B 86 CC 0D 00 00", 9 };
static const wm_sig WM_SIG_BIKE_PROCESS12 = { "motorbike processing (1.2)", "C6 80 B2 00 00 00 01 8B CE E8 ?? ?? ?? ?? 8B CE E8 ?? ?? ?? ?? 8B CE E8 ?? ?? ?? ?? B0 01 5E C3", 16 };
static const wm_sig WM_SIG_FIND_PLAYER12 = { "find player (1.2)", "CC CC A1 ?? ?? ?? ?? 83 F8 FF 74 ?? 8B 04 85 ?? ?? ?? ?? 85 C0 74 ?? 8B 80 98 05 00 00 C3", 2 };
static const wm_sig WM_SIG_D3D_DEVICE12  = { "Direct3D device (1.2)", "CC CC 83 3D ?? ?? ?? ?? 00 53 55 57 8B E9 75", 4 };

static int ss_hex(char c){ if(c>='0'&&c<='9') return c-'0'; if(c>='a'&&c<='f') return c-'a'+10; if(c>='A'&&c<='F') return c-'A'+10; return -1; }
static int ss_compile(const char *p, unsigned char *bytes, unsigned char *mask, int cap){
    int n=0; while(*p&&n<cap){ while(*p==' ') p++; if(!*p) break;
        if(p[0]=='?'){ bytes[n]=0; mask[n]=0; n++; p+=(p[1]=='?')?2:1; }
        else { bytes[n]=(unsigned char)(ss_hex(p[0])*16+ss_hex(p[1])); mask[n]=1; n++; p+=2; } }
    return n;
}
/* counts matches in [start,start+len); *first gets offset of the first match (+patch_at) */
static int ss_find(const unsigned char *start, unsigned long len, const wm_sig *s, unsigned long *first){
    unsigned char b[64], m[64]; int n=ss_compile(s->pattern,b,m,64), hits=0; unsigned long i; int k;
    if(n<=0||len<(unsigned long)n) return 0;
    for(i=0;i+n<=len;i++){
        if(start[i]!=b[0]) continue;
        for(k=1;k<n;k++) if(m[k]&&start[i+k]!=b[k]) break;
        if(k==n){ if(!hits&&first) *first=i+s->patch_at; hits++; }
    }
    return hits;
}
#endif
