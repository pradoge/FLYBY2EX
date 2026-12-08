#ifndef FLYBY_SMOKE_H_IS_INCLUDED
#define FLYBY_SMOKE_H_IS_INCLUDED
/* Smoke and vapor per aircraft (Bucket 14a, side-smoke.md). Shared by the
   screensaver (flyby2_s.c) and the Flight Path Viewer (pathcore.c).

   Every aircraft keeps the two smoke sets of 1997: a ribbon set and a vapor
   set (ARSMOKECLASS + ARSMOKEINST of the aurora library). What changes is
   where its points are laid and how the ribbons are drawn, by a plan made
   for the aircraft when its pass begins (FlyBySmokePlanMake) from the smoke
   table (smoketable.h) and its settings ([Aircraft.KEY] Smoke=, SmokeFrom=,
   SmokeGap=, VaporGap=, SmokeWidth=; settings.h):

   - Smoke=1997: exactly the 1997 smoke through the library: the points at
     the model's origin, the ribbon shown from 0.2 s old, the vapor from
     0.1 s old as two lines 10 m apart.
   - Smoke=Engines (default), Groups or One: a ribbon for every engine, for
     every engine group, or one on the centerline, beginning SmokeGap meters
     behind the tail end (SmokeFrom=Tail, default) or behind the exhaust
     (SmokeFrom=Exhaust), never inside the model; the vapor from the real
     wingtips, beginning VaporGap meters behind them. One chain of points
     per aircraft: each point is the place on the centerline where its
     trails begin, laid there with the aircraft's attitude; its newest point
     rides on the aircraft and is shown at once, at any speed. The ribbons
     of an aircraft lie side by side across that line and are drawn here
     (FlyBySmokeDraw), not by the library: per step of the trail, ribbons
     that overlap are drawn as one piece; where the aircraft rolls fast they
     stay separate. The vapor is the library's two-line trail, as wide as
     the wingspan, laid on the line between the wingtips.
   - Unchanged: when smoke and vapor are laid (the callers decide), a ribbon
     widens 3 m a second up to its widest (10 m when thin), as much trail as
     1997 shows (297 steps of ribbon, 8 of vapor, a step being a frame of
     0.1 s), the colors, the 8 pieces a set keeps, the thinning of far smoke. */

/* Include <aurora.h> before this header: aurora.h has no include guard, so
   it is not included here (pathcore.h and flyby2_s.c include it once). */
#include <impulse.h>

#include "settings.h"
#include "smoketable.h"

typedef struct
{
	int layout;                              /* FLYBY_SMOKE_LAYOUT_...; 1997: the library's own 1997 smoke */
	int nRibbon;                             /* ribbons, 1 to FLYBY_SMOKE_MAX_RIBBONS */
	real x[FLYBY_SMOKE_MAX_RIBBONS];         /* each ribbon's place across the aircraft, left to right (m) */
	real w0[FLYBY_SMOKE_MAX_RIBBONS];        /* its width where it begins (m) */
	real wMax[FLYBY_SMOKE_MAX_RIBBONS];      /* its widest (m) */
	BIPOINT start;                           /* where the trails begin, on the centerline (model coordinates) */
	BIPOINT vapor;                           /* where the vapor begins, on the line between the wingtips */
	real span;                               /* the vapor lines are this far apart (the wingspan) */
} FLYBY_SMOKE_PLAN;

/* The table entry of aircraft (index into FlyByAircraft[]) and version, or NULL. */
const FLYBY_SMOKE_GEOMETRY *FlyBySmokeGeometry(int aircraft,int version);

/* The plan of an aircraft from its table entry and its settings (set: the
   settings in use; NULL = the defaults). An aircraft without a table entry
   gets the 1997 smoke. */
void FlyBySmokePlanMake(FLYBY_SMOKE_PLAN *plan,int aircraft,int version,const FLYBY_SETTINGS *set);
void FlyBySmokePlan1997(FLYBY_SMOKE_PLAN *plan);

/* A new smoke set (the classes as FlyBySmokeSetInit made them in 1997:
   thinning boxes, ribbon and vapor types, the 1997 life and widths; the
   instances with 1000 and 100 points). */
void FlyBySmokeSetInit(ARSMOKECLASS *smokeClass,ARSMOKECLASS *vaporClass,ARSMOKEINST *smokeInst,ARSMOKEINST *vaporInst);

/* The classes' life and widths for the plan; call when a pass begins (the
   colors are kept). */
void FlyBySmokeClassPlan(ARSMOKECLASS *smokeClass,ARSMOKECLASS *vaporClass,const FLYBY_SMOKE_PLAN *plan);

/* Lays one point of the aircraft at pos (its position and attitude) at
   time t: vapor 0 = the smoke set, 1 = the vapor set. Everywhere the 1997
   code called ArAppendSmokeNode(inst,pos,t). */
void FlyBySmokeLay(const FLYBY_SMOKE_PLAN *plan,ARSMOKEINST *inst,int vapor,const BIPOSATT *pos,real t);

/* Puts the aircraft's smoke and vapor on the draw list (in 1997: the two
   ArInsSmoke calls). */
void FlyBySmokeDraw(const FLYBY_SMOKE_PLAN *plan,ARSMOKECLASS *smokeClass,ARSMOKEINST *smokeInst,
                    ARSMOKECLASS *vaporClass,ARSMOKEINST *vaporInst,real t,BIPOSATT *eye);

/* Tests only. FlyBySmokeOneByOne=1: every ribbon is drawn on its own, never
   merged (the merged frames are proved against these). FlyBySmokeTriangles:
   ribbon triangles handed to the renderer since it was last set to 0. */
extern int FlyBySmokeOneByOne;
extern long FlyBySmokeTriangles;

/* How far a run of ribbons may twist and still be drawn as one piece (half
   its width x radians a meter; 0.03). A variable only so the tests can try
   others: the screensaver never changes it. */
extern double FlyBySmokeTwistTolerance;

#endif
