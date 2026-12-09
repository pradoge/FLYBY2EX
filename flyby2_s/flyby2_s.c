#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

#include <time.h>

#include <impulse.h>
#include <hotas.h>
#include <skyhawk.h>

#include <aurora.h>

#include "data.h"
#include "lineup.h"
#include "maneuver.h"
#include "flown.h"
#include "glow.h"
#include "camera.h"
#include "scene.h"
#include "scenelayer.h"
#include "canopy.h"
#include "mantable.h"
#include "manlayer.h"
#include "settings.h"
#include "smoke.h"

extern int ScSvInterval(void);
extern int ScSvMain(void);
extern int ScSvInitialize(void);
extern int ScSvTerminate(void);

typedef struct {
	int aircraft;
} SHOWOBJ;

/***************************************************************************/
int PrintFunc(char *str);
int LoadEmbeddedFile(void);
void FlyByBeginTiming(int steady);
void FlyByEndTiming(void);
void FlyByWaitFrame(void);
void FlyByMain(void);
void FlyByShow(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye);
int FlyByPickModel(void);
static void FlyByMakeManeuvers(void);
void FlyByManeuverFly(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,const FLYBY_MANEUVER *man);
real PassedTime(void);
void DrawScreen(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye);
static void FlyBySceneBegin(const SHOWOBJ *show);
static void FlyBySceneFrame(const SHOWOBJ *show,const BIPOSATT *obj);
static void FlyBySceneFree(void);
static void FlyByDrawScene(BIPOSATT *eye);
void Proceed(BIPOSATT *obj,real dist);
void FlyByAhead(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,real dist);
void FlyByPitch(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,long ctr,long sgn);
void FlyByBank(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,long ctr,long sgn);
void FlyByTurn(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,long ctr,long sgn);
void FlyByStepFly(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,const FLYBY_STEP *step);
void FlyByFlownFly(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,const FLYBY_MANEUVER *man);
/***************************************************************************/

#define MAX_N_AIRCRAFT FLYBY_MAX_MODELS   /* every version of every aircraft (lineup.h): never too few */
int nFld;
BIFIELD fld[1];
int nAir;
BISRFMODEL air[MAX_N_AIRCRAFT];
FLYBY_GLOW airGlow[MAX_N_AIRCRAFT];   /* Exhaust glow faces of air[i] (glow.h) */
int airOwner[MAX_N_AIRCRAFT];         /* Lineup index (FlyByAircraft) of air[i] */
int airVersion[MAX_N_AIRCRAFT];       /* Which of its owner's models air[i] is (FlyByAircraft[].model[]) */

/* The aircraft that fly, each once, with their models' place in air[]
   (an aircraft's ticked versions are loaded one after the other). Each
   aircraft is picked equally often, then one of its versions (user,
   2026-11-25). */
int nFly;
int flyFirst[FLYBY_MAX_AIRCRAFT];
int flyCount[FLYBY_MAX_AIRCRAFT];
int GlowFlicker=BI_OFF;               /* Settings: "Exhaust glow flicker" */
int FlyBySplitIdle=0;                 /* Engine at idle in a split-throttle step: +1 left, -1 right */
FLYBY_CAMERA FlyByCam;                /* The camera layer (camera.h): lens and where the eye looks */
int FlyByTestScene=0;                 /* [Debug] TestScene: 2 or 3 = that many aircraft fly every pass in trail */
int FlyByScenes=0;                    /* [Debug] Scenes: percent of the passes that fly a scene (0: one pass in five while a scene is shown) */
real altitude=120.0F;

int DefSmokeType=ARS_SOLIDSMOKE;

/***************************************************************************/

real TimeScale=1.0F;

/* Renderer scratch memory (three buffers). Must hold the face list of the
   biggest model (about 128 bytes per face) or that model is silently not
   drawn; 0x20000 (128 KB) was too small for the Su-24 and MiG-31. */
#define BIWORKSIZE 0x100000L
char BiWork[BIWORKSIZE];
char BiWork2[BIWORKSIZE];
char BiWork3[BIWORKSIZE];
const unsigned long FlyByWorkSize=BIWORKSIZE;   /* For the Configure aircraft window (configurator.c) */

int ReadyToGo=BI_ERR;

int ScSvInitialize(void)
{
	BIPROJ prj;

	FlyByTimingMark(FLYBY_TIMING_INIT);
	BiMemoryInitialize();
	BiCalcInitialize();
	BiGraphInitialize(BiWork,BIWORKSIZE);
	BiGraphSetBuffer2(BiWork2,BIWORKSIZE);
	BiGraphSetBuffer3(BiWork3,BIWORKSIZE);
	BiDeviceInitialize();

	BiSetWindowName("FLYBY");
	BiOpenWindow(640,480);

	BiGetStdProjection(&prj);
	BiSetProjection(&prj);
	BiSetShadMode(BI_ON);

	HtInitialize();
	ArInitialize();

	SkSetPrintFunc(PrintFunc);

	srand((long)time(NULL));

	ReadyToGo=LoadEmbeddedFile();   /* reads the settings file (settings.c) */
	FlyByTimingMark(FLYBY_TIMING_MODELS);
	GlowFlicker=(FlyByLoadGlowFlicker()!=0 ? BI_ON : BI_OFF);
	FlyByCameraInit(&FlyByCam,FlyByLoadWideView()!=0 ? FLYBY_LENS_WIDE_VIEW : FLYBY_LENS_1997);
	FlyByTestScene=FlyByLoadTestScene();
	FlyByScenes=(FlyBySettingsGet()->steppedManeuvers!=0 ? 0 : FlyByLoadScenes());   /* scenes need the flight model */
	FlyByBeginTiming(FlyByLoadSteadyTiming());
	return 0;
}

int ScSvMain(void)
{
	if(ReadyToGo==BI_OK)
	{
		FlyByMain();
	}
	return 0;
}

int ScSvTerminate(void)
{
	int i;
	FlyByEndTiming();
	for(i=0; i<nFld; i++)
	{
		ArFreeFld(&fld[i]);
	}
	FlyBySceneFree();
	for(i=0; i<nAir; i++)
	{
		ArFreeSrf(&air[i]);
	}
	BiCloseWindow();
	return 0;
}

/***************************************************************************/

int PrintFunc(char *str)
{
	HtMessageBox(str,NULL);
	return 0;
}

int LoadEmbeddedFile(void)
{
	/* Airfield matches the original 1997 build. */
	ArLoadFldFromString(&fld[nFld++],(char **)AIRPORT1997);

	/* Aircraft: whatever is ticked in Settings (see lineup.c / config.c). */
	{
		int i,j,all,sel[FLYBY_MAX_AIRCRAFT];
		const FLYBY_SETTINGS *s=FlyBySettingsGet();
		FlyByLoadSelection(sel);

		/* Never fly an empty sky: if nothing is selected, use everything. */
		for(all=0; all<2 && nAir==0; all++)
		{
			for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
			{
				if(all==0 && sel[i]==0)
				{
					continue;
				}
				for(j=0; j<FLYBY_MODELS_PER_AIRCRAFT; j++)
				{
					if(FlyByAircraft[i].model[j]!=NULL && nAir<MAX_N_AIRCRAFT &&
					   (all!=0 || FlyBySettingsVersionFlies(s,i,j)))   /* Configure aircraft: Versions */
					{
						if(nFly==0 || airOwner[flyFirst[nFly-1]]!=i)
						{
							flyFirst[nFly]=nAir;
							flyCount[nFly]=0;
							nFly++;
						}
						ArLoadSrfFromString(&air[nAir],(char **)FlyByAircraft[i].model[j]);
						FlyByGlowFindAircraft(&airGlow[nAir],&air[nAir],i,&s->glowTune[i]);
						FlyByCanopyPaint(&air[nAir],i,s->canopy[i]);   /* Configure aircraft: Canopy */
						airOwner[nAir]=i;
						airVersion[nAir]=j;
						flyCount[nFly-1]++;
						nAir++;
					}
				}
			}
		}
	}

	FlyByMakeManeuvers();   /* built-in table + the settings file's maneuvers */

	// DefSmokeType=ARS_SOLIDSMOKE;
	// DefSmokeType=ARS_WIRESMOKE;
	// DefSmokeType=ARS_TRAILSMOKE;
	DefSmokeType=ARS_RIBBONSMOKE;

	altitude=(real)120.0;

	return BI_OK;
}



/***************************************************************************/

real CurrentTime;
ARSMOKECLASS SmokeClass,VaporClass;
ARSMOKEINST SmokeInst,VaporInst;

int QuitFlag;

/* One aircraft's smoke: the ribbon and the vapor trail. Every aircraft of
   a scene has its own set (Bucket 10a), set up by FlyBySmokeSetInit and,
   when its pass begins, for the aircraft flying (smoke.h, Bucket 14). The
   plan of each says where its points are laid and how its ribbons are
   drawn. */
static FLYBY_SMOKE_PLAN FlyBySmokePlans[FLYBY_SCENE_MAX_AIRCRAFT];

/***************************************************************************/
/* The scene (Bucket 10a, 10b): everything that flies in one pass.

   A single maneuver is a scene of one aircraft. The code that flies it is
   unchanged: it hands the aircraft's position to DrawScreen every frame as
   it always did, and that aircraft is number 0 of the scene, with the 1997
   smoke pair (SmokeInst, VaporInst).

   A scene (scene.h) flies two or three aircraft, each on its own steps
   (FlyBySceneShow). The scenes are the built-in ones with the settings
   file's [Scene.KEY] sections applied (scenelayer.h, 10c); the screensaver
   flies the shown ones (FlyByPickScene).

   Every aircraft of a scene has its own model to draw (a copy, so the glow
   flicker and the idle-engine glow are each aircraft's own), its own smoke
   set (grayer ribbons for the second and third aircraft), and its own idle
   engine.

   [Debug] TestScene=2 or 3 in the settings file: every pass flies that many
   of the aircraft in trail. A follower does what the aircraft ahead did 12
   frames (120 m) earlier, smoke included. It tests the scene drawing only. */

#define FLYBY_TEST_FOLLOWERS      (FLYBY_SCENE_MAX_AIRCRAFT-1)
#define FLYBY_TEST_TRAIL_FRAMES   12       /* A follower is this many frames behind the aircraft ahead */
#define FLYBY_TEST_FRAME_METERS   10.0F    /* Flown per frame on the way in (100 m/s) */
#define FLYBY_TEST_HISTORY        (FLYBY_TEST_TRAIL_FRAMES*FLYBY_TEST_FOLLOWERS+1)

typedef struct
{
	BISRFMODEL *srf;                       /* The model drawn */
	FLYBY_GLOW *glow;                      /* Its exhaust glow faces */
	BIPOSATT pos;
	int idle;                              /* Engine at idle in a split-throttle step: +1 left, -1 right */
	ARSMOKECLASS *smokeClass,*vaporClass;  /* Its smoke set */
	ARSMOKEINST *smoke,*vapor;
	const FLYBY_SMOKE_PLAN *plan;          /* Where its smoke is laid and how it is drawn (smoke.h) */
} FLYBY_SCENE_AIRCRAFT;

static int FlyBySceneN=1;                  /* Aircraft in the scene */
static int FlyBySceneMain=0;               /* The main jet: the one the camera must not lose */
static int FlyBySceneMainBefore=0;         /* The main jet before the last change */
static real FlyBySceneMainWeight=1.0F;     /* How far the eye has turned to the new main jet's view, 0 to 1 */
static FLYBY_SCENE_AIRCRAFT FlyByScene[FLYBY_SCENE_MAX_AIRCRAFT];

/* Called for every aircraft just after it is put on the draw list: parts
   that are drawn with one aircraft only (Bucket 11's cockpit). */
static void (*FlyByDrawAircraftHook)(int aircraft,const BIPOSATT *pos)=NULL;

/* Model copies, one per aircraft of the scene, and the smoke sets of the
   second and third aircraft. */
static BISRFMODEL FlyByCopySrf[FLYBY_SCENE_MAX_AIRCRAFT];
static FLYBY_GLOW FlyByCopyGlow[FLYBY_SCENE_MAX_AIRCRAFT];
static int FlyByCopyOwner[FLYBY_SCENE_MAX_AIRCRAFT]={-1,-1,-1};   /* Lineup index of the copy, -1 = none yet */
static int FlyByCopyVersion[FLYBY_SCENE_MAX_AIRCRAFT]={0,0,0};
static ARSMOKECLASS FlyByMoreSmokeClass[FLYBY_TEST_FOLLOWERS],FlyByMoreVaporClass[FLYBY_TEST_FOLLOWERS];
static ARSMOKEINST FlyByMoreSmokeInst[FLYBY_TEST_FOLLOWERS],FlyByMoreVaporInst[FLYBY_TEST_FOLLOWERS];
static int FlyByMoreSmokeReady=0;
static int FlyBySceneSmokeOn[FLYBY_SCENE_MAX_AIRCRAFT][2];        /* A piece of smoke / vapor is being laid */

/* The followers of the test scene. */
typedef struct
{
	BIPOSATT pos;
	int idle;
	int smoke;   /* FLYBY_SMOKE | FLYBY_VAPOR the leader left at this position */
} FLYBY_TEST_FRAME;

static FLYBY_TEST_FRAME FlyByTestHistory[FLYBY_TEST_HISTORY];   /* The leader's last frames */
static long FlyByTestFrames=0;                                  /* Frames drawn in this pass */
static real FlyByTestLastTime=-1.0F;                            /* CurrentTime at the frame before */

static FLYBY_SCENE_FLIGHT FlyBySceneFlight;                     /* The scene being flown (big: not on the stack) */

/* Scene aircraft i gets its own copy of this aircraft's model. */
static void FlyBySceneCopy(int i,int owner,int version)
{
	if(FlyByCopyOwner[i]!=owner || FlyByCopyVersion[i]!=version)
	{
		const FLYBY_SETTINGS *s=FlyBySettingsGet();
		if(FlyByCopyOwner[i]>=0)
		{
			ArFreeSrf(&FlyByCopySrf[i]);
		}
		ArLoadSrfFromString(&FlyByCopySrf[i],(char **)FlyByAircraft[owner].model[version]);
		FlyByGlowFindAircraft(&FlyByCopyGlow[i],&FlyByCopySrf[i],owner,&s->glowTune[owner]);
		FlyByCanopyPaint(&FlyByCopySrf[i],owner,s->canopy[owner]);
		FlyByCopyOwner[i]=owner;
		FlyByCopyVersion[i]=version;
	}
}

/* The smoke sets of the second and third aircraft, made when first needed.
   Ribbons in grays, to tell the aircraft apart: light gray, gray. */
static void FlyByMoreSmokeInit(void)
{
	static const unsigned gray[FLYBY_TEST_FOLLOWERS][3]={{184,188,204},{136,140,160}};
	int i;
	if(FlyByMoreSmokeReady==0)
	{
		for(i=0; i<FLYBY_TEST_FOLLOWERS; i++)
		{
			BICOLOR col;
			FlyBySmokeSetInit(&FlyByMoreSmokeClass[i],&FlyByMoreVaporClass[i],&FlyByMoreSmokeInst[i],&FlyByMoreVaporInst[i]);
			BiSetColorRGB(&col,gray[i][0],gray[i][1],gray[i][2]);
			ArSetSmokeColor(&FlyByMoreSmokeClass[i],DefSmokeType,&col,&col,1.0F);
		}
		FlyByMoreSmokeReady=1;
	}
}

/* Scene aircraft i draws its copy and smokes with its own set (aircraft 0:
   the 1997 pair). */
static void FlyBySceneUseCopy(int i)
{
	FLYBY_SCENE_AIRCRAFT *a=&FlyByScene[i];
	a->srf=&FlyByCopySrf[i];
	a->glow=&FlyByCopyGlow[i];
	a->plan=&FlyBySmokePlans[i];
	if(i==0)
	{
		a->smokeClass=&SmokeClass;
		a->vaporClass=&VaporClass;
		a->smoke=&SmokeInst;
		a->vapor=&VaporInst;
	}
	else
	{
		a->smokeClass=&FlyByMoreSmokeClass[i-1];
		a->vaporClass=&FlyByMoreVaporClass[i-1];
		a->smoke=&FlyByMoreSmokeInst[i-1];
		a->vapor=&FlyByMoreVaporInst[i-1];
	}
}

/* Leaves smoke where scene aircraft i is now: flags = FLYBY_SMOKE |
   FLYBY_VAPOR. A piece begins and ends as the flags change. */
static void FlyBySceneSmoke(int i,int flags)
{
	FLYBY_SCENE_AIRCRAFT *a=&FlyByScene[i];
	int k;
	for(k=0; k<2; k++)
	{
		ARSMOKEINST *inst=(k==0 ? a->smoke : a->vapor);
		int want=((flags&(k==0 ? FLYBY_SMOKE : FLYBY_VAPOR))!=0 ? 1 : 0);
		if(want!=0 && FlyBySceneSmokeOn[i][k]==0)
		{
			ArBeginAppendSmokeNode(inst);
		}
		else if(want==0 && FlyBySceneSmokeOn[i][k]!=0)
		{
			ArEndAppendSmokeNode(inst);
		}
		FlyBySceneSmokeOn[i][k]=want;
		if(want!=0)
		{
			FlyBySmokeLay(a->plan,inst,k,&a->pos,CurrentTime);
		}
	}
}

/* Start of a pass of one aircraft (FlyByShow). */
static void FlyBySceneBegin(const SHOWOBJ *show)
{
	int i;

	FlyBySceneN=1;
	FlyBySceneMain=0;
	FlyBySceneMainBefore=0;
	FlyBySceneMainWeight=1.0F;
	if(FlyByTestScene<2)
	{
		return;
	}

	FlyByMoreSmokeInit();
	for(i=1; i<FlyByTestScene && i<FLYBY_SCENE_MAX_AIRCRAFT; i++)
	{
		FlyBySceneCopy(i,airOwner[show->aircraft],airVersion[show->aircraft]);
		FlyBySmokePlans[i]=FlyBySmokePlans[0];   /* the same aircraft: the same smoke */
		FlyBySmokeClassPlan(&FlyByMoreSmokeClass[i-1],&FlyByMoreVaporClass[i-1],&FlyBySmokePlans[i]);
		ArClearSmokeInstance(&FlyByMoreSmokeInst[i-1]);
		ArClearSmokeInstance(&FlyByMoreVaporInst[i-1]);
		FlyBySceneSmokeOn[i][0]=0;
		FlyBySceneSmokeOn[i][1]=0;
	}
	FlyByTestFrames=0;
	FlyByTestLastTime=-1.0F;
	FlyBySceneN=i;
}

/* Has the smoke instance got a point newer than the time given? */
static int FlyBySmokeNewPoint(const ARSMOKEINST *inst,real since)
{
	return ((inst->nPth>0 && inst->pth[inst->nPth-1].t>since) ? 1 : 0);
}

/* One frame of the test scene's followers (aircraft 1 and 2). */
static void FlyByTestSceneFrame(void)
{
	FLYBY_TEST_FRAME *now=&FlyByTestHistory[FlyByTestFrames%FLYBY_TEST_HISTORY];
	int i;

	now->pos=FlyByScene[0].pos;
	now->idle=FlyByScene[0].idle;
	now->smoke=(FlyBySmokeNewPoint(&SmokeInst,FlyByTestLastTime) ? FLYBY_SMOKE : 0)
	          |(FlyBySmokeNewPoint(&VaporInst,FlyByTestLastTime) ? FLYBY_VAPOR : 0);

	for(i=1; i<FlyBySceneN; i++)
	{
		FLYBY_SCENE_AIRCRAFT *a=&FlyByScene[i];
		long src=FlyByTestFrames-(long)i*FLYBY_TEST_TRAIL_FRAMES;
		int smoke=0;

		FlyBySceneUseCopy(i);
		if(src>=0)
		{
			const FLYBY_TEST_FRAME *then=&FlyByTestHistory[src%FLYBY_TEST_HISTORY];
			a->pos=then->pos;
			a->idle=then->idle;
			smoke=then->smoke;
		}
		else
		{
			/* Not at the leader's start yet: on the straight line into it. */
			BIVECTOR back;
			a->pos=FlyByTestHistory[0].pos;
			a->idle=0;
			BiSetPoint(&back,0,0,FLYBY_TEST_FRAME_METERS*(real)src);
			BiRotLtoG(&back,&back,&a->pos.a);
			BiAddPoint(&a->pos.p,&a->pos.p,&back);
		}
		FlyBySceneSmoke(i,smoke);
	}
	FlyByTestLastTime=CurrentTime;
	FlyByTestFrames++;
}

/* One frame of a pass of one aircraft (DrawScreen): aircraft 0 is the one
   the caller flies. */
static void FlyBySceneFrame(const SHOWOBJ *show,const BIPOSATT *obj)
{
	FLYBY_SCENE_AIRCRAFT *a=&FlyByScene[0];
	a->srf=&air[show->aircraft];
	a->glow=&airGlow[show->aircraft];
	a->pos=*obj;
	a->idle=FlyBySplitIdle;
	a->smokeClass=&SmokeClass;
	a->vaporClass=&VaporClass;
	a->smoke=&SmokeInst;
	a->vapor=&VaporInst;
	a->plan=&FlyBySmokePlans[0];
	if(FlyBySceneN>1)
	{
		FlyByTestSceneFrame();
	}
}

/* The model an aircraft of a scene flies: the aircraft with that key, if
   it is in the lineup that is loaded (ticked in Settings), in the version
   the scene names if that one flies, else in the first version that does.
   BI_FALSE: the aircraft is not loaded (the scene is not flown). */
static int FlyBySceneModel(const FLYBY_SCENE_PART *part,int *owner,int *version)
{
	int i,k,found=-1;
	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		if(strcmp(FlyByAircraft[i].key,part->aircraft)==0)
		{
			break;
		}
	}
	if(i>=FlyByNumAircraft || i>=FLYBY_MAX_AIRCRAFT)
	{
		return BI_FALSE;
	}
	for(k=0; k<nAir; k++)
	{
		if(airOwner[k]==i && (found<0 || airVersion[k]==part->version))
		{
			found=k;
		}
	}
	if(found<0)
	{
		return BI_FALSE;
	}
	*owner=i;
	*version=airVersion[found];
	return BI_TRUE;
}

/* How much higher the scene has to start to stay clear of the ground
   (FlyBySceneLift flies the whole scene once: remembered per scene). */
static real FlyBySceneLiftOf(const FLYBY_SCENE_DEF *def)
{
	#define FLYBY_SCENE_LIFTS 32
	static const FLYBY_SCENE_DEF *known[FLYBY_SCENE_LIFTS];
	static real lift[FLYBY_SCENE_LIFTS];
	static int nKnown=0;
	int i;
	for(i=0; i<nKnown; i++)
	{
		if(known[i]==def)
		{
			return lift[i];
		}
	}
	if(nKnown>=FLYBY_SCENE_LIFTS)
	{
		return FlyBySceneLift(def,NULL);
	}
	known[nKnown]=def;
	lift[nKnown]=FlyBySceneLift(def,NULL);
	return lift[nKnown++];
}

/* Flies one scene: a whole pass. BI_FALSE = it was not flown (one of its
   aircraft is not in the lineup that is loaded). The lead aircraft starts
   startDist from the field center, heading for it, as a single aircraft
   does from 500 m; the eye stands as in 1997, at the scene's own distance. */
static int FlyBySceneShow(const FLYBY_SCENE_DEF *def)
{
	FLYBY_SCENE_FLIGHT *sf=&FlyBySceneFlight;
	BIPOSATT lead,eye;
	int a,dir,n,owner[FLYBY_SCENE_MAX_AIRCRAFT],version[FLYBY_SCENE_MAX_AIRCRAFT];
	real distance;

	n=(def->nAircraft<FLYBY_SCENE_MAX_AIRCRAFT ? def->nAircraft : FLYBY_SCENE_MAX_AIRCRAFT);
	for(a=0; a<n; a++)
	{
		if(FlyBySceneModel(&def->aircraft[a],&owner[a],&version[a])!=BI_TRUE)
		{
			return BI_FALSE;
		}
	}

	dir=rand()%0x10000;
	lead.p.x=-def->startDist*BiSin(dir);
	lead.p.y= def->startHeight+FlyBySceneLiftOf(def);
	lead.p.z= def->startDist*BiCos(dir);
	lead.a.h= dir+0x8000;
	lead.a.p= 0;
	lead.a.b= 0;

	distance=def->camMin+(real)(rand()%((int)(def->camMax-def->camMin)+1));
	dir=rand()%0x10000;
	eye.p.x=-distance*BiSin(dir);
	eye.p.y= altitude+(real)(rand()%50)-25.0F;
	eye.p.z= distance*BiCos(dir);
	eye.a.h= 0;
	eye.a.p= 0;
	eye.a.b= 0;

	CurrentTime=0.0F;
	ArClearSmokeInstance(&SmokeInst);
	ArClearSmokeInstance(&VaporInst);
	FlyByMoreSmokeInit();
	for(a=0; a<FLYBY_TEST_FOLLOWERS; a++)
	{
		ArClearSmokeInstance(&FlyByMoreSmokeInst[a]);
		ArClearSmokeInstance(&FlyByMoreVaporInst[a]);
	}

	FlyBySceneFlightBegin(sf,def,&lead);
	FlyBySceneN=sf->n;
	for(a=0; a<sf->n; a++)
	{
		FlyBySceneCopy(a,owner[a],version[a]);
		FlyBySmokePlanMake(&FlyBySmokePlans[a],owner[a],version[a],FlyBySettingsGet());
		FlyBySmokeClassPlan((a==0 ? &SmokeClass : &FlyByMoreSmokeClass[a-1]),(a==0 ? &VaporClass : &FlyByMoreVaporClass[a-1]),&FlyBySmokePlans[a]);
		FlyBySceneUseCopy(a);
		FlyBySceneSmokeOn[a][0]=0;
		FlyBySceneSmokeOn[a][1]=0;
	}

	PassedTime();
	while(QuitFlag==BI_OFF)
	{
		for(a=0; a<sf->n; a++)
		{
			FlyByScene[a].pos=sf->pos[a];
			FlyByScene[a].idle=sf->fl[a].idle;
			FlyBySceneSmoke(a,sf->smoke[a]);
		}
		FlyBySceneMain=sf->mainJet;
		FlyBySceneMainBefore=sf->mainBefore;
		FlyBySceneMainWeight=FlyByCameraEase(sf->frame-sf->mainSince);
		FlyByDrawScene(&eye);
		CurrentTime+=PassedTime();
		if(FlyBySceneFlightActive(sf)!=BI_TRUE)
		{
			break;
		}
		FlyBySceneFlightFrame(sf);
	}

	FlyBySceneN=1;
	FlyBySceneMain=0;
	FlyBySceneMainBefore=0;
	FlyBySceneMainWeight=1.0F;
	return BI_TRUE;
}

/* The scenes (10c): the built-in ones with the settings file's [Scene.KEY]
   sections applied (scenelayer.h). Made once, before the first pass. A
   scene can fly when every aircraft it names is loaded (FlyBySceneModel). */
static FLYBY_SCENELIST FlyBySceneList;
static FLYBY_SCENE_DEF FlyBySceneDef[FLYBY_SCENELAYER_MAX_SCENE];
static int FlyBySceneShown[FLYBY_SCENELAYER_MAX_SCENE];   /* the shown scenes that can fly */
static int FlyByNumSceneShown=0;
static int FlyBySceneCan[FLYBY_SCENELAYER_MAX_SCENE];     /* every scene that can fly, shown or hidden */
static int FlyByNumSceneCan=0;

static void FlyByMakeScenes(void)
{
	int i,a,owner,version;
	FlyByNumSceneShown=0;
	FlyByNumSceneCan=0;
	if(FlyBySettingsGet()->steppedManeuvers!=0)
	{
		return;   /* scenes need the flight model */
	}
	FlyBySceneLayerRead(&FlyBySceneList,FlyBySettingsGet(),NULL);
	for(i=0; i<FlyBySceneList.n; i++)
	{
		int can=1;
		FlyBySceneEditToDef(&FlyBySceneDef[i],&FlyBySceneList.scene[i]);
		for(a=0; a<FlyBySceneDef[i].nAircraft; a++)
		{
			if(FlyBySceneModel(&FlyBySceneDef[i].aircraft[a],&owner,&version)!=BI_TRUE)
			{
				can=0;
			}
		}
		if(can)
		{
			FlyBySceneCan[FlyByNumSceneCan++]=i;
			if(FlyBySceneDef[i].show)
			{
				FlyBySceneShown[FlyByNumSceneShown++]=i;
			}
		}
	}
}

/* The scene this pass flies, or NULL: a single aircraft.

   While any scene is shown, one pass in five is a scene (user, 2026-11-28;
   Settings gets a choice for this in 10e), each shown scene equally often.

   [Debug] Scenes=N in the settings file instead makes N percent of the
   passes scenes: the shown ones, or every scene if none is shown (testing).

   With no scene shown and no [Debug] Scenes, no rand() is taken here: the
   passes are exactly those of a build without scenes. */
#define FLYBY_SCENE_PERCENT 20

static const FLYBY_SCENE_DEF *FlyByPickScene(void)
{
	if(FlyByScenes>0)
	{
		if(FlyByNumSceneCan>0 && (rand()%100)<FlyByScenes)
		{
			return (FlyByNumSceneShown>0 ? &FlyBySceneDef[FlyBySceneShown[rand()%FlyByNumSceneShown]]
			                             : &FlyBySceneDef[FlyBySceneCan[rand()%FlyByNumSceneCan]]);
		}
		return NULL;
	}
	if(FlyByNumSceneShown>0 && (rand()%100)<FLYBY_SCENE_PERCENT)
	{
		return &FlyBySceneDef[FlyBySceneShown[rand()%FlyByNumSceneShown]];
	}
	return NULL;
}

/* End of the program (ScSvTerminate). */
static void FlyBySceneFree(void)
{
	int i;
	for(i=0; i<FLYBY_SCENE_MAX_AIRCRAFT; i++)
	{
		if(FlyByCopyOwner[i]>=0)
		{
			ArFreeSrf(&FlyByCopySrf[i]);
			FlyByCopyOwner[i]=-1;
		}
	}
}

/***************************************************************************/

void FlyByMain(void)
{
	int dir,i;
	BIPOSATT obj,eye;
	SHOWOBJ show;

	FlyBySmokeSetInit(&SmokeClass,&VaporClass,&SmokeInst,&VaporInst);
	for(i=0; i<FLYBY_SCENE_MAX_AIRCRAFT; i++)
	{
		FlyBySmokePlan1997(&FlyBySmokePlans[i]);   /* each pass makes its own (FlyByShow, FlyBySceneShow) */
	}

	if(nAir==0)
	{
		SkPrintf("No Aircraft is specified.");
		return;
	}

	FlyByMakeScenes();

	QuitFlag=BI_OFF;
	while(QuitFlag==BI_OFF)
	{
		real distance;
		const FLYBY_SCENE_DEF *scene=FlyByPickScene();

		if(scene!=NULL && FlyBySceneShow(scene)==BI_TRUE)
		{
			continue;   /* a scene of two or three aircraft instead of a single one (10b, 10c) */
		}

		distance=(real)(rand()%150+50);

		show.aircraft=FlyByPickModel();

		dir=rand()%0x10000;
		obj.p.x=-500.0F*BiSin(dir);
		obj.p.y= altitude;
		obj.p.z= 500.0F*BiCos(dir);
		obj.a.h= dir+0x8000;
		obj.a.p= 0;
		obj.a.b= 0;

		dir=rand()%0x10000;
		eye.p.x=-distance*BiSin(dir);
		eye.p.y= altitude+(real)(rand()%50)-25.0F;
		eye.p.z= distance*BiCos(dir);
		eye.a.b= 0;

		FlyByShow(&show,&obj,&eye);
	}
}

/* Which model flies next: every aircraft equally often, then one of its
   ticked versions. With one model per aircraft this is the same single
   rand() pick over air[] as before. */
int FlyByPickModel(void)
{
	int a=rand()%nFly;
	int k=(flyCount[a]>1 ? rand()%flyCount[a] : 0);
	return flyFirst[a]+k;
}

#define FLYBY_MAX_PICK_MANEUVERS 256

/* The maneuvers flown: the built-in table with the settings file's
   [Maneuver.KEY] sections applied (manlayer.h, 12f). Made once at start. */
static MTLIST FlyByManList;
static FLYBY_MANEUVER FlyByMan[MT_MAX_MANEUVER];
static int FlyByNumMan=0;

static void FlyByMakeManeuvers(void)
{
	int i;
	FlyByManeuverLayerRead(&FlyByManList,FlyBySettingsGet(),NULL);
	MtSetStepped(FlyBySettingsGet()->steppedManeuvers);   /* [Debug] SteppedManeuvers=1: Bucket 9 motion */
	for(i=0; i<FlyByManList.n; i++)
	{
		const MTMAN *m=&FlyByManList.man[i];
		FlyByMan[i].key=m->key;
		FlyByMan[i].name=m->name;
		FlyByMan[i].startHeight=m->startHeight;
		FlyByMan[i].nStep=m->nStep;
		FlyByMan[i].step=m->step;
		FlyByMan[i].show=m->show;
	}
	FlyByNumMan=FlyByManList.n;
}

void FlyByShow(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye)
{
	int i,n,acro,owner,list[FLYBY_MAX_PICK_MANEUVERS];

	CurrentTime=0.0F;
	ArClearSmokeInstance(&SmokeInst);
	ArClearSmokeInstance(&VaporInst);
	FlyBySmokePlanMake(&FlyBySmokePlans[0],airOwner[show->aircraft],airVersion[show->aircraft],FlyBySettingsGet());
	FlyBySmokeClassPlan(&SmokeClass,&VaporClass,&FlyBySmokePlans[0]);
	FlyBySceneBegin(show);

	/* One of the maneuvers this aircraft may fly, all equally likely:
	   shown (Show, 12f) and allowed for it (Configure aircraft:
	   NoManeuvers, 12d). With all
	   allowed this is the same rand()%FlyByNumManeuver pick as before (and
	   rand()%6 with the six 1997 maneuvers). None allowed: it flies
	   Straight. */
	if(FlyByNumMan==0)
	{
		FlyByMakeManeuvers();
	}
	owner=airOwner[show->aircraft];
	n=0;
	for(i=0; i<FlyByNumMan && n<FLYBY_MAX_PICK_MANEUVERS; i++)
	{
		if(FlyByMan[i].show && !FlyBySettingsManeuverOff(FlyBySettingsGet(),owner,FlyByMan[i].key))
		{
			list[n++]=i;   /* shown (12f) and allowed for this aircraft (12d) */
		}
	}
	if(n>0)
	{
		acro=list[rand()%n];
	}
	else
	{
		acro=0;
		for(i=0; i<FlyByNumMan; i++)
		{
			if(strcmp(FlyByMan[i].key,"STRAIGHT")==0)
			{
				acro=i;
				break;
			}
		}
	}
	FlyByManeuverFly(show,obj,eye,&FlyByMan[acro]);
}

/* Fly the steps of one maneuver. The fixed 1997 six: exactly what the
   original FlyByStraight ... FlyBy360 functions did, with the steps taken
   from the table instead of written out in code. Every other maneuver is
   flown by the built-in flight model (flown.c, Bucket 13). */
void FlyByManeuverFly(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,const FLYBY_MANEUVER *man)
{
	int i;
	obj->p.y=man->startHeight;   /* 120 m (altitude) unless the table says otherwise */
	if(MtIsFlown(man->key,man->step,man->nStep)==BI_TRUE)
	{
		/* Raised if its flown path would come too close to the ground (13e) */
		obj->p.y+=MtFlownLift(man->step,man->nStep,man->startHeight,NULL);
		PassedTime();
		FlyByFlownFly(show,obj,eye,man);
		return;
	}
	PassedTime();
	for(i=0; i<man->nStep; i++)
	{
		const FLYBY_STEP *step=&man->step[i];
		if(FlyByStepIsClassic(step)!=BI_TRUE)
		{
			FlyByStepFly(show,obj,eye,step);   /* new step types, own rates */
			continue;
		}
		switch(step->op)
		{
		case FLYBY_STEP_AHEAD:
			FlyByAhead(show,obj,eye,step->dist);
			break;
		case FLYBY_STEP_PITCH:
			FlyByPitch(show,obj,eye,step->angle,step->sgn);
			break;
		case FLYBY_STEP_BANK:
			FlyByBank(show,obj,eye,step->angle,step->sgn);
			break;
		case FLYBY_STEP_TURN:
			FlyByTurn(show,obj,eye,step->angle,step->sgn);
			break;
		}
	}
}

/***************************************************************************/

void FlyByAhead(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,real dist)
{
	real t,vel;
	while(QuitFlag==BI_OFF && dist>0)
	{
		DrawScreen(show,obj,eye);
		t=PassedTime();
		CurrentTime+=t;
		vel=t*100.0F;
		Proceed(obj,vel);
		dist-=vel;
	}
}

void FlyByPitch(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,long ctr,long sgn)
{
	real t,vel;
	ArBeginAppendSmokeNode(&SmokeInst);
	ArBeginAppendSmokeNode(&VaporInst);
	while(QuitFlag==BI_OFF && ctr>0)
	{
		DrawScreen(show,obj,eye);
		t=PassedTime();
		CurrentTime+=t;
		vel=t*100.0F;
		Proceed(obj,vel);
		BiPitchUp(&obj->a,&obj->a,sgn*(long)(t*8192.0F),0);
		ctr-=(long)(t*8192.0F);
		FlyBySmokeLay(&FlyBySmokePlans[0],&SmokeInst,0,obj,CurrentTime);
		FlyBySmokeLay(&FlyBySmokePlans[0],&VaporInst,1,obj,CurrentTime);
	}
	ArEndAppendSmokeNode(&SmokeInst);
	ArEndAppendSmokeNode(&VaporInst);
}

void FlyByBank(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,long ctr,long sgn)
{
	real t,vel;
	ArBeginAppendSmokeNode(&VaporInst);
	while(QuitFlag==BI_OFF && ctr>0)
	{
		DrawScreen(show,obj,eye);
		t=PassedTime();
		CurrentTime+=t;
		vel=t*100.0F;
		Proceed(obj,vel);
		obj->a.b+=sgn*(long)(t*32768.0F);
		ctr-=(long)(t*32768.0F);
		FlyBySmokeLay(&FlyBySmokePlans[0],&VaporInst,1,obj,CurrentTime);
	}
	ArEndAppendSmokeNode(&VaporInst);
}

void FlyByTurn(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,long ctr,long sgn)
{
	real t,vel;
	ArBeginAppendSmokeNode(&SmokeInst);
	ArBeginAppendSmokeNode(&VaporInst);
	while(QuitFlag==BI_OFF && ctr>0)
	{
		FlyBySmokeLay(&FlyBySmokePlans[0],&SmokeInst,0,obj,CurrentTime);
		FlyBySmokeLay(&FlyBySmokePlans[0],&VaporInst,1,obj,CurrentTime);
		DrawScreen(show,obj,eye);
		t=PassedTime();
		CurrentTime+=t;
		vel=t*100.0F;
		Proceed(obj,vel);
		obj->a.h+=sgn*(long)(t*8192.0F);
		ctr-=(long)(t*8192.0F);
	}
	ArEndAppendSmokeNode(&SmokeInst);
	ArEndAppendSmokeNode(&VaporInst);
}

/* Steps the 1997 code did not have (yaw, barrel roll, hammerhead, or a
   step with its own rate): the same loop shape as FlyByPitch / FlyByBank /
   FlyByTurn above, with the frame worked out by FlyByStepFrame (maneuver.c),
   which the Flight Path Viewer uses too. */
void FlyByStepFly(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,const FLYBY_STEP *step)
{
	real t;
	int smoke=FlyBySmokeOf(step);
	FLYBY_STEPSTATE st;

	if(smoke&FLYBY_SMOKE)
	{
		ArBeginAppendSmokeNode(&SmokeInst);
	}
	if(smoke&FLYBY_VAPOR)
	{
		ArBeginAppendSmokeNode(&VaporInst);
	}
	FlyByStepBegin(&st,step,obj);
	while(QuitFlag==BI_OFF && FlyByStepActive(&st,step)==BI_TRUE)
	{
		if(smoke&FLYBY_SMOKE_BEFORE)
		{
			FlyBySmokeLay(&FlyBySmokePlans[0],&SmokeInst,0,obj,CurrentTime);
			FlyBySmokeLay(&FlyBySmokePlans[0],&VaporInst,1,obj,CurrentTime);
		}
		FlyBySplitIdle=st.idle;
		DrawScreen(show,obj,eye);
		t=PassedTime();
		CurrentTime+=t;
		FlyByStepFrame(&st,step,obj,t);
		if((smoke&FLYBY_SMOKE_BEFORE)==0)
		{
			if(smoke&FLYBY_SMOKE)
			{
				FlyBySmokeLay(&FlyBySmokePlans[0],&SmokeInst,0,obj,CurrentTime);
			}
			if(smoke&FLYBY_VAPOR)
			{
				FlyBySmokeLay(&FlyBySmokePlans[0],&VaporInst,1,obj,CurrentTime);
			}
		}
	}
	FlyBySplitIdle=0;
	if(smoke&FLYBY_SMOKE)
	{
		ArEndAppendSmokeNode(&SmokeInst);
	}
	if(smoke&FLYBY_VAPOR)
	{
		ArEndAppendSmokeNode(&VaporInst);
	}
}

/* A maneuver flown by the built-in flight model (flown.c): the same loop
   shape as FlyByStepFly. Smoke follows the step being flown, with the
   same smoke per step type (FlyBySmokeOf); the idle engine of a
   split-throttle pirouette comes from the model. The Flight Path Viewer
   replays the same loop (pathcore.c). */
static FLYBY_FLOWN FlyByFlownState;

static void FlyByFlownSmokeBegin(int smoke)
{
	if(smoke&FLYBY_SMOKE)
	{
		ArBeginAppendSmokeNode(&SmokeInst);
	}
	if(smoke&FLYBY_VAPOR)
	{
		ArBeginAppendSmokeNode(&VaporInst);
	}
}

static void FlyByFlownSmokeEnd(int smoke)
{
	if(smoke&FLYBY_SMOKE)
	{
		ArEndAppendSmokeNode(&SmokeInst);
	}
	if(smoke&FLYBY_VAPOR)
	{
		ArEndAppendSmokeNode(&VaporInst);
	}
}

void FlyByFlownFly(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye,const FLYBY_MANEUVER *man)
{
	FLYBY_FLOWN *f=&FlyByFlownState;
	int n=0,cur=-1,smoke=0;
	real t;

	FlyByFlownBegin(f,man->step,man->nStep,obj);
	while(QuitFlag==BI_OFF && FlyByFlownActive(f) && n<FLYBY_FLOWN_MAX_FRAMES)
	{
		if(smoke&FLYBY_SMOKE_BEFORE)
		{
			FlyBySmokeLay(&FlyBySmokePlans[0],&SmokeInst,0,obj,CurrentTime);
			FlyBySmokeLay(&FlyBySmokePlans[0],&VaporInst,1,obj,CurrentTime);
		}
		FlyBySplitIdle=f->idle;
		DrawScreen(show,obj,eye);
		t=PassedTime();
		CurrentTime+=t;
		FlyByFlownFrame(f,obj,t);
		n++;
		if(f->cur!=cur)
		{
			FlyByFlownSmokeEnd(smoke);
			cur=f->cur;
			smoke=(cur>=0 && cur<man->nStep ? FlyBySmokeOf(&man->step[cur]) : 0);
			FlyByFlownSmokeBegin(smoke);
		}
		if((smoke&FLYBY_SMOKE_BEFORE)==0)
		{
			if(smoke&FLYBY_SMOKE)
			{
				FlyBySmokeLay(&FlyBySmokePlans[0],&SmokeInst,0,obj,CurrentTime);
			}
			if(smoke&FLYBY_VAPOR)
			{
				FlyBySmokeLay(&FlyBySmokePlans[0],&VaporInst,1,obj,CurrentTime);
			}
		}
	}
	FlyBySplitIdle=0;
	FlyByFlownSmokeEnd(smoke);
}

/* Timing matches the original 1997 build: every frame advances the flight
   by a fixed 0.1 s (frame-locked speed). How long a frame lasts is decided
   by FlyByWaitFrame() at the bottom of this file. The 2021 source used
   clock() (true real time) instead, which made the flight look like slow
   motion compared with the original. */
#define FLYBY_FIXED_TIMESTEP   0.1F

real PassedTime(void)
{
	return FLYBY_FIXED_TIMESTEP*TimeScale;
}

void DrawScreen(SHOWOBJ *show,BIPOSATT *obj,BIPOSATT *eye)
{
	/* The scene: aircraft 0 is the one the caller flies. */
	FlyBySceneFrame(show,obj);
	FlyByDrawScene(eye);
}

/* Draws the scene as it stands and waits for the frame's time to pass:
   every frame of every pass ends here. */
static void FlyByDrawScene(BIPOSATT *eye)
{
	BIPROJ prj;
	BIVECTOR light;
	long x;
	int i;
	BIPOINT p1,p2,at[FLYBY_SCENE_MAX_AIRCRAFT];

	BiUpdateDevice();
	if(BiFatal()!=BI_OFF)
	{
		/* Windows is closing the screensaver: finish this frame and stop. */
		QuitFlag=BI_ON;
	}

	/* The camera layer (camera.h): the lens, then where the eye looks. One
	   aircraft: exactly at it, as in 1997. */
	BiGetStdProjection(&prj);
	FlyByCameraProjection(&FlyByCam,&prj);
	BiSetProjection(&prj);

	for(i=0; i<FlyBySceneN; i++)
	{
		at[i]=FlyByScene[i].pos.p;
	}
	FlyByCameraAimEased(&FlyByCam,eye,&prj,FlyBySceneN,at,FlyBySceneMain,FlyBySceneMainBefore,FlyBySceneMainWeight);

	light=eye->p;
	light.y+=1000.0F;
	BiSetLightPosition(&light);

	BiClearScreen();
	BiStartBuffer(eye);

	if(nFld>0)
	{
		BICOLOR grd,sky;
		BiGetFieldGroundSky(&grd,&sky,&fld[0]);
		/* The original 1997 build does not fill sky/ground: black background
		   with the blue grid. (2021 source called BiDrawGroundSky here.) */
		BiOvwField(&fld[0],&BiOrgPA);
	}

	for(x=-20000; x<=20000; x+=1000)
	{
		BiSetPoint(&p1,x,0,-20000);
		BiSetPoint(&p2,x,0, 20000);
		BiOvwLine(&p1,&p2,&BiBlue);

		BiSetPoint(&p1,-20000,0,x);
		BiSetPoint(&p2, 20000,0,x);
		BiOvwLine(&p1,&p2,&BiBlue);
	}

	if(nFld>0)
	{
		BiInsField(&fld[0],&BiOrgPA);
	}

	/* The draw list: every aircraft of the scene, then every aircraft's smoke. */
	for(i=0; i<FlyBySceneN; i++)
	{
		FLYBY_SCENE_AIRCRAFT *a=&FlyByScene[i];
		if(GlowFlicker==BI_ON)
		{
			FlyByGlowApply(a->glow,a->srf,FlyByGlowPhaseOf(a->glow));
		}
		FlyByGlowSplit(a->glow,a->srf,a->idle);   /* no change unless split */
		BiInsSrfModel(a->srf,&a->pos);
		if(FlyByDrawAircraftHook!=NULL)
		{
			FlyByDrawAircraftHook(i,&a->pos);   /* parts drawn with one aircraft (Bucket 11) */
		}
	}
	for(i=0; i<FlyBySceneN; i++)
	{
		FLYBY_SCENE_AIRCRAFT *a=&FlyByScene[i];
		FlyBySmokeDraw(a->plan,a->smokeClass,a->smoke,a->vaporClass,a->vapor,CurrentTime,eye);
	}

	BiFlushBuffer();
	BiSwapBuffers();

	{
		static int firstFrame=1;
		if(firstFrame!=0)
		{
			firstFrame=0;
			FlyByTimingMark(FLYBY_TIMING_FIRST_FRAME);   /* writes timing.txt if TimingLog=1 */
		}
	}

	FlyByWaitFrame();
}

void Proceed(BIPOSATT *obj,real dist)
{
	BIVECTOR vec;
	BiSetPoint(&vec,0,0,dist);
	BiRotLtoG(&vec,&vec,&obj->a);
	BiAddPoint(&obj->p,&obj->p,&vec);
}

////////////////////////////////////////////////////////////

#include <windows.h>
#include <mmsystem.h>

/* Frame pacing (choice in Settings: "Steady frame timing").
   Classic = the 1997 code: Sleep(32) after each frame. Windows' timer normally
   ticks every 15.6 ms, so the sleep ends on the third tick and a frame lasts
   46.9 ms (about 21 frames a second), give or take the timer's wobble.
   Steady = every frame lasts exactly FLYBY_STEADY_FRAME_USEC, using a 1 ms
   timer and the performance counter. 46875 us = three 15.625 ms ticks, the
   same flying speed as Classic. (Each frame advances the flight 0.1 s, so the
   frame rate is the flying speed: 33333 us felt far too fast.) */
#define FLYBY_FRAME_SLEEP_MSEC  32
#define FLYBY_STEADY_FRAME_USEC 46875

static int FlyBySteadyTiming=0;
static LARGE_INTEGER FlyByQpcFreq,FlyByNextFrame;

void FlyByBeginTiming(int steady)
{
	FlyBySteadyTiming=0;
	if(steady!=0 && QueryPerformanceFrequency(&FlyByQpcFreq) && FlyByQpcFreq.QuadPart>0)
	{
		FlyBySteadyTiming=1;
		timeBeginPeriod(1);
		QueryPerformanceCounter(&FlyByNextFrame);
	}
}

void FlyByEndTiming(void)
{
	if(FlyBySteadyTiming!=0)
	{
		timeEndPeriod(1);
		FlyBySteadyTiming=0;
	}
}

void FlyByWaitFrame(void)
{
	LARGE_INTEGER now;
	LONGLONG period,remain,msec;

	if(FlyBySteadyTiming==0)
	{
		Sleep(FLYBY_FRAME_SLEEP_MSEC);
		return;
	}

	period=FlyByQpcFreq.QuadPart*FLYBY_STEADY_FRAME_USEC/1000000;
	FlyByNextFrame.QuadPart+=period;
	QueryPerformanceCounter(&now);
	remain=FlyByNextFrame.QuadPart-now.QuadPart;
	if(remain<-period)
	{
		/* Far behind (PC was busy): start counting again instead of rushing. */
		FlyByNextFrame=now;
		return;
	}
	while(remain>0)
	{
		msec=remain*1000/FlyByQpcFreq.QuadPart;
		Sleep(msec>=2 ? (DWORD)(msec-1) : 0);
		QueryPerformanceCounter(&now);
		remain=FlyByNextFrame.QuadPart-now.QuadPart;
	}
}

void GetSizeLimit(int *sizeLimitX,int *sizeLimitY)
{
	*sizeLimitX=4096;
	*sizeLimitY=4096;
}
/* ScreenSaverConfigureDialog and RegisterDialogClasses: see config.c */
