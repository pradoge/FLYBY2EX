#ifndef FLYBY_CANOPY_H_IS_INCLUDED
#define FLYBY_CANOPY_H_IS_INCLUDED

/* Canopy color per aircraft (Bucket 12e, Configure aircraft).

   The canopy faces of each lineup aircraft are the faces of its canopy color
   (FlyByCanopyTable in canopy.c, found by survey and checked on renders of
   every model, 2026-11-26), optionally only those forward of a z limit
   (the EA-6B and MiG-29 use the same blue on a few faces at the tail).
   Changing the canopy color repaints those faces when the model is loaded;
   the model data is never changed. Aircraft without an entry (the Hangar)
   have no canopy option. */

#include <impulse.h>

#define FLYBY_CANOPY_MAX_FACES  64

typedef struct
{
	const char *key;    /* Lineup key (lineup.c) */
	int col15;          /* Canopy color in the model (15-bit SRF code) */
	real zMin;          /* Only faces whose center is forward of this (model z) */
} FLYBY_CANOPY;

/* Color presets (15-bit SRF codes, g<<10 | r<<5 | b). */
#define FLYBY_CANOPY_1997_BLUE   31      /* r0 g0 b31: the original models' canopies */
#define FLYBY_CANOPY_CLEAR_BLUE  7339    /* r5 g7 b11: the hand-built models' glass */
#define FLYBY_CANOPY_DARK_SMOKE  6343    /* r6 g6 b7 */
#define FLYBY_CANOPY_GOLD_TINT   17030   /* r20 g16 b6 */
#define FLYBY_CANOPY_BLACK       0

/* The aircraft's entry, or NULL (no canopy option). */
const FLYBY_CANOPY *FlyByCanopyOf(int aircraft);

/* Repaint the canopy faces of a freshly loaded model of the aircraft in
   col15 (a 15-bit code); col15<0 = as built (nothing changes). Returns the
   number of faces repainted. */
int FlyByCanopyPaint(BISRF *srf,int aircraft,int col15);

#endif
