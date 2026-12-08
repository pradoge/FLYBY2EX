/* FLYBY2 flown maneuvers (Bucket 13): a small built-in flight simulator.

   A maneuver's steps are a flight plan. A small pilot flies a small
   airframe through it, live, frame by frame: the steps move the attitude
   the pilot wants, the airframe follows it with lag (control fades at low
   speed), and the path comes from lift, drag, thrust and gravity. The jet
   slows in a climb, speeds up in a dive, sinks when it stalls, and its
   nose leads the path. The post-stall steps (Hammerhead, Cobra, Cobra
   spin, Pirouette, Bell, Falling leaf) are short pilot scripts.

   One feel for every aircraft, on the scale of YS Flight's F-22. The laws
   for control, thrust vectoring, lift and drag follow YS Flight's flight
   model (captainys/YSFLIGHT, src/vehicle/fsairplaneproperty.cpp).

   Use: FlyByFlownSupported() says whether every step of a plan can be
   flown. FlyByFlownBegin() starts the plan from a position and attitude;
   while FlyByFlownActive() is true, each FlyByFlownFrame() call flies one
   frame and writes the new position and attitude. All state is in the
   FLYBY_FLOWN struct (one per aircraft); nothing is precomputed. */

#ifndef FLYBY_FLOWN_H_IS_INCLUDED
#define FLYBY_FLOWN_H_IS_INCLUDED

#define FLYBY_FLOWN_MAX_MOVE   4     /* moves (pitch, roll, turn, yaw) easing at once */
#define FLYBY_FLOWN_SUBSTEP    5     /* integration steps per frame */
#define FLYBY_FLOWN_MAX_FRAMES 6000  /* a flown maneuver ends after this many frames (10 min of flight) */

/* One move of the attitude the pilot wants. */
typedef struct {
	int op;          /* FLYBY_STEP_PITCH, _BANK, _TURN or _YAW */
	int pst;         /* 1 = a post-stall move (no angle-of-attack limit) */
	double sgn;      /* +1 or -1, signs as in maneuver.h */
	double total;    /* radians to move */
	double done;     /* radians moved so far */
	double rate;     /* full rate, rad/s */
	double t0;       /* time it started, s */
	double ramp;     /* time to reach the full rate, s */
} FLYBY_FLOWNMOVE;

typedef struct FlyByFlownTag {
	/* The plan */
	const FLYBY_STEP *step;
	int nStep;
	int next;          /* next step to start */
	int cur;           /* step flown now (for smoke), -1 before the first */
	int idle;          /* split throttles: +1 left engine idle, -1 right, 0 none */

	/* The airframe (world coordinates, as BIPOINT) */
	double p[3],v[3];  /* position, velocity */
	double nose[3];    /* nose direction */
	double up[3];      /* up direction */
	double qRate;      /* pitch rate, rad/s, + = nose up */
	double yRate;      /* yaw rate, rad/s, + = nose right */
	double rRate;      /* roll rate, rad/s, + = roll right */
	double alpha;      /* angle of attack, rad */

	/* The attitude the pilot wants now, and the moves easing it */
	double wantNose[3],wantUp[3];
	FLYBY_FLOWNMOVE move[FLYBY_FLOWN_MAX_MOVE];
	int nMove;
	int ahead;         /* 1 = flying an AHEAD step */
	double aheadLeft;  /* meters still to fly on it */

	/* Pilot scripts (post-stall steps) */
	int stunt;              /* step op of the script flown now, 0 = none */
	int phase;              /* where the script is */
	double tStunt;          /* time the script started, s */
	double tPhase;          /* time the phase started, s */
	double sAcc;            /* barrel roll: angle rolled; bell: height when it stopped */
	double entryNose[3];    /* wanted attitude when the script started */
	double entryUp[3];
	double speedWant;       /* speed the auto-throttle holds, m/s */
	double thrFix;          /* fixed thrust, m/s^2; < 0 = auto-throttle */
	double brake;           /* speed brake, 0..1 */
	double thr;             /* thrust now, m/s^2 (spools toward the wanted thrust) */
	double t;               /* time since FlyByFlownBegin, s */
	int letGo;              /* 1 = the pilot is not holding the attitude */
	double rudder;          /* -1..1 (stick-free rudder kick) */
	double split;           /* split throttles: -1..1 yaw from the engines */
	double yawDone;         /* yaw turned so far while split, rad */
	double tHand;           /* time the pilot took back control, s */
	int postStall;          /* 1 = the whole script is post-stall */
	int vector;             /* 1 = thrust vectoring helps the pilot */
	double nudge;           /* stick push, pitch acceleration, rad/s^2 */

	/* Falling leaf */
	int swing;              /* swings done */
	double leafH,leafB;     /* entry heading and bank, angle units */
	double leafFrom[3];     /* attitude it moves from: yaw, pitch, bank (deg) */
	double leafTo[3];       /* attitude it moves to */

	/* A second pilot (scenes, scene.c): called in every integration step
	   where the pilot's own moves are applied, so what it turns counts as
	   the pilot's rotation. NULL = none; FlyByFlownBegin clears it. */
	void (*hook)(struct FlyByFlownTag *f,double h);
	void *hookUser;         /* for the hook's own use */
} FLYBY_FLOWN;

int FlyByFlownSupported(const FLYBY_STEP *step,int nStep);
void FlyByFlownBegin(FLYBY_FLOWN *f,const FLYBY_STEP *step,int nStep,const BIPOSATT *start);
int FlyByFlownActive(const FLYBY_FLOWN *f);
void FlyByFlownFrame(FLYBY_FLOWN *f,BIPOSATT *obj,real dt);

#ifdef FLYBY_FLOWN_TUNING
/* Tuning builds (workspace tools only) can change the constants in
   flown.c at run time to scan values. */
typedef struct { const char *name; double *value; } FLYBY_FLOWNTUNE;
extern FLYBY_FLOWNTUNE FlyByFlownTune[];
#endif

#endif
