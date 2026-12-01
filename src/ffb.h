#ifndef WM_FFB_H
#define WM_FFB_H
#include "win.h"
/* DirectInput force feedback: one constant-force effect on the steering axis. */
int  ffb_init(unsigned vid, unsigned pid, HWND hwnd, char *status, unsigned cap);  /* 1 = running */
void ffb_set(float force);       /* -1..1, positive = towards the axis maximum */
int  ffb_ready(void);
DWORD ffb_last_set_ms(void);
float ffb_last_force(void);
#endif
