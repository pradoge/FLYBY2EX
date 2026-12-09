#ifndef MANTABLE_H_IS_INCLUDED
#define MANTABLE_H_IS_INCLUDED

/* Editable copy of the maneuver table, and reading/writing
   flyby2_s/maneuver_table.h. */

#include "maneuver.h"

#define MT_KEY_LEN      32
#define MT_NAME_LEN     48
#define MT_MAX_OWN      64   /* room kept for your own maneuvers */
#define MT_MAX_MANEUVER (FLYBY_MANEUVER_MAX_BUILTIN+MT_MAX_OWN)   /* built-in and your own together:
                             every built-in maneuver fits (maneuver.c checks the table), and at
                             least MT_MAX_OWN of yours */
#define MT_MAX_STEP     FLYBY_MANEUVER_MAX_STEPS

#define MT_MAX_DIST     20000.0   /* meters, one AHEAD step */
#define MT_MAX_ANGLE    (65536L*10L)

typedef struct
{
	char key[MT_KEY_LEN];      /* C name used in maneuver_table.h; never changes */
	char name[MT_NAME_LEN];    /* Display name */
	real startHeight;          /* Meters (FLYBY_DEFAULT_START_HEIGHT = as in 1997) */
	int show;                  /* 1: flown; 0: hidden (MANEUVER_H, Show=0) */
	int nStep;
	FLYBY_STEP step[MT_MAX_STEP];
} MTMAN;

typedef struct
{
	int n;
	MTMAN man[MT_MAX_MANEUVER];
} MTLIST;

/* From the table compiled into the program. */
void MtFromCompiled(MTLIST *lst);

/* The six maneuvers of the 1997 build. NULL if key is not one of them. */
const FLYBY_MANEUVER *MtOriginal(const char *key);

/* Read / write maneuver_table.h. err gets a message on BI_ERR. */
int MtLoadFile(MTLIST *lst,const char *fn,char *err,int errSize);
int MtSaveFile(const MTLIST *lst,const char *fn,char *err,int errSize);

int MtEqual(const MTLIST *a,const MTLIST *b);
int MtSameStep(const FLYBY_STEP *a,const FLYBY_STEP *b);   /* compares only what the step uses */

/* Add a maneuver at index at (makes a new unique key from the name).
   Returns its index, or -1 if the list is full. */
int MtAdd(MTLIST *lst,int at,const char *name,real startHeight,const FLYBY_STEP *step,int nStep);
void MtDelete(MTLIST *lst,int i);

/* Name: quotes and backslashes are replaced, length limited. */
void MtSetName(MTMAN *man,const char *name);

int MtInsertStep(MTMAN *man,int at,const FLYBY_STEP *step);
void MtDeleteStep(MTMAN *man,int at);
void MtSwapSteps(MTMAN *man,int a,int b);

/* One step as written in the table / settings file, e.g. PITCH_R(16384,1,30),
   and back. MtParseStepText: BI_OK, or BI_ERR with a message in err. */
void MtStepMacro(char *call,int size,const FLYBY_STEP *step);
int  MtParseStepText(const char *text,FLYBY_STEP *step,char *err,int errSize);

/* Text such as "Pitch up 90 deg" (also used by the viewer). */
void MtStepText(char *buf,int size,const FLYBY_STEP *step);

/* Angle units moved per frame by a step, and frames a step takes. */
int  MtStepFrames(const FLYBY_STEP *step);   /* frames the step takes (FlyByUnitsPerFrame: angle per frame) */

/* Flown maneuvers (Bucket 13, flown.c). Every maneuver but the fixed 1997
   six is flown by the built-in flight model, unless the settings file has
   [Debug] SteppedManeuvers=1 (each program calls MtSetStepped once at start).
   MtIsFlown: BI_TRUE if this maneuver is flown (key NULL = not a 1997 one). */
void MtSetStepped(int stepped);
int  MtIsFlown(const char *key,const FLYBY_STEP *step,int nStep);

/* One step of a flown maneuver, as it comes out in the flown path
   (flown from startHeight): frames, slowest and fastest speed (m/s),
   lowest and highest point (m). frames=0 if the step was never reached. */
typedef struct
{
	int frames;
	double vMin,vMax,yMin,yMax;
	int total;          /* frames of the whole maneuver */
} MTFLOWNINFO;
void MtFlownStepInfo(MTFLOWNINFO *info,const FLYBY_STEP *step,int nStep,real startHeight,int sel);

/* Ground clearance for flown maneuvers (13e). MtFlownLift: meters the
   screensaver and the viewer raise the start of a flown maneuver so its
   lowest point stays at least MT_GROUND_CLEARANCE high (whole meters; 0
   when it already does). lowest (may be NULL) gets the lowest point when
   flown from startHeight. The flight model does not depend on height, so
   the lifted path is the same path, higher. */
#define MT_GROUND_CLEARANCE 50.0
real MtFlownLift(const FLYBY_STEP *step,int nStep,real startHeight,real *lowest);

#endif
