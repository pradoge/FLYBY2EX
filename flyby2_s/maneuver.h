#ifndef MANEUVER_H_IS_INCLUDED
#define MANEUVER_H_IS_INCLUDED

/* FLYBY2 maneuvers as data.

   The maneuvers themselves are listed in maneuver_table.h (written by the
   Flight Path Viewer, pathview.exe). Each one is a list of steps:

     AHEAD       fly straight for a distance (meters)               no smoke
     PITCH       pull the nose up (or down) by an angle             smoke + vapor
     BANK        roll by an angle                                   vapor
     TURN        turn the heading by an angle                       smoke + vapor
     YAW         swing the nose left or right (rudder)              smoke + vapor
     BARREL      barrel roll: roll and pull together, so the
                 aircraft corkscrews around its flight line         smoke + vapor
     HAMMERHEAD  slow down while climbing, pivot 180 degrees,
                 speed up again on the way down                     smoke + vapor
     LEAF        falling leaf: stall nose-high, sink while the nose
                 swings left and right (the wing dropping on the
                 same side), then let the nose fall through and
                 dive out at full speed                             smoke + vapor
     COBRA       Pugachev's cobra: the nose pitches up past vertical
                 (tail first) while the jet slides on along its
                 line losing speed, comes back down, speeds up      smoke + vapor
     CSPIN       cobra spin (Top Gun: Maverick Su-57): cobra past
                 vertical, flat spin 180 about its own up axis (nose
                 comes down, inverted), nose up to level rolling
                 upright; slides on slowing and sinking             smoke + vapor
     PIROUETTE   split-throttle pirouette (Top Gun: Maverick F-14):
                 pull up to a climb, slow down, one throttle to
                 idle: the nose cartwheels sideways across the
                 horizon and down; throttles matched, pull out
                 level                                              smoke + vapor
     BELL        Kvochur's bell: pull up to vertical, stop, slide
                 back tail first, the nose drops forward through
                 the horizon, dive and pull out level               smoke + vapor

   The first four are the moves of the 1997 program. Steps that use them at
   their normal rate are flown by the original FlyByAhead / FlyByPitch /
   FlyByBank / FlyByTurn in flyby2_s.c, exactly as in 1997 (including the
   last frame going a little past the angle). Everything else - the new
   step types and any step with its own rate - is flown by
   FlyByStepBegin / FlyByStepFrame below and ends exactly on its angle.
   The viewer uses the same functions, so both fly the same path.

   Angles use the Blue Impulse unit: 0x10000 (65536) = 360 degrees.
   sgn +1 = nose up / roll left / turn left / yaw left / barrel roll left /
   pivot left; -1 = the other way. */

#include <impulse.h>

enum
{
	FLYBY_STEP_AHEAD,
	FLYBY_STEP_PITCH,
	FLYBY_STEP_BANK,
	FLYBY_STEP_TURN,
	FLYBY_STEP_YAW,
	FLYBY_STEP_BARREL,
	FLYBY_STEP_HAMMERHEAD,
	FLYBY_STEP_LEAF,
	FLYBY_STEP_COBRA,
	FLYBY_STEP_CSPIN,
	FLYBY_STEP_PIROUETTE,
	FLYBY_STEP_BELL
};

typedef struct
{
	int op;        /* FLYBY_STEP_... */
	real dist;     /* AHEAD: meters. HAMMERHEAD: meters to slow down (and speed up again).
	                  LEAF: number of swings (whole number) */
	long angle;    /* PITCH/BANK/TURN/YAW/BARREL: 0x10000 = 360 deg (BARREL: amount of roll) */
	long sgn;      /* +1 or -1 (see above) */
	real rate;     /* Degrees per second; 0 = normal rate (FlyByNormalRate) */
	real size;     /* BARREL: how far the nose swings off the flight line, degrees.
	                  LEAF: how far the nose swings to each side, degrees.
	                  BELL: meters the jet slides back tail first */
} FLYBY_STEP;

/* Height the aircraft starts at unless the maneuver says otherwise
   (the 1997 altitude). */
#define FLYBY_DEFAULT_START_HEIGHT 120.0F
#define FLYBY_MIN_START_HEIGHT      10.0F
#define FLYBY_MAX_START_HEIGHT    5000.0F

typedef struct
{
	const char *key;    /* Fixed name from maneuver_table.h, never changes */
	const char *name;   /* Display name */
	real startHeight;   /* Meters; MANEUVER_AT in the table, else FLYBY_DEFAULT_START_HEIGHT */
	int nStep;
	const FLYBY_STEP *step;
	int show;           /* 1: flown. 0: hidden (MANEUVER_H / MANEUVER_AT_H in the table,
	                       or Show=0 in the settings file): kept and editable, never flown */
} FLYBY_MANEUVER;

extern const FLYBY_MANEUVER FlyByManeuver[];
extern const int FlyByNumManeuver;

/* The most maneuvers the table (maneuver_table.h) may have, and the most
   steps one of them may have: the list the programs fly and edit from
   (mantable.h) has room for that. maneuver.c checks the table against both
   when it is compiled: a table that has outgrown one stops the build
   instead of losing its end (19-1). */
#define FLYBY_MANEUVER_MAX_BUILTIN 64
#define FLYBY_MANEUVER_MAX_STEPS   128

/* One frame of flight time in the 1997 build (flyby2_s.c PassedTime). */
#define FLYBY_FRAME_TIME 0.1F

/* Flying speed (meters per second) and turn rates (angle units per second)
   used by the original code. */
#define FLYBY_SPEED       100.0F
#define FLYBY_PITCH_RATE  8192.0F
#define FLYBY_BANK_RATE  32768.0F
#define FLYBY_TURN_RATE   8192.0F

/* Normal rates of the new step types and their limits */
#define FLYBY_YAW_RATE_DEG         45.0F   /* deg/s */
#define FLYBY_BARREL_RATE_DEG      45.0F   /* deg/s of roll */
#define FLYBY_PIVOT_RATE_DEG       90.0F   /* deg/s, hammerhead pivot */
#define FLYBY_MIN_RATE_DEG          5.0F
#define FLYBY_MAX_RATE_DEG        720.0F
#define FLYBY_DEFAULT_BARREL_SIZE  30.0F   /* deg */
#define FLYBY_MIN_BARREL_SIZE       5.0F
#define FLYBY_MAX_BARREL_SIZE      80.0F
#define FLYBY_DEFAULT_HAMMER_DIST 150.0F   /* m */
#define FLYBY_MIN_HAMMER_DIST      30.0F
#define FLYBY_MAX_HAMMER_DIST    1000.0F
#define FLYBY_HAMMER_SLOWEST        4.0F   /* m/s at the top */
/* Falling leaf (LEAF): normal rate = average yaw rate of a swing; a swing
   takes 2*size/rate seconds. Entered from a nose-high climb, it always
   ends 60 degrees nose down at full speed, on the heading it started on. */
#define FLYBY_LEAF_RATE_DEG        45.0F   /* deg/s */
#define FLYBY_DEFAULT_LEAF_SIZE    40.0F   /* deg */
#define FLYBY_MIN_LEAF_SIZE        10.0F
#define FLYBY_MAX_LEAF_SIZE        70.0F
#define FLYBY_DEFAULT_LEAF_SWINGS   6
#define FLYBY_MIN_LEAF_SWINGS       1
#define FLYBY_MAX_LEAF_SWINGS      20
#define FLYBY_LEAF_STALL_TIME       3.0F   /* s: slow down, flight path bends over */
#define FLYBY_LEAF_RECOVER_TIME     3.0F   /* s: nose falls through, speed comes back */
#define FLYBY_LEAF_PITCH           40.0F   /* deg nose up while it sinks */
#define FLYBY_LEAF_DIP              8.0F   /* deg the nose drops at the end of each swing */
#define FLYBY_LEAF_ROLL             0.5F   /* bank per degree of yaw (wing drops toward the nose) */
#define FLYBY_LEAF_SPEED           12.0F   /* m/s while it sinks */
#define FLYBY_LEAF_PATH           -75.0F   /* deg flight path while it sinks */
#define FLYBY_LEAF_EXIT_PITCH     -60.0F   /* deg nose down at the end */
/* Cobra (COBRA): angle = how far the nose comes up past the flight line
   (more than 90 deg = tail first); normal rate = pitch-up rate. The nose
   comes back down at 60% of that rate. Ends exactly at the attitude it
   started with, at full speed. */
#define FLYBY_COBRA_RATE_DEG       90.0F   /* deg/s */
#define FLYBY_DEFAULT_COBRA_DEG   120.0F
#define FLYBY_MIN_COBRA_DEG        60.0F
#define FLYBY_MAX_COBRA_DEG       150.0F
#define FLYBY_COBRA_HOLD_TIME       0.4F   /* s at the top */
#define FLYBY_COBRA_DOWN_FACTOR     0.6F   /* nose-down rate = rate x this */
#define FLYBY_COBRA_SPEED          40.0F   /* m/s at the top and on the way down */
#define FLYBY_COBRA_RECOVER_TIME    2.0F   /* s to get back to full speed */
/* Cobra spin (CSPIN, user 2026-11-26): angle = nose up past the flight
   line (as COBRA); then the jet yaws 180 deg about its own up axis (nose
   swings sideways and down, inverted; sgn +1 = to the pilot's left), then
   pulls the nose up to level while rolling 180 deg upright. Normal rate =
   pull-up rate. Ends exactly at the attitude it started with, lower, at
   full speed. */
#define FLYBY_DEFAULT_CSPIN_DEG   110.0F   /* limits as COBRA: 60-150 */
#define FLYBY_CSPIN_TURN_RATE     120.0F   /* deg/s, the flat spin */
#define FLYBY_CSPIN_ROLL_TIME       1.5F   /* s, shortest nose-up-and-roll */
#define FLYBY_CSPIN_TOP_SPEED      30.0F   /* m/s at the top */
#define FLYBY_CSPIN_SPIN_SPEED     12.0F   /* m/s after the spin */
#define FLYBY_CSPIN_PULL_SPEED     55.0F   /* m/s once level again */
#define FLYBY_CSPIN_SINK            8.0F   /* m/s sink by the end of the spin */
#define FLYBY_CSPIN_DIVE_SINK      14.0F   /* extra m/s sink while nose-down */
#define FLYBY_CSPIN_RECOVER_TIME    2.0F   /* s to get back to full speed */
/* Split-throttle pirouette (PIROUETTE, user 2026-11-27, Top Gun: Maverick):
   angle = climb angle; the jet pulls up to it and slows in the climb, then
   one throttle goes to idle (sgn +1 = left engine idle, the nose swings to
   the pilot's left) and the nose cartwheels sideways across the horizon
   and down to the same angle nose-down while the flight path arcs over;
   then the throttles are matched and it pulls out level and speeds up.
   Normal rate = how fast the nose goes round (180 deg). Ends exactly at the
   attitude it started with. The idle engine's glow dims while split
   (FLYBY_STEPSTATE idle, glow.h FlyByGlowSplit). */
#define FLYBY_PIRO_RATE_DEG       225.0F   /* deg/s: 180 deg in 0.8 s */
#define FLYBY_DEFAULT_PIRO_DEG     45.0F
#define FLYBY_MIN_PIRO_DEG         20.0F
#define FLYBY_MAX_PIRO_DEG         80.0F
#define FLYBY_PIRO_PULL_RATE       45.0F   /* deg/s, pulling up */
#define FLYBY_PIRO_PULL_SPEED      85.0F   /* m/s once in the climb */
#define FLYBY_PIRO_CLIMB_TIME       1.2F   /* s climbing while it slows */
#define FLYBY_PIRO_TOP_SPEED       35.0F   /* m/s when the throttles split */
#define FLYBY_PIRO_PIVOT_SPEED     33.0F   /* m/s while the nose goes round */
#define FLYBY_PIRO_OUT_RATE        35.0F   /* deg/s, pulling out of the dive */
#define FLYBY_PIRO_OUT_SPEED       75.0F   /* m/s once level again */
#define FLYBY_PIRO_RECOVER_TIME     1.0F   /* s to get back to full speed */
/* Kvochur's bell (BELL, user 2026-11-27): angle = how far the nose comes up
   (90 = straight up); the jet pulls up, climbs until it stops, slides back
   tail first size meters, then the nose drops forward through the horizon
   (the bell's clapper) to FLYBY_BELL_DIVE_DEG nose-down; it dives, pulls
   out level and speeds up. Normal rate = pull-up rate. Ends exactly at the
   attitude it started with. */
#define FLYBY_BELL_RATE_DEG        60.0F   /* deg/s, pulling up */
#define FLYBY_DEFAULT_BELL_DEG     90.0F
#define FLYBY_MIN_BELL_DEG         70.0F
#define FLYBY_MAX_BELL_DEG        110.0F
#define FLYBY_DEFAULT_BELL_SLIDE   20.0F   /* m */
#define FLYBY_MIN_BELL_SLIDE        0.0F
#define FLYBY_MAX_BELL_SLIDE       60.0F
#define FLYBY_BELL_PULL_SPEED      75.0F   /* m/s once pointing up */
#define FLYBY_BELL_CLIMB_TIME       2.0F   /* s climbing until it stops */
#define FLYBY_BELL_SLIDE_TIME       1.6F   /* s sliding back */
#define FLYBY_BELL_DROP_RATE       75.0F   /* deg/s, the nose falling */
#define FLYBY_BELL_DIVE_DEG        60.0F   /* deg nose-down after the drop */
#define FLYBY_BELL_DROP_SPEED      30.0F   /* m/s by the end of the drop */
#define FLYBY_BELL_OUT_RATE        35.0F   /* deg/s, pulling out of the dive */
#define FLYBY_BELL_OUT_SPEED       80.0F   /* m/s once level again */
#define FLYBY_BELL_RECOVER_TIME     1.0F   /* s to get back to full speed */

/* Normal rate of a step type in degrees per second (pitch 45, roll 180,
   turn 45, yaw 45, barrel roll 45, hammerhead pivot 90). */
real FlyByNormalRate(int op);

/* BI_TRUE: the step is one the 1997 functions fly (AHEAD, or PITCH / BANK /
   TURN at the normal rate). */
int FlyByStepIsClassic(const FLYBY_STEP *step);

/* Smoke a step leaves (bits). */
#define FLYBY_SMOKE         1
#define FLYBY_VAPOR         2
#define FLYBY_SMOKE_BEFORE  4   /* Smoke point added before the frame is drawn (TURN, as in 1997) */
int FlyBySmokeOf(const FLYBY_STEP *step);

/* What is left of the step that is being flown. */
typedef struct
{
	real dist;      /* AHEAD; HAMMERHEAD distance left in this phase */
	long ctr;       /* Angle left */
	long done;      /* BARREL: roll so far */
	int phase;      /* HAMMERHEAD: 0 slow down, 1 pivot, 2 speed up, 3 done.
	                   LEAF: 0 stall, 1 swings, 2 recover, 3 done.
	                   COBRA: 0 up, 1 hold, 2 down, 3 speed up, 4 done.
	                   CSPIN: 0 up, 1 flat spin, 2 nose up + roll, 3 speed up, 4 done.
	                   PIROUETTE: 0 pull up, 1 climb, 2 pirouette, 3 pull out, 4 speed up, 5 done.
	                   BELL: 0 pull up, 1 climb, 2 slide back, 3 nose drops, 4 pull out, 5 speed up, 6 done */
	long frame;     /* LEAF, COBRA, CSPIN, PIROUETTE, BELL: frames flown in this phase */
	real speed;     /* HAMMERHEAD, LEAF: meters per second now */
	BIANGLE a0;     /* BARREL: attitude at the start */
	int idle;       /* PIROUETTE (an output): +1 left engine at idle, -1 right, 0 both on */
} FLYBY_STEPSTATE;

void FlyByStepBegin(FLYBY_STEPSTATE *st,const FLYBY_STEP *step,const BIPOSATT *obj);
int  FlyByStepActive(const FLYBY_STEPSTATE *st,const FLYBY_STEP *step);  /* BI_TRUE: another frame to fly */
void FlyByStepFrame(FLYBY_STEPSTATE *st,const FLYBY_STEP *step,BIPOSATT *obj,real t);

/* Angle units a step turns per frame (frame time FLYBY_FRAME_TIME). */
long FlyByUnitsPerFrame(const FLYBY_STEP *step);

/* Move obj forward by dist along its nose (flyby2_s.c Proceed). */
void FlyByProceed(BIPOSATT *obj,real dist);

#endif
