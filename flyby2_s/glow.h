#ifndef FLYBY_GLOW_H_IS_INCLUDED
#define FLYBY_GLOW_H_IS_INCLUDED

/* Exhaust glow flicker (Settings: "Exhaust glow flicker").

   Each aircraft's exhaust glow faces blink between the glow color and one
   hotter shade, changing every frame at FLYBY2's 46.875 ms frame (about 10.7
   blinks a second; the user's tuning in the phone viewer, 2026-11-25). All
   nozzles of an aircraft are always in sync. The timing comes from the clock,
   not the frame count, so the speed is the same with either frame-timing
   setting.

   The models themselves are not changed: the glow faces are found once when a
   model is loaded (faces whose color is that aircraft's glow color, see the
   glow column in lineup.c), and each gets its hotter shade (glowCol in
   BISRFPOLYGON). For the hotter half of the blink the renderer lights the
   hotter shade the same way as the glow and draws it at least
   FLYBY_GLOW_MIN_STEPS 5-bit steps brighter (BiSrfGlowColor, imodel.c): glows seen from behind are lit to
   about a third of their brightness, where a plain color swap often rounded
   away to no change at all. With flicker off nothing is switched on, so every
   frame is exactly the 1997 picture.
   Shared by the screensaver and the model viewer. Software renderer only:
   the OpenGL build (flyby2_s_gl.scr) draws the glows steady. */

#include <impulse.h>

#include "settings.h"   /* FLYBY_GLOW_TUNE */

#include "glowcolors.h"   /* FLYBY_GLOW_RED ... (also used by the settings file code) */

/* One frame of FLYBY2 timing, and half a blink: 1 frame (user, 2026-11-25;
   was 3 frames). */
#define FLYBY_GLOW_FRAME_USEC   46875
#define FLYBY_GLOW_HALF_USEC    46875

/* The hotter shade (glow-flicker.md): swing S raises green by round(2*S)
   5-bit steps, and blue by round(S) except for red (blue would turn it
   pink); each clamps at 31. Default swing, in tenths: red 8 (so red flashes
   the orange glow color), the others 3 (user, 2026-11-25). The Configure
   aircraft window can set swing, minimum steps, blink length and flicker
   on/off for each aircraft ([Aircraft.KEY] in the settings file). */
#define FLYBY_GLOW_SWING10_RED     80
#define FLYBY_GLOW_SWING10_OTHER   30
#define FLYBY_GLOW_BLINK           1   /* frames on, then the same off */

/* In the hotter half the glow is drawn at least this many 5-bit steps above
   its normal color on each channel the hotter shade raises (user, 2026-11-25;
   was 1). Dim glows seen from behind need it to show. */
#define FLYBY_GLOW_MIN_STEPS    4

/* Most glow faces one model may have (the Su-24 has 20, the most so far).
   Extra glow faces stay steady; a Debug build reports it in the debugger
   output. Raise this if a new model needs more. */
#define FLYBY_GLOW_MAX_FACES    32

/* Split throttles (PIROUETTE, user 2026-11-26/27): while one engine is at
   idle its glow faces are drawn two rungs along the ladder red -> deep
   orange -> orange -> light orange -> salmon -> yellow (salmon and light
   orange go to yellow), steady. Faces left of the center line (center.x<0)
   are the left engine. To be looked at again in the paint review. */
#define FLYBY_GLOW_YELLOW       32736   /* r31 g31 b0 */
#define FLYBY_GLOW_IDLE_RUNGS   2

typedef struct
{
	int n;                              /* Number of glow faces (0: none). */
	int face[FLYBY_GLOW_MAX_FACES];     /* Indices into srf->p[]. */
	int on;                             /* 0: this aircraft's glow stays steady. */
	int blink;                          /* Frames on, then the same off. */
	int side[FLYBY_GLOW_MAX_FACES];     /* -1 left engine, +1 right, 0 on the center line. */
	BICOLOR col[FLYBY_GLOW_MAX_FACES];  /* The face's own colors, to put back. */
	BICOLOR hot[FLYBY_GLOW_MAX_FACES];
	BICOLOR idleCol;                    /* Color of an engine at idle. */
	int idle;                           /* Engine at idle now: +1 left, -1 right, 0 none. */
} FLYBY_GLOW;

/* The default swing (tenths) of a glow color; 0 if it isn't one. */
int FlyByGlowDefaultSwing10(int col15);

/* The hotter shade of a glow color (15-bit code) for a swing in tenths, or
   the same code if col15 is not one of the glow colors above. */
int FlyByGlowAlternateSwing(int col15,int swing10);

/* The hotter shade with the default swing. */
int FlyByGlowAlternate(int col15);

/* Find the faces of srf colored col15 (one of the glow colors above) and
   give each its hotter shade, with the default values. col15==FLYBY_GLOW_NONE
   or no such faces: glow->n=0. */
void FlyByGlowFind(FLYBY_GLOW *glow,BISRF *srf,int col15);

/* The same with one aircraft's own values (FLYBY_GLOW_TUNE in settings.h);
   -1 in any of them = the default. Call again to change them. */
void FlyByGlowFindTuned(FLYBY_GLOW *glow,BISRF *srf,int col15,int swing10,int steps,int blink,int on);

/* FlyByGlowFindTuned for one lineup aircraft's model (index into
   FlyByAircraft) with its own values (tune==NULL: the defaults). If
   tune->color is another glow color, the glow faces are repainted in it:
   call this once on a freshly loaded model. */
void FlyByGlowFindAircraft(FLYBY_GLOW *glow,BISRF *srf,int aircraft,const FLYBY_GLOW_TUNE *tune);

/* For a model that is not in the lineup (a file opened in the viewer): the
   glow color it uses, if it uses exactly one of the five; else
   FLYBY_GLOW_NONE. */
int FlyByGlowGuess(const BISRF *srf);

/* 0 = base shade, 1 = hotter shade, from the clock (1-frame blink). */
int FlyByGlowPhase(void);

/* The same for one aircraft's blink length; always 0 if its flicker is off
   or glow==NULL. */
int FlyByGlowPhaseOf(const FLYBY_GLOW *glow);

/* Set the glow faces for the given phase (0: drawn exactly as the model). */
void FlyByGlowApply(const FLYBY_GLOW *glow,BISRF *srf,int phase);

/* The idle color of a glow color: FLYBY_GLOW_IDLE_RUNGS along the ladder. */
int FlyByGlowIdleColor(int col15);

/* Split throttles: idle +1 = left engine at idle, -1 = right, 0 = both on
   (the faces get their own colors back exactly). Call after FlyByGlowApply. */
void FlyByGlowSplit(FLYBY_GLOW *glow,BISRF *srf,int idle);

#endif
