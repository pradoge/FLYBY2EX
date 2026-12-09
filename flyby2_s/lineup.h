#ifndef FLYBY_LINEUP_H_IS_INCLUDED
#define FLYBY_LINEUP_H_IS_INCLUDED

/* Aircraft lineup for the FLYBY2 screensaver.

   Every aircraft the screensaver can fly is listed once in FlyByAircraft[]
   (lineup.c). The Settings dialog and the loader both read that table, so
   adding a new aircraft is a one-line change there (plus its model data in
   data.c / data.h).

   An entry may have two models (swing wings spread / swept, XB-70 tips,
   YF-23 PAV-1 / PAV-2). One checkbox covers both. Configure aircraft can
   leave one of them out (Versions). Each aircraft flies equally often; a
   two-model aircraft flies one of its ticked versions, picked at random
   (user, 2026-11-25; until 12c both models simply joined the pool, so those
   aircraft flew twice as often). */

/* Aircraft categories (9d) */
enum
{
	FLYBY_CAT_FIGHTER,    /* Fighters & display: every maneuver */
	FLYBY_CAT_ATTACK,     /* Attack & strike */
	FLYBY_CAT_MACH3,      /* Mach 2-3 heavies */
	FLYBY_CAT_BOMBER,     /* Heavy bombers */
	FLYBY_CAT_OTHER,      /* Hangar: every maneuver */
	FLYBY_NUM_CATEGORY
};

/* The most entries FlyByAircraft[] may have. Every array that holds
   something per aircraft is this long (settings.h, configurator.c,
   flyby2_s.c), and lineup.c checks the table against it when it is
   compiled: a lineup that has outgrown it stops the build there instead of
   losing its end (19-1). 128: the final lineup is 93 entries, 126 with the
   aircraft set aside for a revisit. */
#define FLYBY_MAX_AIRCRAFT         128
#define FLYBY_MODELS_PER_AIRCRAFT  2
/* The most models there can be: every version of every aircraft. */
#define FLYBY_MAX_MODELS           (FLYBY_MAX_AIRCRAFT*FLYBY_MODELS_PER_AIRCRAFT)

typedef struct
{
	const char *key;      /* Name in the settings file ([Aircraft] KEY=1) and the
	                         old registry. Never change it once released. */
	const char *name;     /* Shown in the Settings dialog. */
	const char * const *model[FLYBY_MODELS_PER_AIRCRAFT];  /* NULL if unused. */
	int glow;             /* Exhaust glow color (FLYBY_GLOW_..., glow.h); the
	                         faces of this color flicker. FLYBY_GLOW_NONE: no glow.
	                         Per aircraft because a glow color can also be a
	                         marking color on another aircraft (red on the
	                         F-4E, F-86 and T-400). */
	int category;         /* FLYBY_CAT_... (9d): which built-in maneuvers it flies
	                         unless set otherwise (FlyByCategoryManeuverOff). */
	const char *version[FLYBY_MODELS_PER_AIRCRAFT];  /* Two-model aircraft: the name of
	                         each version ("Wings spread", "PAV-1"); NULL otherwise. */
} FLYBY_AIRCRAFT;

extern const FLYBY_AIRCRAFT FlyByAircraft[];
extern const int FlyByNumAircraft;

/* "Fighters & display" etc. ("" for a bad number). */
const char *FlyByCategoryName(int category);

/* 1 if aircraft of this category don't fly this built-in maneuver unless
   it is ticked for them (your own maneuvers: always 0). */
int FlyByCategoryManeuverOff(int category,const char *key);

/* The aircraft ticks, Steady timing and Glow flicker are read and saved by
   the settings file code (settings.h / settings.c). */

#endif
