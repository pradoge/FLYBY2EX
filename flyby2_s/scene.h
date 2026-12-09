#ifndef FLYBY_SCENE_H_IS_INCLUDED
#define FLYBY_SCENE_H_IS_INCLUDED

/* Scenes (Bucket 10b): two or three aircraft flying together.

   Every aircraft of a scene has its own list of steps and is flown by the
   built-in flight model (flown.h), all on one frame clock. Besides the
   steps of single maneuvers (maneuver.h) a scene has three steps of its
   own, flown by a second pilot that steers relative to another aircraft:

     SPEED    the speed the auto-throttle and the speed brake hold from here
              on (55 to 140 m/s; 100 until the first one)
     FOLLOW   chase another aircraft: stay a set distance behind it and a
              set height above it. Ends after its seconds (0 = to the end of
              the scene), when the other aircraft ends up behind (an
              overshoot), or when the other aircraft starts to follow this
              one (the newer follow wins)
     FORM     hold a spot beside, behind or above another aircraft

   After a FOLLOW or FORM step the pilot levels off before the next step.

   The scene ends when the aircraft named by endOn has flown its steps; the
   others fly straight on once theirs are done.

   The main jet is the aircraft the camera must not lose (camera.h): the one
   being followed. When a follower overshoots, it becomes the main jet at
   once (it is the one in front now).

   Smoke: as in 1997 by default (none on straight legs, vapor in rolls,
   smoke and vapor in turns, pulls and stunts; while following, smoke while
   the path bends). An aircraft can instead smoke the whole time. */

#define FLYBY_SCENE_MAX_AIRCRAFT  3
#define FLYBY_SCENE_MAX_STEPS     128    /* per aircraft */
#define FLYBY_SCENE_MAX_BUILTIN   128    /* scenes in FlyBySceneTable[]. scene.c checks the table against this
                                           and every aircraft's steps against FLYBY_SCENE_MAX_STEPS when it is
                                           compiled: a table that has outgrown one stops the build (19-1) */
#define FLYBY_SCENE_MAX_FRAMES    3000   /* a scene ends after this many frames (5 min of flight) */
#define FLYBY_SCENE_HISTORY       64     /* frames of each aircraft's path that are kept (6.3 s) */
#define FLYBY_SCENE_MAX_BEHIND    500.0F /* FOLLOW: farthest station behind the other aircraft, m */
#define FLYBY_SCENE_CLEARANCE     50.0F  /* a scene that comes closer to the ground than this starts higher */

/* Kinds of scene steps */
#define FLYBY_SCENE_NATIVE  0   /* a step as in a single maneuver */
#define FLYBY_SCENE_SPEED   1
#define FLYBY_SCENE_FOLLOW  2
#define FLYBY_SCENE_FORM    3

typedef struct
{
	int kind;        /* FLYBY_SCENE_... */
	FLYBY_STEP step; /* FLYBY_SCENE_NATIVE: the step */
	int target;      /* FOLLOW, FORM: the other aircraft (its number in the scene) */
	real a,b,c;      /* SPEED: a = m/s.
	                    FOLLOW: a = m behind, b = m above (negative = below).
	                    FORM: a = m back, b = m to the right, c = m above. */
	real seconds;    /* FOLLOW, FORM: how long; 0 = to the end of the scene */
} FLYBY_SCENE_STEP;

typedef struct
{
	const char *name;      /* "Defender" */
	const char *aircraft;  /* Key in the lineup (lineup.h), e.g. "F14" */
	int version;           /* Which of that aircraft's models */
	real back,right,up;    /* Where it starts from aircraft 0, m */
	long heading;          /* Its start heading from aircraft 0's, angle units */
	int smokeAlways;       /* 1 = smoke on the whole time; 0 = as in 1997 */
	int nStep;
	const FLYBY_SCENE_STEP *step;
} FLYBY_SCENE_PART;

typedef struct
{
	const char *key;       /* Name in the settings file; never changes */
	const char *name;
	int show;              /* 0 = hidden (not flown) */
	real startHeight;      /* m */
	real startDist;        /* Aircraft 0 starts this far from the field center, heading for it, m */
	real camMin,camMax;    /* The camera stands this far from the field center, m */
	int endOn;             /* The scene ends with this aircraft's steps */
	int nAircraft;
	FLYBY_SCENE_PART aircraft[FLYBY_SCENE_MAX_AIRCRAFT];
} FLYBY_SCENE_DEF;

extern const FLYBY_SCENE_DEF FlyBySceneTable[];
extern const int FlyByNumScene;

/* What the second pilot is doing (mode[]) */
#define FLYBY_SCENE_MODE_OWN     0   /* the aircraft's own steps */
#define FLYBY_SCENE_MODE_FOLLOW  2
#define FLYBY_SCENE_MODE_FORM    3
#define FLYBY_SCENE_MODE_LEVEL   9   /* leveling off after a FOLLOW or FORM */

/* A scene being flown. */
typedef struct
{
	const FLYBY_SCENE_DEF *def;
	int n;                                     /* aircraft */
	long frame;                                /* frames flown */
	FLYBY_FLOWN fl[FLYBY_SCENE_MAX_AIRCRAFT];  /* the flight model, one per aircraft */
	BIPOSATT pos[FLYBY_SCENE_MAX_AIRCRAFT];    /* where each aircraft is now */
	int mode[FLYBY_SCENE_MAX_AIRCRAFT];        /* FLYBY_SCENE_MODE_... */
	int smoke[FLYBY_SCENE_MAX_AIRCRAFT];       /* FLYBY_SMOKE | FLYBY_VAPOR to leave at pos[] */
	int mainJet;                               /* the aircraft the camera must not lose */
	int mainBefore;                            /* the main jet before the last change */
	long mainSince;                            /* frame of the last change */

	/* The steps handed to the flight model: SPEED, FOLLOW and FORM are
	   straight-ahead placeholders there, flown by the second pilot. */
	FLYBY_STEP plan[FLYBY_SCENE_MAX_AIRCRAFT][FLYBY_SCENE_MAX_STEPS+1];
	int nPlan[FLYBY_SCENE_MAX_AIRCRAFT];       /* steps in plan[] */
	int nReal[FLYBY_SCENE_MAX_AIRCRAFT];       /* of those, the scene's own (the rest: flying on) */

	/* The second pilot, per aircraft */
	double speedBase[FLYBY_SCENE_MAX_AIRCRAFT];  /* speed held outside stunts (SPEED), m/s */
	double tGuide[FLYBY_SCENE_MAX_AIRCRAFT];     /* time the FOLLOW / FORM step started, s */
	int guideOn[FLYBY_SCENE_MAX_AIRCRAFT];
	int guideStep[FLYBY_SCENE_MAX_AIRCRAFT];
	int leveling[FLYBY_SCENE_MAX_AIRCRAFT];
	int waiting[FLYBY_SCENE_MAX_AIRCRAFT];       /* FOLLOW: the other aircraft has not come past yet */
	int follows[FLYBY_SCENE_MAX_AIRCRAFT];       /* at the end of the last frame: the aircraft followed, or -1 */
	int overshot[FLYBY_SCENE_MAX_AIRCRAFT];      /* this frame: its FOLLOW ended because the other is behind now */

	/* Each aircraft's path: position and velocity at the end of every frame */
	double pathP[FLYBY_SCENE_MAX_AIRCRAFT][FLYBY_SCENE_HISTORY][3];
	double pathV[FLYBY_SCENE_MAX_AIRCRAFT][FLYBY_SCENE_HISTORY][3];
	double startP[FLYBY_SCENE_MAX_AIRCRAFT][3],startV[FLYBY_SCENE_MAX_AIRCRAFT][3];
	long nPath;                                  /* samples so far (the start is sample 0) */

	/* Smoke as in 1997 while following */
	int smokeOn[FLYBY_SCENE_MAX_AIRCRAFT],smokeSince[FLYBY_SCENE_MAX_AIRCRAFT],vaporHold[FLYBY_SCENE_MAX_AIRCRAFT];
	BIPOSATT before[FLYBY_SCENE_MAX_AIRCRAFT],before2[FLYBY_SCENE_MAX_AIRCRAFT];   /* pos[] one and two frames ago */
} FLYBY_SCENE_FLIGHT;

/* Starts a scene. lead = where aircraft 0 starts and which way it heads
   (the others start from it as the scene says). */
void FlyBySceneFlightBegin(FLYBY_SCENE_FLIGHT *sf,const FLYBY_SCENE_DEF *def,const BIPOSATT *lead);

/* BI_TRUE while the scene is flying. */
int FlyBySceneFlightActive(const FLYBY_SCENE_FLIGHT *sf);

/* Flies one frame (FLYBY_FRAME_TIME): pos[], mode[], smoke[], mainJet. */
void FlyBySceneFlightFrame(FLYBY_SCENE_FLIGHT *sf);

/* Which step of the scene aircraft a is flying (index into its steps; its
   last step while it flies on; -1 before the first). */
int FlyBySceneFlightStep(const FLYBY_SCENE_FLIGHT *sf,int a);

/* How much higher than startHeight the scene has to start to stay
   FLYBY_SCENE_CLEARANCE above the ground (0 if it does anyway). lowest,
   if not NULL: the lowest point any aircraft reaches when started at
   startHeight. */
real FlyBySceneLift(const FLYBY_SCENE_DEF *def,real *lowest);

/* The scene with this key, or NULL. */
const FLYBY_SCENE_DEF *FlyBySceneFind(const char *key);

#endif
