#ifndef WM_HUD_H
#define WM_HUD_H
/* On-screen display drawn with Direct3D 9 (hooked Present), rectangles only. */
typedef struct { volatile int visible, gear, maxgear; volatile float speed_kmh, revs, scale; } hud_state;
extern hud_state HUD;
int hud_frames(void);
int hud_install(char *status, unsigned cap);   /* call from the game thread once the game runs */
#endif
