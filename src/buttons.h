#ifndef WM_BUTTONS_H
#define WM_BUTTONS_H
/* Wheel buttons and D-pad -> actions, set in [ButtonMap] of WheelModCE.ini */
void buttons_load(const char *ini);
/* every frame while driving: buttons = 32-bit mask, pov = hundredths of a degree (0xFFFF = centred) */
void buttons_update(unsigned char *veh, unsigned buttons, unsigned pov, int new_car);
void buttons_check_toggle(unsigned buttons, unsigned pov);
void buttons_release(void);              /* leaving the car / game took over: let go of held keys */
int  buttons_last_pressed(void);         /* 1-32 = button, 101-104 = D-pad up/right/down/left, 0 = none */
unsigned buttons_last_time(void);
int  buttons_toggle_requested(void);     /* WheelOnOff pressed since last call */
int  buttons_used(int button);           /* 1 if this button has an action (so it isn't also a paddle) */
#endif
