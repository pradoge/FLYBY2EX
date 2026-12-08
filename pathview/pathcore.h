#ifndef PATHCORE_H_IS_INCLUDED
#define PATHCORE_H_IS_INCLUDED

/* FLYBY2 flight-path viewer: simulation, camera and drawing.
   Uses only Blue Impulse and Aurora (the screensaver's own libraries), so
   the airfield, grid, aircraft and smoke are drawn exactly as the
   screensaver draws them. Window and input handling live in pathview.c. */

#include <impulse.h>
#include <aurora.h>   /* aurora.h has no include guard: include it only through this header */

#include "maneuver.h"
#include "flown.h"
#include "scene.h"
#include "camera.h"
#include "settings.h"   /* FLYBY_SETTINGS and the lineup */
#include "smoke.h"      /* the screensaver's smoke per aircraft (Bucket 14); after aurora.h */

/* Where the screensaver puts things (flyby2_s.c FlyByMain). */
#define PV_ALTITUDE       120.0F
#define PV_START_DIST     500.0F

typedef struct
{
	BIPOSATT pos;
	int step;    /* Index of the step that flew this frame (-1: start) */
	int op;      /* FLYBY_STEP_... of that step (-1: start) */
} PVSAMPLE;

typedef struct
{
	int n;               /* Number of samples (frames flown = n-1) */
	int cap;
	PVSAMPLE *s;
	BIPOINT min,max;     /* Bounding box of the path */
	int truncated;       /* BI_TRUE if the path hit PV_MAX_FRAMES */
} PVPATH;

#define PV_MAX_FRAMES 20000

/***************************************************************************/
/* Scenes of two or three aircraft (Bucket 10c-2): looked at here, edited
   later. Aircraft 0 flies PVSTATE.path; the others PVSTATE.more[]. All
   tracks have the same number of samples: one moment per frame. */

#define PV_MAX_AIRCRAFT   FLYBY_SCENE_MAX_AIRCRAFT

/* PVSAMPLE.op of an aircraft flown by the scene's second pilot (beside the
   FLYBY_STEP_... of its own steps). */
#define PV_OP_FOLLOW      1000
#define PV_OP_FORM        1001
#define PV_OP_LEVEL       1002

/* One frame of a scene. */
typedef struct
{
	unsigned char mode[PV_MAX_AIRCRAFT];    /* FLYBY_SCENE_MODE_... */
	unsigned char smoke[PV_MAX_AIRCRAFT];   /* FLYBY_SMOKE | FLYBY_VAPOR left at that frame's place */
	unsigned char done[PV_MAX_AIRCRAFT];    /* its steps are flown: it flies straight on */
	signed char mainJet,mainBefore;         /* the aircraft the camera keeps, and the one before it */
	long since;                             /* frames since the main jet changed */
} PVSCENEFRAME;

#define PV_FRAMING_SPOTS  120      /* random camera spots the "in view" figures are taken over */
#define PV_FRAMING_FRAMES 600      /* at most this many frames of the scene per spot */
#define PV_MAX_FAR        4
#define PV_CLOSE_WARNING  15.0F    /* m: two aircraft closer than this get a warning */
#define PV_VIEW_WARNING   70       /* percent: everyone in view less often than this gets a warning */
#define PV_SIZE_WARNING   40.0F    /* pixels: a 19 m jet smaller than this at the far end gets a warning */
#define PV_REFERENCE_JET  19.0F    /* m */

/* What flying the scene showed (PvRebuild). */
typedef struct
{
	int endsByItself;         /* BI_FALSE: stopped at FLYBY_SCENE_MAX_FRAMES */
	real lowest,highest;      /* of every aircraft, m */
	real closest;             /* closest two aircraft come, m */
	int closestFrame,closestA,closestB;
	int nFar;                 /* FOLLOW / FORM steps that never get near their aircraft */
	struct
	{
		int aircraft,step,target,form;
		real wanted,best;
	} lost[PV_MAX_FAR];
	int allInView,mainInView; /* percent of the frames, over PV_FRAMING_SPOTS random camera spots */
	int allHere,mainHere;     /* the same from the camera spot shown */
	real farPixels;           /* a PV_REFERENCE_JET jet at the far end (90th-percentile distance), pixels on the screen */
	long screenW,screenH;     /* the screen those figures are for */
} PVSCENESTAT;

/* Start position and attitude for start direction dir (as FlyByMain). */
void PvStartPosition(BIPOSATT *start,long dir,real height);

/* Fly the steps from start, one sample per frame. flown: BI_TRUE = the
   built-in flight model (flown.c, as MtIsFlown decides), BI_FALSE = the
   steps one after another (maneuver.c). */
int PvSimulate(PVPATH *path,const FLYBY_STEP *step,int nStep,BIPOSATT *start,int flown);
void PvFreePath(PVPATH *path);

/***************************************************************************/

enum
{
	PV_CAM_ORBIT,
	PV_CAM_SCREENSAVER
};

typedef struct
{
	int mode;            /* PV_CAM_... */
	BIPOINT pivot;
	real dist;
	long h,p;
	int ortho;
} PVCAMERA;

/* The screensaver's camera for one pass (FlyByMain): dir, distance, height offset. */
typedef struct
{
	long dir;
	real dist;
	real dy;
} PVEYE;

typedef struct
{
	/* Scene */
	BIFLD fld;
	int fldLoaded;

	/* Aircraft models: true scale and enlarged copy */
	BISRF mdl,mdlBig;
	int mdlLoaded;
	int aircraft;        /* Index into FlyByAircraft[] */
	real scale;

	/* Maneuver being shown: its steps (set by the caller) */
	int maneuver;
	const FLYBY_STEP *step;
	int nStep;
	const char *maneuverName;
	const char *maneuverKey;
	real startHeight;    /* Of the maneuver being shown */
	int flown;           /* BI_TRUE: flown by the flight model (set by PvRebuild) */
	real lift;           /* Meters a flown maneuver starts higher to clear the ground (PvRebuild) */
	int selStep;         /* Step picked in the editor (drawn highlighted), -1: none */
	int selAircraft;     /* Scenes: the aircraft whose step that is (the one being edited) */
	long startDir;
	PVEYE eye;
	PVPATH path;
	int frame;

	/* Display options */
	int showBuildings;
	int showFineGrid;
	int showHeightLines;
	int showSmoke;       /* Screensaver smoke in orbit views */
	int showCamera;
	int ghostEvery;      /* Frames between ghost aircraft, 0 = off */
	int help;

	/* Playback (for the text only) */
	int playing;
	real speed;

	PVCAMERA cam;

	/* Smoke exactly as the screensaver builds it */
	ARSMOKECLASS smokeClass,vaporClass;
	ARSMOKEINST smokeInst,vaporInst;
	int smokeFrame;      /* Frame the smoke instances were built for, -1: none */
	real smokeTime;      /* CurrentTime of that frame */

	/* Text lines shown at the bottom (set by the caller) */
	const char *aircraftName;

	/* A scene (10c-2), or NULL: the single maneuver above. Set with
	   PvSetScene and PvSetSceneModel, flown by PvRebuild. */
	const FLYBY_SCENE_DEF *scene;
	int nAir;                                   /* aircraft flying: 1, or the scene's */
	PVPATH more[PV_MAX_AIRCRAFT-1];             /* tracks of aircraft 1 and 2 */
	PVSCENEFRAME *sf;                           /* one per sample */
	int sfCap;
	BISRF scMdl[PV_MAX_AIRCRAFT],scMdlBig[PV_MAX_AIRCRAFT];
	int scMdlLoaded[PV_MAX_AIRCRAFT];
	const char * const *scMdlFrom[PV_MAX_AIRCRAFT];   /* the model text each was made from, and at which size: */
	real scMdlScale[PV_MAX_AIRCRAFT];                 /* made again only when one of them changes */
	const char *scName[PV_MAX_AIRCRAFT];        /* each aircraft's name in the lineup (set by the caller) */
	int scMissing[PV_MAX_AIRCRAFT];             /* PV_AIRCRAFT_...: why the screensaver would not fly the scene */
	ARSMOKECLASS moreSmokeClass[PV_MAX_AIRCRAFT-1],moreVaporClass[PV_MAX_AIRCRAFT-1];
	ARSMOKEINST moreSmokeInst[PV_MAX_AIRCRAFT-1],moreVaporInst[PV_MAX_AIRCRAFT-1];
	int scOwner[PV_MAX_AIRCRAFT],scVersion[PV_MAX_AIRCRAFT];   /* the lineup aircraft and version each draws */
	PVSCENESTAT stat;

	/* The screen the screensaver camera view stands for (set by the
	   caller): the user's screen and the lens of the settings. 0 x 0: the
	   window itself. */
	long screenW,screenH;
	int lens;                                   /* FLYBY_LENS_... */
	int pickAircraft;                           /* the aircraft whose track PvPickSample found */

	/* Smoke per aircraft as the screensaver lays and draws it (smoke.h,
	   Bucket 14): the settings it comes from (PvSetSmokeSettings; NULL =
	   the defaults) and each aircraft's plan, made by PvBuildSmoke. */
	const FLYBY_SETTINGS *smokeSet;
	FLYBY_SMOKE_PLAN smokePlan[PV_MAX_AIRCRAFT];
} PVSTATE;

#define PV_AIRCRAFT_OK          0
#define PV_AIRCRAFT_NOT_LINEUP  1   /* this version's lineup has no such aircraft (a stand-in is drawn) */
#define PV_AIRCRAFT_NOT_TICKED  2   /* not ticked in Settings */

/* One-time setup: field, smoke classes. */
int PvInitialize(PVSTATE *pv,char **fieldData);

/* Aircraft model: lst = model text from data.c. */
int PvSetModel(PVSTATE *pv,const char * const *lst,real scale);

/* The settings each aircraft's smoke comes from ([Aircraft.KEY] Smoke= ...,
   Bucket 14); NULL = the defaults. set has to stay. */
void PvSetSmokeSettings(PVSTATE *pv,const FLYBY_SETTINGS *set);

/* Show a scene instead of the single maneuver (NULL: back to the maneuver;
   the caller then sets step, nStep and the rest again). def has to stay.
   Then give each aircraft its model, and fly with PvRebuild. */
void PvSetScene(PVSTATE *pv,const FLYBY_SCENE_DEF *def);
int PvSetSceneModel(PVSTATE *pv,int a,const char * const *lst,const char *name,int missing);

/* The usual way: show the scene with the lineup's own models (the model
   the scene names; the aircraft of the single view as a stand-in if the
   lineup has no such aircraft) and fly it. set: the settings, for which
   aircraft are ticked (NULL: all). PvSceneModels: the models again, after
   the size changed. */
void PvShowScene(PVSTATE *pv,const FLYBY_SCENE_DEF *def,const FLYBY_SETTINGS *set);
void PvSceneModels(PVSTATE *pv,const FLYBY_SETTINGS *set);

/* The scene being shown was changed where it is (the editor, 10c-3): its
   aircraft and models again, flown again; the frame, the picked step and
   the view stay. */
void PvSceneEdited(PVSTATE *pv,const FLYBY_SETTINGS *set);

/* Re-fly the current maneuver or scene (after changing it or the start direction). */
void PvRebuild(PVSTATE *pv);

/* Track and model of aircraft a (0: the single aircraft, or a scene's first). */
PVPATH *PvPathOf(PVSTATE *pv,int a);

void PvSetFrame(PVSTATE *pv,int frame);

/* Camera */
void PvGetProjection(BIPROJ *prj,PVCAMERA *cam);   /* the orbit views */

/* The projection the view is drawn with. In the screensaver camera view
   this is the screensaver's own lens for the screen PVSTATE.screenW x
   screenH, fitted into the window (camera.h). */
void PvViewProjection(PVSTATE *pv,BIPROJ *prj);

/* That screen's own projection (what the camera rule and the "in view"
   figures use), and how much smaller it is drawn in the window. */
real PvScreenProjection(PVSTATE *pv,BIPROJ *screen);
void PvCameraFit(PVSTATE *pv);            /* 3/4 view of the whole path */
void PvCameraPreset(PVSTATE *pv,int v);   /* 1 front 2 rear 3 right 4 left 5 top 6 bottom */
void PvCameraOrbit(PVCAMERA *cam,long dx,long dy);
void PvCameraPan(PVCAMERA *cam,long dx,long dy);
void PvCameraZoom(PVCAMERA *cam,real notches);
void PvGetEye(BIPOSATT *eye,PVSTATE *pv);
void PvScreensaverEyePoint(BIPOINT *p,PVEYE *eye);

/* Index of the path sample nearest to screen point (sx,sy), or -1. */
int PvPickSample(PVSTATE *pv,long sx,long sy,long tolerancePix);

/* Draw one frame into the back buffer (the caller swaps). */
void PvDraw(PVSTATE *pv);

/* Text describing a step, e.g. "Pitch up 360 deg". */
void PvStepText(char *buf,int size,const FLYBY_STEP *step);

#endif
