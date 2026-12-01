#ifndef WM_HUD_H
#define WM_HUD_H
/* On-screen display drawn with Direct3D 9 (hooked Present), rectangles only. */
typedef struct { volatile int visible, gear, maxgear; volatile float speed_kmh, revs, scale, posx, posy;
                 volatile int show_inputs, last_btn; volatile float in_t, in_b, in_c, ffb, steer; } hud_state;
extern hud_state HUD;
int hud_frames(void);
int hud_install(void **pdev, char *status, unsigned cap);   /* pdev = address of the game's device pointer */
void hud_counts(int *dev_present, int *sc_present, int *endscene);
#endif
