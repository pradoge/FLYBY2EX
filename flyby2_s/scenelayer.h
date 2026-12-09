#ifndef FLYBY_SCENELAYER_H_IS_INCLUDED
#define FLYBY_SCENELAYER_H_IS_INCLUDED

/* Scenes as data, in two layers (Bucket 10c-1).

   Layer 1: the built-in scenes compiled in (FlyBySceneTable, scene.c).
   Layer 2: the settings file's [Scene.KEY] sections, which hold only what
   differs from them:

     [Scene.CHASE]               a built-in scene shown (they ship hidden):
     Show=1
     [Scene.ESCORT]              a built-in scene changed: any line left out
     Camera=back                 keeps the built-in value; Step2= lines
     Step2=FORM(1,30,50,2,13)    replace all the steps of aircraft 2
     Step2=AHEAD(400)
     [Scene.MY_SCENE]            your own scene (a KEY the table doesn't
     Name=My scene               have): added after the built-in ones, in
     Aircraft1=F14               file order. It needs two or three
     Step1=AHEAD(2000)           aircraft, each with an AircraftN= line and
     Aircraft2=SU27              StepN= lines, and a PlaceN= line for
     Place2=200,0,10             aircraft 2 and 3
     Step2=FOLLOW(1,120,8,0)

   The lines of a section (N = the aircraft, 1 to 3; in brackets: what is
   allowed, and what a scene of your own gets when the line is left out):

     Name=text
     Show=1/0
     Start=meters              start height (10-5000; 150 if left out)
     Distance=meters           aircraft 1 starts this far from the field
                               center, heading for it (100-5000; 500)
     Camera=1997|middle|back   the camera stands 50-199, 150-300 or 250-400 m
                               from the field center (1997)
     EndsWith=N                the scene ends when this aircraft has flown
                               its steps (1)
     AircraftN=KEY[,version]   which aircraft: its key in the lineup (the
                               names of the [Aircraft] section) and which of
                               its models, 1 or 2 (1 if left out).
                               AircraftN=none takes the last aircraft of a
                               built-in scene out
     RoleN=text                what it is in the scene ("Defender")
     PlaceN=back,right,above[,heading]
                               where aircraft 2 or 3 starts from aircraft 1:
                               meters behind it, to its right and above it,
                               and its heading from aircraft 1's in angle
                               units (65536 = 360 degrees, + = to the left)
     SmokeN=1997|always        smoke as in 1997, or on the whole time
     StepN=step                one step: as in maneuver_table.h, e.g.
                               AHEAD(470) or BANK(13653,1), or one of
                                 SPEED(m/s)
                                 FOLLOW(aircraft,behind,above,seconds)
                                 FORM(aircraft,back,right,above,seconds)
                               (scene.h; seconds 0 = to the end of the scene)

   A section that can't be read is ignored (a built-in scene stays as
   built) and kept in the file as it is; lines this version doesn't know are
   kept too. A newer build's new built-in scenes always appear; your changes
   stay. */

#include "settings.h"
#include "scene.h"

#define FLYBY_SCENELAYER_KEY_LEN    32
#define FLYBY_SCENELAYER_NAME_LEN   48
#define FLYBY_SCENELAYER_MAX_OWN    64   /* room kept for your own scenes */
#define FLYBY_SCENELAYER_MAX_SCENE  (FLYBY_SCENE_MAX_BUILTIN+FLYBY_SCENELAYER_MAX_OWN)   /* built-in and
                                         your own together: every built-in scene fits (scene.c checks the
                                         table), and at least MAX_OWN of yours */
#define FLYBY_SCENELAYER_MAX_BAD    16

/* The camera's distance from the field center: a choice of three (user,
   2026-11-28). */
#define FLYBY_SCENE_CAMERA_1997     0   /* 50-199 m, as a single aircraft in 1997 */
#define FLYBY_SCENE_CAMERA_MIDDLE   1   /* 150-300 m */
#define FLYBY_SCENE_CAMERA_BACK     2   /* 250-400 m */
#define FLYBY_SCENE_NUM_CAMERA      3

/* What the lines may hold */
#define FLYBY_SCENE_DEFAULT_START   150.0F   /* m */
#define FLYBY_SCENE_DEFAULT_DIST    500.0F   /* m, as a single aircraft */
#define FLYBY_SCENE_MIN_DIST        100.0F
#define FLYBY_SCENE_MAX_DIST        5000.0F
#define FLYBY_SCENE_MAX_PLACE       2000.0F  /* m, each way */
#define FLYBY_SCENE_MIN_SPEED       55.0F    /* SPEED, m/s (scene.c holds a speed in this range) */
#define FLYBY_SCENE_MAX_SPEED       140.0F
#define FLYBY_SCENE_MAX_OFFSET      500.0F   /* FOLLOW above, FORM back / right / above: m, each way */
#define FLYBY_SCENE_MAX_SECONDS     300.0F   /* FOLLOW, FORM */

/* One aircraft of a scene, editable. */
typedef struct
{
	char name[FLYBY_SCENELAYER_NAME_LEN];     /* its role: "Defender" */
	char aircraft[FLYBY_SCENELAYER_KEY_LEN];  /* key in the lineup */
	int version;                              /* which of that aircraft's models (0, 1) */
	real back,right,up;                       /* where it starts from aircraft 0, m */
	long heading;                             /* its start heading from aircraft 0's, angle units */
	int smokeAlways;
	int nStep;
	FLYBY_SCENE_STEP step[FLYBY_SCENE_MAX_STEPS];
} FLYBY_SCENEEDIT_PART;

/* One scene, editable. */
typedef struct
{
	char key[FLYBY_SCENELAYER_KEY_LEN];       /* name in the settings file; never changes */
	char name[FLYBY_SCENELAYER_NAME_LEN];
	int show;
	real startHeight;                         /* m */
	real startDist;                           /* m */
	int camera;                               /* FLYBY_SCENE_CAMERA_... */
	int endOn;                                /* the scene ends with this aircraft's steps (0-2) */
	int nAircraft;
	FLYBY_SCENEEDIT_PART aircraft[FLYBY_SCENE_MAX_AIRCRAFT];
} FLYBY_SCENEEDIT;

typedef struct
{
	int n;
	FLYBY_SCENEEDIT scene[FLYBY_SCENELAYER_MAX_SCENE];
} FLYBY_SCENELIST;

typedef struct
{
	int shipped[FLYBY_SCENELAYER_MAX_SCENE];   /* 1: scene i is a built-in one */
	int changed[FLYBY_SCENELAYER_MAX_SCENE];   /* 1: built-in, changed, shown or hidden by the settings file */
	int nBad;                                  /* sections that couldn't be read (ignored) */
	char badKey[FLYBY_SCENELAYER_MAX_BAD][FLYBY_SCENELAYER_KEY_LEN];
	char badWhy[FLYBY_SCENELAYER_MAX_BAD][96];
} FLYBY_SCENELAYER_INFO;

/* The camera choice's distances, and the choice a scene of the built-in
   table has (the nearest one). */
void FlyBySceneCameraRange(int camera,real *camMin,real *camMax);
int FlyBySceneCameraOf(real camMin,real camMax);
const char *FlyBySceneCameraWord(int camera);   /* "1997", "middle", "back" */

/* One built-in scene as an editable one, and the whole built-in table. */
void FlyBySceneEditFromDef(FLYBY_SCENEEDIT *sc,const FLYBY_SCENE_DEF *def);
void FlyBySceneListFromTable(FLYBY_SCENELIST *lst);

/* The scene as the flight code takes it. def points into sc: sc has to
   stay where it is, unchanged, for as long as def is used. */
void FlyBySceneEditToDef(FLYBY_SCENE_DEF *def,const FLYBY_SCENEEDIT *sc);

/* BI_TRUE if the two scenes are the same in everything that is saved. */
int FlyBySceneEditSame(const FLYBY_SCENEEDIT *a,const FLYBY_SCENEEDIT *b);
int FlyBySceneSameStep(const FLYBY_SCENE_STEP *a,const FLYBY_SCENE_STEP *b);

/* One step as written in the settings file, e.g. FOLLOW(1,120,8,0) (the
   aircraft are numbered from 1 there), and back: BI_OK, or BI_ERR with a
   message in err. Capital or small letters. */
void FlyBySceneStepCall(char *call,int size,const FLYBY_SCENE_STEP *step);
int  FlyBySceneParseStep(const char *text,FLYBY_SCENE_STEP *step,char *err,int errSize);

/* Text such as "Follow aircraft 1: 120 m behind, 8 m above". */
void FlyBySceneStepText(char *buf,int size,const FLYBY_SCENE_STEP *step);

/* BI_OK if the scene can be flown and saved: two or three aircraft, each
   with a lineup key and steps, FOLLOW and FORM steps that name another
   aircraft of the scene, and every value in its range. Else BI_ERR with a
   message in why. */
int FlyBySceneEditCheck(const FLYBY_SCENEEDIT *sc,char *why,int whySize);

/* Editing (Bucket 10c-3): what the scene editor does to a scene or a list.
   Each leaves what it touches sound (FlyBySceneEditCheck). */

/* A name or a role as it is kept: no control characters, no blanks at its
   ends, at most size-1 characters (so it reads back from the file as it
   is). */
void FlyBySceneSetText(char *dst,int size,const char *src);

/* One step of a kind with its usual values: FLYBY_SCENE_SPEED,
   FLYBY_SCENE_FOLLOW or FLYBY_SCENE_FORM on aircraft target, or
   FLYBY_SCENE_NATIVE (300 m straight ahead). */
void FlyBySceneStepDefault(FLYBY_SCENE_STEP *step,int kind,int target);

/* A new scene at the end of the list: a copy of like named "Copy of ...",
   or (like NULL) a starter scene of two aircraft, the second following the
   first through a turn. It is shown. Its KEY is made from its name; it is
   not used in the list and is none of avoid's sections that couldn't be
   read (avoid may be NULL). Returns its index, or -1 if the list is full. */
int FlyBySceneListAdd(FLYBY_SCENELIST *lst,const FLYBY_SCENEEDIT *like,const FLYBY_SCENELAYER_INFO *avoid);
void FlyBySceneListDelete(FLYBY_SCENELIST *lst,int i);

/* A third aircraft: the same kind as the second, starting behind and above
   it and following it. Returns its number in the scene (2), or -1 if the
   scene has three already. */
int FlyBySceneAddAircraft(FLYBY_SCENEEDIT *sc);

/* How many steps of the other aircraft follow or hold formation on
   aircraft a. */
int FlyBySceneStepsOn(const FLYBY_SCENEEDIT *sc,int a);

/* Takes aircraft a out of a scene of three (not the first: the others are
   placed from it). The aircraft after it moves up; the steps of the others
   that follow or hold formation on it are taken out (an aircraft left
   without steps flies straight ahead), those on the aircraft after it are
   renumbered, and the scene ends with aircraft 1 if it ended with this one.
   BI_OK, or BI_ERR (nothing changed). */
int FlyBySceneRemoveAircraft(FLYBY_SCENEEDIT *sc,int a);

/* The built-in scenes with the settings' scene sections applied. info may
   be NULL. */
void FlyBySceneLayerRead(FLYBY_SCENELIST *lst,const FLYBY_SETTINGS *s,FLYBY_SCENELAYER_INFO *info);

/* Write s->sceneText from lst: only what differs from the built-in scenes,
   your own scenes whole, plus the sections that couldn't be read and
   unknown lines, as they were. Returns BI_OK, or BI_ERR if it didn't fit
   or a scene of lst fails FlyBySceneEditCheck (s unchanged). */
int FlyBySceneLayerWrite(FLYBY_SETTINGS *s,const FLYBY_SCENELIST *lst);

#endif
