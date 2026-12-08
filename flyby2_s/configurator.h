#ifndef FLYBY_CONFIGURATOR_H_IS_INCLUDED
#define FLYBY_CONFIGURATOR_H_IS_INCLUDED

/* Configure aircraft window (Bucket 12c), opened from the Settings dialog.

   Shows each aircraft in a 3D view drawn by the screensaver's own software
   renderer (the model viewer's camera, viewcore.c, and its mouse handling,
   viewinput.c), and sets each aircraft's own values: in the flyby or not
   (the same ticks as the Settings list), which versions fly (two-model
   aircraft, 12d), which maneuvers it flies (12d), and its exhaust glow
   flicker (flicker on/off, blink length, swing and minimum steps, the same
   controls as the phone viewer, 12c), its canopy color and glow color (12e).
   The values go into s->aircraft, s->versions, s->noManeuvers, s->canopy and
   s->glowTune; nothing is saved here (the
   Settings dialog's OK saves them). Only in the software-rendered
   screensaver: the OpenGL build defines FLYBY_NO_CONFIGURATOR and hides the
   button. The screensaver itself never runs any of this code. */

#include <windows.h>

#include "settings.h"

/* Registers the 3D view's window class. Call once before the window opens
   (RegisterDialogClasses does). */
BOOL FlyByConfiguratorRegister(HINSTANCE inst);

/* Opens the window (modal). glowMaster: the Settings dialog's "Exhaust glow
   flicker" box, for a note when it is off. Returns 1 if OK was pressed
   (those values changed), 0 for Cancel. */
int FlyByConfigureAircraft(HWND owner,FLYBY_SETTINGS *s,int glowMaster);

/* The renderer's one-time setup for the Settings windows (this one and
   Edit maneuvers, maneditor.c). */
void FlyByInitRenderer(void);

#endif
