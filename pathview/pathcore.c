/* FLYBY2 flight-path viewer: simulation, camera and drawing.
   Platform-independent part (Blue Impulse and Aurora calls only). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <impulse.h>

#include "maneuver.h"
#include "pathcore.h"
#include "mantable.h"
#include "flown.h"
#include "scenelayer.h"
#include <bistr.h>

#define PV_MIN_DIST       5.0
#define PV_MAX_DIST  200000.0
#define PV_ZOOM_STEP      0.85
#define PV_ORBIT_SPEED    64
#define PV_PITCH_LIMIT    0x4000
#define PV_ORTHO_EYE_DIST 30000.0

/***************************************************************************/

static long PvWrap(long a)
{
	a&=0xffff;
	if(a>=0x8000)
	{
		a-=0x10000;
	}
	return a;
}

static double PvDeg(long a)
{
	double d=(double)a*360.0/65536.0;
	return (d>-0.05 && d<0.05 ? 0.0 : d);   /* no "-0.0" in the text */
}

static void PvColor(BICOLOR *c,int r,int g,int b)
{
	BiSetColorRGB(c,r,g,b);
}

/***************************************************************************/

void PvStartPosition(BIPOSATT *start,long dir,real height)
{
	/* flyby2_s.c FlyByMain, then FlyByManeuverFly sets the height */
	start->p.x=-PV_START_DIST*BiSin(dir);
	start->p.y= height;
	start->p.z= PV_START_DIST*BiCos(dir);
	start->a.h= dir+0x8000;
	start->a.p= 0;
	start->a.b= 0;
}

void PvScreensaverEyePoint(BIPOINT *p,PVEYE *eye)
{
	/* flyby2_s.c FlyByMain */
	p->x=-eye->dist*BiSin(eye->dir);
	p->y= PV_ALTITUDE+eye->dy;
	p->z= eye->dist*BiCos(eye->dir);
}

static int PvAddSample(PVPATH *path,BIPOSATT *pos,int step,int op)
{
	if(path->n>=path->cap)
	{
		int cap=(path->cap==0 ? 1024 : path->cap*2);
		PVSAMPLE *neo=(PVSAMPLE *)realloc(path->s,sizeof(PVSAMPLE)*cap);
		if(neo==NULL)
		{
			return BI_ERR;
		}
		path->s=neo;
		path->cap=cap;
	}
	path->s[path->n].pos=*pos;
	path->s[path->n].step=step;
	path->s[path->n].op=op;
	path->n++;
	return BI_OK;
}

static FLYBY_FLOWN PvFlown;

int PvSimulate(PVPATH *path,const FLYBY_STEP *step,int nStep,BIPOSATT *start,int flown)
{
	int i;
	BIPOSATT obj;
	FLYBY_STEPSTATE st;

	path->n=0;
	path->truncated=BI_FALSE;
	obj=*start;
	if(PvAddSample(path,&obj,-1,-1)!=BI_OK)
	{
		return BI_ERR;
	}

	if(flown==BI_TRUE)
	{
		/* As FlyByFlownFly in flyby2_s.c */
		int n=0;
		FlyByFlownBegin(&PvFlown,step,nStep,&obj);
		while(FlyByFlownActive(&PvFlown) && n<FLYBY_FLOWN_MAX_FRAMES)
		{
			if(path->n>PV_MAX_FRAMES)
			{
				path->truncated=BI_TRUE;
				break;
			}
			FlyByFlownFrame(&PvFlown,&obj,FLYBY_FRAME_TIME);
			n++;
			if(PvAddSample(path,&obj,PvFlown.cur,(PvFlown.cur>=0 ? step[PvFlown.cur].op : -1))!=BI_OK)
			{
				return BI_ERR;
			}
		}
		nStep=0;   /* skip the step loop below */
	}

	for(i=0; i<nStep; i++)
	{
		FlyByStepBegin(&st,&step[i],&obj);
		while(FlyByStepActive(&st,&step[i])==BI_TRUE)
		{
			if(path->n>PV_MAX_FRAMES)
			{
				path->truncated=BI_TRUE;
				i=nStep;
				break;
			}
			FlyByStepFrame(&st,&step[i],&obj,FLYBY_FRAME_TIME);
			if(PvAddSample(path,&obj,i,step[i].op)!=BI_OK)
			{
				return BI_ERR;
			}
		}
	}

	path->min=path->s[0].pos.p;
	path->max=path->s[0].pos.p;
	for(i=1; i<path->n; i++)
	{
		BIPOINT *p=&path->s[i].pos.p;
		path->min.x=BiSmaller(path->min.x,p->x);
		path->min.y=BiSmaller(path->min.y,p->y);
		path->min.z=BiSmaller(path->min.z,p->z);
		path->max.x=BiLarger(path->max.x,p->x);
		path->max.y=BiLarger(path->max.y,p->y);
		path->max.z=BiLarger(path->max.z,p->z);
	}
	return BI_OK;
}

void PvFreePath(PVPATH *path)
{
	free(path->s);
	path->s=NULL;
	path->n=0;
	path->cap=0;
}

/***************************************************************************/

int PvInitialize(PVSTATE *pv,char **fieldData)
{
	memset(pv,0,sizeof(*pv));

	pv->fldLoaded=(ArLoadFldFromString(&pv->fld,fieldData)==BI_OK ? BI_TRUE : BI_FALSE);

	/* Smoke set up exactly as flyby2_s.c FlyByMain (smoke.c), the plans
	   made for the aircraft shown by PvBuildSmoke. */
	FlyBySmokeSetInit(&pv->smokeClass,&pv->vaporClass,&pv->smokeInst,&pv->vaporInst);
	{
		/* A scene's second and third aircraft: their own sets with grayer
		   ribbons, as flyby2_s.c FlyByMoreSmokeInit. */
		static const unsigned gray[PV_MAX_AIRCRAFT-1][3]={{184,188,204},{136,140,160}};
		int i;
		for(i=0; i<PV_MAX_AIRCRAFT-1; i++)
		{
			BICOLOR col;
			FlyBySmokeSetInit(&pv->moreSmokeClass[i],&pv->moreVaporClass[i],&pv->moreSmokeInst[i],&pv->moreVaporInst[i]);
			BiSetColorRGB(&col,gray[i][0],gray[i][1],gray[i][2]);
			ArSetSmokeColor(&pv->moreSmokeClass[i],ARS_RIBBONSMOKE,&col,&col,1.0F);
		}
		for(i=0; i<PV_MAX_AIRCRAFT; i++)
		{
			FlyBySmokePlan1997(&pv->smokePlan[i]);
		}
	}
	pv->nAir=1;
	pv->lens=FLYBY_LENS_WIDE_VIEW;
	pv->smokeFrame=-1;
	pv->selStep=-1;
	pv->startHeight=FLYBY_DEFAULT_START_HEIGHT;

	pv->scale=6.0;
	pv->showBuildings=BI_ON;
	pv->showFineGrid=BI_OFF;
	pv->showHeightLines=BI_ON;
	pv->showSmoke=BI_OFF;
	pv->showCamera=BI_ON;
	pv->ghostEvery=20;
	pv->help=BI_ON;
	pv->speed=1.0;

	pv->startDir=0x1555;   /* 30 deg */
	pv->eye.dir=0x4e39;    /* 110 deg */
	pv->eye.dist=120.0;
	pv->eye.dy=5.0;

	pv->cam.mode=PV_CAM_ORBIT;
	pv->cam.ortho=BI_OFF;
	return BI_OK;
}

static void PvScaleSrf(BISRF *srf,real k)
{
	int i;
	for(i=0; i<srf->nv; i++)
	{
		BiMulPoint(&srf->v[i].p,&srf->v[i].p,k);
	}
	for(i=0; i<srf->np; i++)
	{
		BiMulPoint(&srf->p[i].center,&srf->p[i].center,k);
	}
	for(i=0; i<8; i++)
	{
		BiMulPoint(&srf->bbox[i],&srf->bbox[i],k);
	}
}

int PvSetModel(PVSTATE *pv,const char * const *lst,real scale)
{
	BISRF a,b;
	if(ArLoadSrfFromString(&a,(char **)lst)!=BI_OK)
	{
		return BI_ERR;
	}
	if(ArLoadSrfFromString(&b,(char **)lst)!=BI_OK)
	{
		ArFreeSrf(&a);
		return BI_ERR;
	}
	PvScaleSrf(&b,scale);
	if(pv->mdlLoaded==BI_TRUE)
	{
		ArFreeSrf(&pv->mdl);
		ArFreeSrf(&pv->mdlBig);
	}
	pv->mdl=a;
	pv->mdlBig=b;
	pv->mdlLoaded=BI_TRUE;
	pv->scale=scale;
	return BI_OK;
}

void PvSetSmokeSettings(PVSTATE *pv,const FLYBY_SETTINGS *set)
{
	pv->smokeSet=set;
	pv->smokeFrame=-1;
}

PVPATH *PvPathOf(PVSTATE *pv,int a)
{
	return ((a<=0 || a>=PV_MAX_AIRCRAFT) ? &pv->path : &pv->more[a-1]);
}

/* The model drawn for aircraft a (big: the enlarged copy), or NULL. */
static BISRF *PvModelOf(PVSTATE *pv,int a,int big)
{
	if(pv->scene!=NULL && a>=0 && a<PV_MAX_AIRCRAFT && pv->scMdlLoaded[a]==BI_TRUE)
	{
		return (big ? &pv->scMdlBig[a] : &pv->scMdl[a]);
	}
	if(pv->mdlLoaded==BI_TRUE)
	{
		return (big ? &pv->mdlBig : &pv->mdl);
	}
	return NULL;
}

void PvSetScene(PVSTATE *pv,const FLYBY_SCENE_DEF *def)
{
	int a;
	pv->scene=def;
	pv->nAir=1;
	pv->frame=0;
	pv->selStep=-1;
	pv->selAircraft=0;
	pv->smokeFrame=-1;
	for(a=0; a<PV_MAX_AIRCRAFT-1; a++)
	{
		pv->more[a].n=0;
	}
	if(def!=NULL)
	{
		pv->nAir=(def->nAircraft<PV_MAX_AIRCRAFT ? def->nAircraft : PV_MAX_AIRCRAFT);
		pv->step=NULL;
		pv->nStep=0;
		pv->maneuverName=def->name;
		pv->maneuverKey=def->key;
		pv->startHeight=def->startHeight;
		if(pv->eye.dist<def->camMin || pv->eye.dist>def->camMax)
		{
			pv->eye.dist=(def->camMin+def->camMax)/2.0F;   /* the scene's own camera distance */
		}
	}
}

int PvSetSceneModel(PVSTATE *pv,int a,const char * const *lst,const char *name,int missing)
{
	BISRF m,big;
	if(a<0 || a>=PV_MAX_AIRCRAFT)
	{
		return BI_ERR;
	}
	pv->scName[a]=name;
	pv->scMissing[a]=missing;
	if(pv->scMdlLoaded[a]==BI_TRUE && pv->scMdlFrom[a]==lst && pv->scMdlScale[a]==pv->scale)
	{
		return BI_OK;   /* the same model at the same size: it is there already */
	}
	if(ArLoadSrfFromString(&m,(char **)lst)!=BI_OK)
	{
		return BI_ERR;
	}
	if(ArLoadSrfFromString(&big,(char **)lst)!=BI_OK)
	{
		ArFreeSrf(&m);
		return BI_ERR;
	}
	PvScaleSrf(&big,pv->scale);
	if(pv->scMdlLoaded[a]==BI_TRUE)
	{
		ArFreeSrf(&pv->scMdl[a]);
		ArFreeSrf(&pv->scMdlBig[a]);
	}
	pv->scMdl[a]=m;
	pv->scMdlBig[a]=big;
	pv->scMdlLoaded[a]=BI_TRUE;
	pv->scMdlFrom[a]=lst;
	pv->scMdlScale[a]=pv->scale;
	return BI_OK;
}

void PvSceneModels(PVSTATE *pv,const FLYBY_SETTINGS *set)
{
	const FLYBY_SCENE_DEF *def=pv->scene;
	int a,i;
	if(def==NULL)
	{
		return;
	}
	for(a=0; a<pv->nAir; a++)
	{
		const FLYBY_SCENE_PART *part=&def->aircraft[a];
		int idx=-1,version=part->version,missing=PV_AIRCRAFT_OK;
		for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
		{
			if(part->aircraft!=NULL && strcmp(FlyByAircraft[i].key,part->aircraft)==0)
			{
				idx=i;
				break;
			}
		}
		if(idx<0)
		{
			idx=((pv->aircraft>=0 && pv->aircraft<FlyByNumAircraft) ? pv->aircraft : 0);
			version=0;
			missing=PV_AIRCRAFT_NOT_LINEUP;
		}
		else if(set!=NULL && set->aircraft[idx]==0)
		{
			missing=PV_AIRCRAFT_NOT_TICKED;
		}
		if(version<0 || version>=FLYBY_MODELS_PER_AIRCRAFT || FlyByAircraft[idx].model[version]==NULL)
		{
			version=0;
		}
		pv->scOwner[a]=idx;
		pv->scVersion[a]=version;
		PvSetSceneModel(pv,a,FlyByAircraft[idx].model[version],FlyByAircraft[idx].name,missing);
	}
}

void PvShowScene(PVSTATE *pv,const FLYBY_SCENE_DEF *def,const FLYBY_SETTINGS *set)
{
	PvSetScene(pv,def);
	if(def!=NULL)
	{
		PvSceneModels(pv,set);
		PvRebuild(pv);
	}
}

void PvSceneEdited(PVSTATE *pv,const FLYBY_SETTINGS *set)
{
	const FLYBY_SCENE_DEF *def=pv->scene;
	int frame=pv->frame,sel=pv->selStep;
	if(def==NULL)
	{
		return;
	}
	PvSetScene(pv,def);      /* how many aircraft, its name, its camera distance */
	PvSceneModels(pv,set);
	pv->frame=frame;
	pv->selStep=sel;
	PvRebuild(pv);           /* keeps the frame inside the new flight */
}

/***************************************************************************/
/* A scene: flight, figures and warnings. */

static FLYBY_SCENE_FLIGHT PvSceneFlight;   /* big: not on the stack */

static int PvSceneFrameRoom(PVSTATE *pv,int n)
{
	if(n>pv->sfCap)
	{
		int cap=(pv->sfCap==0 ? 1024 : pv->sfCap);
		PVSCENEFRAME *neo;
		while(cap<n)
		{
			cap*=2;
		}
		neo=(PVSCENEFRAME *)realloc(pv->sf,sizeof(PVSCENEFRAME)*(size_t)cap);
		if(neo==NULL)
		{
			return BI_ERR;
		}
		pv->sf=neo;
		pv->sfCap=cap;
	}
	return BI_OK;
}

/* One moment of the scene flight into every track. */
static int PvSceneSample(PVSTATE *pv,const FLYBY_SCENE_FLIGHT *sf,int start)
{
	const FLYBY_SCENE_DEF *def=pv->scene;
	int a,n=pv->path.n;
	PVSCENEFRAME *f;
	if(PvSceneFrameRoom(pv,n+1)!=BI_OK)
	{
		return BI_ERR;
	}
	f=&pv->sf[n];
	memset(f,0,sizeof(*f));
	f->mainJet=(signed char)sf->mainJet;
	f->mainBefore=(signed char)sf->mainBefore;
	f->since=sf->frame-sf->mainSince;
	for(a=0; a<pv->nAir; a++)
	{
		BIPOSATT pos=sf->pos[a];
		int step=-1,op=-1;
		if(start!=BI_TRUE)
		{
			step=FlyBySceneFlightStep(sf,a);
			op=FLYBY_STEP_AHEAD;
			switch(sf->mode[a])
			{
			case FLYBY_SCENE_MODE_FOLLOW:
				op=PV_OP_FOLLOW;
				break;
			case FLYBY_SCENE_MODE_FORM:
				op=PV_OP_FORM;
				break;
			case FLYBY_SCENE_MODE_LEVEL:
				op=PV_OP_LEVEL;
				break;
			default:
				if(step>=0 && step<def->aircraft[a].nStep && def->aircraft[a].step[step].kind==FLYBY_SCENE_NATIVE)
				{
					op=def->aircraft[a].step[step].step.op;
				}
				break;
			}
			f->done[a]=(unsigned char)(sf->fl[a].cur>=sf->nReal[a] ? 1 : 0);
		}
		f->mode[a]=(unsigned char)sf->mode[a];
		f->smoke[a]=(unsigned char)(sf->smoke[a]&(FLYBY_SMOKE|FLYBY_VAPOR));
		if(PvAddSample(PvPathOf(pv,a),&pos,step,op)!=BI_OK)
		{
			return BI_ERR;
		}
	}
	return BI_OK;
}

static real PvRange(PVSTATE *pv,int a,int b,int frame)
{
	BIPOINT d;
	BiSubPoint(&d,&PvPathOf(pv,a)->s[frame].pos.p,&PvPathOf(pv,b)->s[frame].pos.p);
	return BiLengthPoint3(&d);
}

/* BI_TRUE if the point is on the screen of that projection, seen from eye. */
static int PvInView(const BIPOSATT *eye,const BIPROJ *screen,const BIPOINT *p)
{
	BIPOINT v;
	BIANGLE a=eye->a;
	real tx=((real)screen->lx/2.0F)/screen->magx,ty=((real)screen->ly/2.0F)/screen->magy;
	BiSubPoint(&v,p,&eye->p);
	BiRotGtoL(&v,&v,&a);
	if(v.z<=screen->nearz)
	{
		return BI_FALSE;
	}
	return ((fabs((double)v.x)<=(double)(tx*v.z) && fabs((double)v.y)<=(double)(ty*v.z)) ? BI_TRUE : BI_FALSE);
}

/* rand() as the screensaver has it on Windows (15 bits), with a seed of its own. */
static unsigned long PvRandSeed=1;
static int PvRand(void)
{
	PvRandSeed=(PvRandSeed*214013UL+2531011UL)&0xffffffffUL;
	return (int)((PvRandSeed>>16)&0x7fff);
}

/* The eye of the screensaver camera for one frame of the scene, from the
   point eye->p (flyby2_s.c FlyByDrawScene). */
static void PvSceneAim(PVSTATE *pv,const FLYBY_CAMERA *cam,const BIPROJ *screen,BIPOSATT *eye,int frame)
{
	BIPOINT at[PV_MAX_AIRCRAFT];
	const PVSCENEFRAME *f=&pv->sf[frame];
	int a;
	for(a=0; a<pv->nAir; a++)
	{
		at[a]=PvPathOf(pv,a)->s[frame].pos.p;
	}
	eye->a.h=0;
	eye->a.p=0;
	eye->a.b=0;
	FlyByCameraAimEased(cam,eye,screen,pv->nAir,at,f->mainJet,f->mainBefore,FlyByCameraEase(f->since));
}

/* How often everyone is in view: over random camera spots placed as
   FlyBySceneShow places the eye, and from the spot shown. */
static void PvSceneFraming(PVSTATE *pv)
{
	static long hist[512];   /* aircraft-frames by distance from the eye, 10 m apiece */
	const FLYBY_SCENE_DEF *def=pv->scene;
	PVSCENESTAT *st=&pv->stat;
	FLYBY_CAMERA cam;
	BIPROJ screen;
	int spot,f,a,n=pv->path.n,every=(pv->path.n+PV_FRAMING_FRAMES-1)/PV_FRAMING_FRAMES;
	long all=0,mainIn=0,total=0,allHere=0,mainHere=0,totalHere=0,nHist=0,sum;

	PvScreenProjection(pv,&screen);
	FlyByCameraInit(&cam,pv->lens);
	st->screenW=screen.lx;
	st->screenH=screen.ly;
	memset(hist,0,sizeof(hist));
	if(every<1)
	{
		every=1;
	}
	PvRandSeed=1;
	for(spot=-1; spot<PV_FRAMING_SPOTS; spot++)
	{
		BIPOSATT eye;
		if(spot<0)
		{
			PvScreensaverEyePoint(&eye.p,&pv->eye);
		}
		else
		{
			/* The start direction and the camera's direction are both
			   rand()%0x10000 in the screensaver: what counts is one seen
			   from the other. */
			long lead=PvRand()%0x10000;
			real distance=def->camMin+(real)(PvRand()%((int)(def->camMax-def->camMin)+1));
			long dir=pv->startDir+(PvRand()%0x10000)-lead;
			real dy=(real)(PvRand()%50)-25.0F;
			eye.p.x=-distance*BiSin(dir);
			eye.p.y= PV_ALTITUDE+dy;
			eye.p.z= distance*BiCos(dir);
		}
		for(f=0; f<n; f+=every)
		{
			int in=0;
			PvSceneAim(pv,&cam,&screen,&eye,f);
			for(a=0; a<pv->nAir; a++)
			{
				const BIPOINT *p=&PvPathOf(pv,a)->s[f].pos.p;
				if(PvInView(&eye,&screen,p)==BI_TRUE)
				{
					in++;
					if(a==pv->sf[f].mainJet)
					{
						if(spot<0) mainHere++; else mainIn++;
					}
				}
				if(spot>=0)
				{
					BIPOINT d;
					long bin;
					BiSubPoint(&d,p,&eye.p);
					bin=(long)(BiLengthPoint3(&d)/10.0F);
					hist[bin<511 ? bin : 511]++;
					nHist++;
				}
			}
			if(spot<0)
			{
				totalHere++;
				allHere+=(in==pv->nAir ? 1 : 0);
			}
			else
			{
				total++;
				all+=(in==pv->nAir ? 1 : 0);
			}
		}
	}
	st->allInView=(total>0 ? (int)((all*100+total/2)/total) : 0);
	st->mainInView=(total>0 ? (int)((mainIn*100+total/2)/total) : 0);
	st->allHere=(totalHere>0 ? (int)((allHere*100+totalHere/2)/totalHere) : 0);
	st->mainHere=(totalHere>0 ? (int)((mainHere*100+totalHere/2)/totalHere) : 0);

	/* The far end: 9 of 10 aircraft-frames are nearer than this. */
	st->farPixels=0.0F;
	sum=0;
	for(f=0; f<512 && nHist>0; f++)
	{
		sum+=hist[f];
		if(sum*10>=nHist*9)
		{
			st->farPixels=PV_REFERENCE_JET*screen.magx/((real)(f+1)*10.0F);
			break;
		}
	}
}

static void PvSceneFigures(PVSTATE *pv)
{
	static real best[PV_MAX_AIRCRAFT][FLYBY_SCENE_MAX_STEPS];
	const FLYBY_SCENE_DEF *def=pv->scene;
	PVSCENESTAT *st=&pv->stat;
	int a,b,f,k,n=pv->path.n;

	st->closest=-1.0F;
	st->closestFrame=0;
	st->closestA=0;
	st->closestB=1;
	st->nFar=0;
	st->lowest=pv->path.s[0].pos.p.y;
	st->highest=st->lowest;
	for(a=0; a<PV_MAX_AIRCRAFT; a++)
	{
		for(k=0; k<FLYBY_SCENE_MAX_STEPS; k++)
		{
			best[a][k]=-1.0F;
		}
	}
	for(f=0; f<n; f++)
	{
		for(a=0; a<pv->nAir; a++)
		{
			const PVSAMPLE *s=&PvPathOf(pv,a)->s[f];
			st->lowest=BiSmaller(st->lowest,s->pos.p.y);
			st->highest=BiLarger(st->highest,s->pos.p.y);
			for(b=a+1; b<pv->nAir; b++)
			{
				real r=PvRange(pv,a,b,f);
				if(st->closest<0.0F || r<st->closest)
				{
					st->closest=r;
					st->closestFrame=f;
					st->closestA=a;
					st->closestB=b;
				}
			}
			/* A FOLLOW or FORM step being flown: how near its aircraft it gets */
			if((s->op==PV_OP_FOLLOW || s->op==PV_OP_FORM) && s->step>=0 && s->step<def->aircraft[a].nStep && s->step<FLYBY_SCENE_MAX_STEPS)
			{
				int t=def->aircraft[a].step[s->step].target;
				if(t>=0 && t<pv->nAir && t!=a)
				{
					real r=PvRange(pv,a,t,f);
					if(best[a][s->step]<0.0F || r<best[a][s->step])
					{
						best[a][s->step]=r;
					}
				}
			}
		}
	}
	for(a=0; a<pv->nAir; a++)
	{
		for(k=0; k<def->aircraft[a].nStep && k<FLYBY_SCENE_MAX_STEPS; k++)
		{
			const FLYBY_SCENE_STEP *step=&def->aircraft[a].step[k];
			real wanted;
			if(best[a][k]<0.0F)
			{
				continue;
			}
			wanted=(step->kind==FLYBY_SCENE_FORM ? (real)sqrt((double)(step->a*step->a+step->b*step->b+step->c*step->c))
			                                     : (real)sqrt((double)(step->a*step->a+step->b*step->b)));
			if(best[a][k]>2.0F*wanted+50.0F && st->nFar<PV_MAX_FAR)
			{
				st->lost[st->nFar].aircraft=a;
				st->lost[st->nFar].step=k;
				st->lost[st->nFar].target=step->target;
				st->lost[st->nFar].form=(step->kind==FLYBY_SCENE_FORM);
				st->lost[st->nFar].wanted=wanted;
				st->lost[st->nFar].best=best[a][k];
				st->nFar++;
			}
		}
	}
	PvSceneFraming(pv);
}

static void PvRebuildScene(PVSTATE *pv)
{
	const FLYBY_SCENE_DEF *def=pv->scene;
	FLYBY_SCENE_FLIGHT *sf=&PvSceneFlight;
	BIPOSATT lead;
	int a,i;

	pv->flown=BI_TRUE;
	pv->lift=FlyBySceneLift(def,NULL);   /* as the screensaver (FlyBySceneShow) */
	lead.p.x=-def->startDist*BiSin(pv->startDir);
	lead.p.y= def->startHeight+pv->lift;
	lead.p.z= def->startDist*BiCos(pv->startDir);
	lead.a.h= pv->startDir+0x8000;
	lead.a.p= 0;
	lead.a.b= 0;

	FlyBySceneFlightBegin(sf,def,&lead);
	pv->nAir=sf->n;
	for(a=0; a<PV_MAX_AIRCRAFT; a++)
	{
		PvPathOf(pv,a)->n=0;
		PvPathOf(pv,a)->truncated=BI_FALSE;
	}
	if(PvSceneSample(pv,sf,BI_TRUE)==BI_OK)
	{
		while(FlyBySceneFlightActive(sf)==BI_TRUE)
		{
			FlyBySceneFlightFrame(sf);
			if(PvSceneSample(pv,sf,BI_FALSE)!=BI_OK)
			{
				break;
			}
		}
	}
	pv->stat.endsByItself=(sf->frame+1>=FLYBY_SCENE_MAX_FRAMES ? BI_FALSE : BI_TRUE);

	/* Every track's own box; the first track's box then takes in all of
	   them (PvCameraFit shows the whole scene). */
	for(a=0; a<pv->nAir; a++)
	{
		PVPATH *path=PvPathOf(pv,a);
		path->min=path->s[0].pos.p;
		path->max=path->s[0].pos.p;
		for(i=1; i<path->n; i++)
		{
			BIPOINT *p=&path->s[i].pos.p;
			path->min.x=BiSmaller(path->min.x,p->x);
			path->min.y=BiSmaller(path->min.y,p->y);
			path->min.z=BiSmaller(path->min.z,p->z);
			path->max.x=BiLarger(path->max.x,p->x);
			path->max.y=BiLarger(path->max.y,p->y);
			path->max.z=BiLarger(path->max.z,p->z);
		}
	}
	for(a=1; a<pv->nAir; a++)
	{
		PVPATH *path=PvPathOf(pv,a);
		pv->path.min.x=BiSmaller(pv->path.min.x,path->min.x);
		pv->path.min.y=BiSmaller(pv->path.min.y,path->min.y);
		pv->path.min.z=BiSmaller(pv->path.min.z,path->min.z);
		pv->path.max.x=BiLarger(pv->path.max.x,path->max.x);
		pv->path.max.y=BiLarger(pv->path.max.y,path->max.y);
		pv->path.max.z=BiLarger(pv->path.max.z,path->max.z);
	}
	PvSceneFigures(pv);
}

void PvRebuild(PVSTATE *pv)
{
	BIPOSATT start;
	if(pv->scene!=NULL)
	{
		PvRebuildScene(pv);
	}
	else
	{
		pv->nAir=1;
		pv->flown=MtIsFlown(pv->maneuverKey,pv->step,pv->nStep);
		pv->lift=(pv->flown==BI_TRUE ? MtFlownLift(pv->step,pv->nStep,pv->startHeight,NULL) : 0.0F);   /* as the screensaver */
		PvStartPosition(&start,pv->startDir,pv->startHeight+pv->lift);
		PvSimulate(&pv->path,pv->step,pv->nStep,&start,pv->flown);
	}
	if(pv->frame>pv->path.n-1)
	{
		pv->frame=pv->path.n-1;
	}
	if(pv->frame<0)
	{
		pv->frame=0;
	}
	pv->smokeFrame=-1;
}

void PvSetFrame(PVSTATE *pv,int frame)
{
	if(frame<0)
	{
		frame=0;
	}
	if(frame>pv->path.n-1)
	{
		frame=pv->path.n-1;
	}
	pv->frame=frame;
}

/***************************************************************************/

static void PvSmokeBegin(PVSTATE *pv,int smoke)
{
	if(smoke&FLYBY_SMOKE)
	{
		ArBeginAppendSmokeNode(&pv->smokeInst);
	}
	if(smoke&FLYBY_VAPOR)
	{
		ArBeginAppendSmokeNode(&pv->vaporInst);
	}
}

static void PvSmokeEnd(PVSTATE *pv,int smoke)
{
	if(smoke&FLYBY_SMOKE)
	{
		ArEndAppendSmokeNode(&pv->smokeInst);
	}
	if(smoke&FLYBY_VAPOR)
	{
		ArEndAppendSmokeNode(&pv->vaporInst);
	}
}

/* Rebuild the smoke as it is on the screensaver's screen when it draws
   frame 'frame': replays the FlyByAhead/Pitch/Bank/Turn loops of
   flyby2_s.c with their smoke calls, stopping at that DrawScreen. */
static void PvBuildSmoke(PVSTATE *pv,int frame)
{
	int i,drawn;
	real ct,t;
	BIPOSATT obj;
	FLYBY_STEPSTATE st;
	FLYBY_SMOKE_PLAN *plan0=&pv->smokePlan[0];

	/* Each aircraft's smoke plan (smoke.h), as the screensaver makes it
	   when the pass begins: the single view's aircraft in its first
	   version, a scene's aircraft as PvSceneModels found them. */
	for(i=0; i<PV_MAX_AIRCRAFT; i++)
	{
		FLYBY_SMOKE_PLAN plan;
		if(pv->scene!=NULL && i<pv->nAir)
		{
			FlyBySmokePlanMake(&plan,pv->scOwner[i],pv->scVersion[i],pv->smokeSet);
		}
		else if(pv->scene==NULL && i==0 && pv->aircraft>=0 && pv->aircraft<FlyByNumAircraft)
		{
			FlyBySmokePlanMake(&plan,pv->aircraft,0,pv->smokeSet);
		}
		else
		{
			FlyBySmokePlan1997(&plan);
		}
		if(memcmp(&plan,&pv->smokePlan[i],sizeof(plan))!=0)
		{
			pv->smokePlan[i]=plan;
			pv->smokeFrame=-1;   /* another aircraft or other settings: built again */
		}
		FlyBySmokeClassPlan((i==0 ? &pv->smokeClass : &pv->moreSmokeClass[i-1]),(i==0 ? &pv->vaporClass : &pv->moreVaporClass[i-1]),&pv->smokePlan[i]);
	}

	if(pv->smokeFrame==frame)
	{
		return;
	}
	pv->smokeFrame=frame;

	ArClearSmokeInstance(&pv->smokeInst);
	ArClearSmokeInstance(&pv->vaporInst);

	if(pv->scene!=NULL)
	{
		/* As FlyBySceneShow and FlyBySceneSmoke in flyby2_s.c: before each
		   DrawScreen every aircraft leaves that frame's smoke at its place. */
		int a,j,k;
		for(a=0; a<pv->nAir; a++)
		{
			ARSMOKEINST *inst[2];
			int on[2]={0,0};
			inst[0]=(a==0 ? &pv->smokeInst : &pv->moreSmokeInst[a-1]);
			inst[1]=(a==0 ? &pv->vaporInst : &pv->moreVaporInst[a-1]);
			if(a>0)
			{
				ArClearSmokeInstance(inst[0]);
				ArClearSmokeInstance(inst[1]);
			}
			for(j=0; j<=frame && j<PvPathOf(pv,a)->n; j++)
			{
				int flags=pv->sf[j].smoke[a];
				BIPOSATT pos=PvPathOf(pv,a)->s[j].pos;
				for(k=0; k<2; k++)
				{
					int want=((flags&(k==0 ? FLYBY_SMOKE : FLYBY_VAPOR))!=0 ? 1 : 0);
					if(want!=0 && on[k]==0)
					{
						ArBeginAppendSmokeNode(inst[k]);
					}
					else if(want==0 && on[k]!=0)
					{
						ArEndAppendSmokeNode(inst[k]);
					}
					on[k]=want;
					if(want!=0)
					{
						FlyBySmokeLay(&pv->smokePlan[a],inst[k],k,&pos,(real)j*FLYBY_FRAME_TIME);
					}
				}
			}
		}
		pv->smokeTime=(real)frame*FLYBY_FRAME_TIME;
		return;
	}

	PvStartPosition(&obj,pv->startDir,pv->startHeight+pv->lift);
	ct=0.0;
	drawn=0;
	if(pv->flown==BI_TRUE)
	{
		/* As FlyByFlownFly in flyby2_s.c */
		int n=0,cur=-1,smoke=0;
		FlyByFlownBegin(&PvFlown,pv->step,pv->nStep,&obj);
		while(FlyByFlownActive(&PvFlown) && n<FLYBY_FLOWN_MAX_FRAMES)
		{
			if(smoke&FLYBY_SMOKE_BEFORE)
			{
				FlyBySmokeLay(plan0,&pv->smokeInst,0,&obj,ct);
				FlyBySmokeLay(plan0,&pv->vaporInst,1,&obj,ct);
			}
			if(drawn>=frame)
			{
				pv->smokeTime=ct;    /* DrawScreen happens here */
				return;
			}
			drawn++;
			t=FLYBY_FRAME_TIME;
			ct+=t;
			FlyByFlownFrame(&PvFlown,&obj,t);
			n++;
			if(PvFlown.cur!=cur)
			{
				PvSmokeEnd(pv,smoke);
				cur=PvFlown.cur;
				smoke=(cur>=0 && cur<pv->nStep ? FlyBySmokeOf(&pv->step[cur]) : 0);
				PvSmokeBegin(pv,smoke);
			}
			if((smoke&FLYBY_SMOKE_BEFORE)==0)
			{
				if(smoke&FLYBY_SMOKE)
				{
					FlyBySmokeLay(plan0,&pv->smokeInst,0,&obj,ct);
				}
				if(smoke&FLYBY_VAPOR)
				{
					FlyBySmokeLay(plan0,&pv->vaporInst,1,&obj,ct);
				}
			}
		}
		PvSmokeEnd(pv,smoke);
		pv->smokeTime=ct;
		return;
	}
	for(i=0; i<pv->nStep; i++)
	{
		const FLYBY_STEP *s=&pv->step[i];
		int smoke=FlyBySmokeOf(s);
		if(smoke&FLYBY_SMOKE)
		{
			ArBeginAppendSmokeNode(&pv->smokeInst);
		}
		if(smoke&FLYBY_VAPOR)
		{
			ArBeginAppendSmokeNode(&pv->vaporInst);
		}

		FlyByStepBegin(&st,s,&obj);
		while(FlyByStepActive(&st,s)==BI_TRUE)
		{
			if(smoke&FLYBY_SMOKE_BEFORE)
			{
				FlyBySmokeLay(plan0,&pv->smokeInst,0,&obj,ct);
				FlyBySmokeLay(plan0,&pv->vaporInst,1,&obj,ct);
			}
			if(drawn>=frame)
			{
				pv->smokeTime=ct;    /* DrawScreen happens here */
				return;
			}
			drawn++;
			t=FLYBY_FRAME_TIME;
			ct+=t;
			FlyByStepFrame(&st,s,&obj,t);
			if((smoke&FLYBY_SMOKE_BEFORE)==0)
			{
				if(smoke&FLYBY_SMOKE)
				{
					FlyBySmokeLay(plan0,&pv->smokeInst,0,&obj,ct);
				}
				if(smoke&FLYBY_VAPOR)
				{
					FlyBySmokeLay(plan0,&pv->vaporInst,1,&obj,ct);
				}
			}
		}

		if(smoke&FLYBY_SMOKE)
		{
			ArEndAppendSmokeNode(&pv->smokeInst);
		}
		if(smoke&FLYBY_VAPOR)
		{
			ArEndAppendSmokeNode(&pv->vaporInst);
		}
	}
	pv->smokeTime=ct;
}

/***************************************************************************/

void PvGetProjection(BIPROJ *prj,PVCAMERA *cam)
{
	BiGetStdProjection(prj);
	prj->magx*=2.0;    /* Same zoom as the screensaver (flyby2_s.c DrawScreen) */
	prj->magy*=2.0;
	if(cam->mode!=PV_CAM_SCREENSAVER)
	{
		prj->nearz=0.5;
		prj->farz=1000000.0;
	}
}

static void PvCamAxes(BIVECTOR *fwd,BIVECTOR *rgt,BIVECTOR *upv,PVCAMERA *cam)
{
	BIANGLE a;
	BIVECTOR x;
	a.h=cam->h;
	a.p=cam->p;
	a.b=0;
	BiSetPoint(&x,0,0,1);
	BiRotLtoG(fwd,&x,&a);
	BiSetPoint(&x,1,0,0);
	BiRotLtoG(rgt,&x,&a);
	BiSetPoint(&x,0,1,0);
	BiRotLtoG(upv,&x,&a);
}

/* The screen the screensaver camera view stands for, with the screensaver's
   lens (camera.h): its own projection, as FlyByDrawScene makes it. Returns
   how much smaller than life the window shows it (1: the window is that
   screen). */
real PvScreenProjection(PVSTATE *pv,BIPROJ *screen)
{
	FLYBY_CAMERA cam;
	long wid,hei;
	real kx,ky;
	BiGetStdProjection(screen);
	wid=screen->lx;
	hei=screen->ly;
	if(pv->screenW>0 && pv->screenH>0)
	{
		screen->lx=pv->screenW;
		screen->ly=pv->screenH;
		screen->cx=pv->screenW/2;
		screen->cy=pv->screenH/2;
		screen->magx=(real)pv->screenW/(real)1.41421356;   /* BiGetStdProjection for a window of that size */
		screen->magy=screen->magx;
	}
	FlyByCameraInit(&cam,pv->lens);
	FlyByCameraProjection(&cam,screen);
	kx=(real)wid/(real)screen->lx;
	ky=(real)hei/(real)screen->ly;
	return BiSmaller(kx,ky);
}

void PvViewProjection(PVSTATE *pv,BIPROJ *prj)
{
	if(pv->cam.mode==PV_CAM_SCREENSAVER)
	{
		/* The screen's picture, fitted into the window around its center. */
		BIPROJ screen;
		real k=PvScreenProjection(pv,&screen);
		BiGetStdProjection(prj);
		prj->magx=screen.magx*k;
		prj->magy=screen.magy*k;
		prj->nearz=screen.nearz;
		prj->farz=screen.farz;
	}
	else
	{
		PvGetProjection(prj,&pv->cam);
	}
}

void PvGetEye(BIPOSATT *eye,PVSTATE *pv)
{
	if(pv->cam.mode==PV_CAM_SCREENSAVER)
	{
		PvScreensaverEyePoint(&eye->p,&pv->eye);
		if(pv->scene!=NULL && pv->nAir>1)
		{
			/* The scene rule of the camera layer, for the screen's shape */
			FLYBY_CAMERA cam;
			BIPROJ screen;
			PvScreenProjection(pv,&screen);
			FlyByCameraInit(&cam,pv->lens);
			PvSceneAim(pv,&cam,&screen,eye,pv->frame);
		}
		else
		{
			BIVECTOR vec;
			BIPOSATT *obj=&pv->path.s[pv->frame].pos;
			BiSubPoint(&vec,&obj->p,&eye->p);
			BiVectorToHeadPitch(&eye->a,&vec);
			eye->a.b=0;
		}
	}
	else
	{
		BIVECTOR fwd,rgt,upv;
		real d=(pv->cam.ortho==BI_ON ? PV_ORTHO_EYE_DIST : pv->cam.dist);
		PvCamAxes(&fwd,&rgt,&upv,&pv->cam);
		eye->p.x=pv->cam.pivot.x-fwd.x*d;
		eye->p.y=pv->cam.pivot.y-fwd.y*d;
		eye->p.z=pv->cam.pivot.z-fwd.z*d;
		eye->a.h=pv->cam.h;
		eye->a.p=pv->cam.p;
		eye->a.b=0;
	}
}

void PvCameraFit(PVSTATE *pv)
{
	BIPROJ prj;
	BIVECTOR d;
	real r,fx,fy;
	PVPATH *path=&pv->path;

	pv->cam.mode=PV_CAM_ORBIT;
	pv->cam.pivot.x=(path->min.x+path->max.x)/2.0;
	pv->cam.pivot.y=(path->min.y+path->max.y)/2.0;
	pv->cam.pivot.z=(path->min.z+path->max.z)/2.0;
	BiSubPoint(&d,&path->max,&path->min);
	r=BiLarger(150.0,BiLengthPoint3(&d)/2.0);

	PvGetProjection(&prj,&pv->cam);
	fx=((real)prj.lx/2.0)/prj.magx;
	fy=((real)prj.ly/2.0)/prj.magy;
	pv->cam.dist=0.9*r/BiSmaller(fx,fy);

	/* From the left of the flight line, a little above. */
	pv->cam.h=PvWrap(pv->startDir+0x8000-0x5000);
	pv->cam.p=-0x0c00;
}

void PvCameraPreset(PVSTATE *pv,int v)
{
	long h0=pv->startDir+0x8000;   /* Heading the aircraft starts on */
	pv->cam.mode=PV_CAM_ORBIT;
	switch(v)
	{
	case 1: pv->cam.h=h0+0x8000; pv->cam.p=0;       break;  /* Front: facing the oncoming aircraft */
	case 2: pv->cam.h=h0;        pv->cam.p=0;       break;  /* Rear */
	case 3: pv->cam.h=h0+0x4000; pv->cam.p=0;       break;  /* Right side */
	case 4: pv->cam.h=h0-0x4000; pv->cam.p=0;       break;  /* Left side */
	case 5: pv->cam.h=h0;        pv->cam.p=-0x4000; break;  /* Top */
	case 6: pv->cam.h=h0+0x8000; pv->cam.p= 0x4000; break;  /* Bottom */
	default: return;
	}
	pv->cam.h=PvWrap(pv->cam.h);
}

void PvCameraOrbit(PVCAMERA *cam,long dx,long dy)
{
	cam->h=PvWrap(cam->h-dx*PV_ORBIT_SPEED);
	cam->p-=dy*PV_ORBIT_SPEED;
	cam->p=BiLarger(-PV_PITCH_LIMIT,BiSmaller(PV_PITCH_LIMIT,cam->p));
}

void PvCameraPan(PVCAMERA *cam,long dx,long dy)
{
	BIPROJ prj;
	BIVECTOR fwd,rgt,upv;
	real sx,sy;
	PvGetProjection(&prj,cam);
	PvCamAxes(&fwd,&rgt,&upv,cam);
	sx=cam->dist/prj.magx;
	sy=cam->dist/prj.magy;
	cam->pivot.x+=-rgt.x*dx*sx+upv.x*dy*sy;
	cam->pivot.y+=-rgt.y*dx*sx+upv.y*dy*sy;
	cam->pivot.z+=-rgt.z*dx*sx+upv.z*dy*sy;
}

void PvCameraZoom(PVCAMERA *cam,real notches)
{
	cam->dist*=pow(PV_ZOOM_STEP,notches);
	cam->dist=BiLarger(PV_MIN_DIST,BiSmaller(PV_MAX_DIST,cam->dist));
}

int PvPickSample(PVSTATE *pv,long sx,long sy,long tolerancePix)
{
	int i,a,best;
	real bestD2,lim;
	BIPROJ prj;
	BIPOSATT eye;

	PvViewProjection(pv,&prj);
	PvGetEye(&eye,pv);
	best=-1;
	pv->pickAircraft=0;
	lim=(real)tolerancePix*(real)tolerancePix;
	bestD2=lim;
	for(a=0; a<pv->nAir; a++)
	{
		PVPATH *path=PvPathOf(pv,a);
		for(i=0; i<path->n; i++)
		{
			BIPOINT v;
			real x,y,d2;
			BiSubPoint(&v,&path->s[i].pos.p,&eye.p);
			BiRotGtoL(&v,&v,&eye.a);
			if(pv->cam.mode!=PV_CAM_SCREENSAVER && pv->cam.ortho==BI_ON)
			{
				x=prj.cx+prj.magx*v.x/pv->cam.dist;
				y=prj.cy-prj.magy*v.y/pv->cam.dist;
			}
			else
			{
				if(v.z<prj.nearz)
				{
					continue;
				}
				x=prj.cx+prj.magx*v.x/v.z;
				y=prj.cy-prj.magy*v.y/v.z;
			}
			d2=(x-sx)*(x-sx)+(y-sy)*(y-sy);
			if(d2<=bestD2)
			{
				bestD2=d2;
				best=i;
				pv->pickAircraft=a;
			}
		}
	}
	return best;
}

/***************************************************************************/

void PvStepText(char *buf,int size,const FLYBY_STEP *step)
{
	MtStepText(buf,size,step);
}

static BICOLOR PvTextColor ={0,0,0};
static BICOLOR PvDimColor  ={0,0,0};
static BICOLOR PvCurColor  ={0,0,0};
static BICOLOR PvWarnColor ={0,0,0};

static void PvText(int line,const char *str,BICOLOR *col)
{
	BIPOINTS s;
	BiSetPointS(&s,8,22+16*line);
	BiDrawString2(&s,(char *)str,col);
}

static void PvTextAt(long x,long y,const char *str,BICOLOR *col)
{
	BIPOINTS s;
	BiSetPointS(&s,x,y);
	BiDrawString2(&s,(char *)str,col);
}

static void PvTextBottom(int lineFromBottom,const char *str,BICOLOR *col)
{
	long wid,hei;
	BiGetWindowSize(&wid,&hei);
	PvTextAt(8,hei-10-16*lineFromBottom,str,col);
}

/* Path color by step type. bright: already flown. */
static void PvPathColor(BICOLOR *c,int op,int bright)
{
	int r,g,b;
	switch(op)
	{
	default:
	case FLYBY_STEP_AHEAD: r=123; g=136; b=204; break;   /* blue-gray: no smoke */
	case FLYBY_STEP_PITCH: r=255; g=255; b=255; break;   /* white: smoke */
	case FLYBY_STEP_BANK:  r= 79; g=227; b=255; break;   /* cyan: vapor only */
	case FLYBY_STEP_TURN:  r=255; g=181; b= 71; break;   /* amber: smoke */
	case FLYBY_STEP_YAW:   r=130; g=230; b=120; break;   /* green: smoke */
	case FLYBY_STEP_BARREL:r=190; g=150; b=255; break;   /* violet: smoke */
	case FLYBY_STEP_HAMMERHEAD: r=255; g=120; b=80; break; /* red-orange: smoke */
	case FLYBY_STEP_LEAF:  r=255; g=230; b= 90; break;   /* yellow: smoke */
	case FLYBY_STEP_COBRA: r=120; g=255; b=200; break;   /* aqua green: smoke */
	case FLYBY_STEP_CSPIN: r=255; g=140; b=220; break;   /* pink-violet: smoke */
	case FLYBY_STEP_PIROUETTE: r=255; g= 90; b=110; break; /* rose red: smoke */
	case FLYBY_STEP_BELL:  r=200; g=210; b= 90; break;   /* olive yellow: smoke */
	}
	if(bright!=BI_TRUE)
	{
		r=r*45/100;
		g=g*45/100;
		b=b*45/100;
	}
	PvColor(c,r,g,b);
}

/* A scene's aircraft each have a color of their own. bright: already flown. */
static void PvAircraftColor(BICOLOR *c,int a,int bright)
{
	static const int rgb[PV_MAX_AIRCRAFT][3]={{120,190,255},{255,170,70},{140,235,130}};
	int k=(bright==BI_TRUE ? 100 : 45);
	if(a<0 || a>=PV_MAX_AIRCRAFT)
	{
		a=0;
	}
	PvColor(c,rgb[a][0]*k/100,rgb[a][1]*k/100,rgb[a][2]*k/100);
}

/* Color of the segment of aircraft a's track that ends at sample i. */
static void PvSampleColor(BICOLOR *c,PVSTATE *pv,int a,int i)
{
	if(pv->scene!=NULL)
	{
		if(pv->selStep>=0 && a==pv->selAircraft && i<pv->path.n && pv->sf!=NULL && pv->sf[i].done[a]==0 && PvPathOf(pv,a)->s[i].step==pv->selStep)
		{
			if(i<=pv->frame)
			{
				PvColor(c,255,110,220);   /* pink: the step picked in the editor */
			}
			else
			{
				PvColor(c,150,60,130);
			}
			return;
		}
		PvAircraftColor(c,a,(i<=pv->frame ? BI_TRUE : BI_FALSE));
		return;
	}
	if(pv->selStep>=0 && pv->path.s[i].step==pv->selStep)
	{
		if(i<=pv->frame)
		{
			PvColor(c,255,110,220);   /* pink: the step picked in the editor */
		}
		else
		{
			PvColor(c,150,60,130);
		}
		return;
	}
	PvPathColor(c,pv->path.s[i].op,(i<=pv->frame ? BI_TRUE : BI_FALSE));
}

static void PvDrawLegend(PVSTATE *pv)
{
	static const char *label[12]={"Straight (no smoke)","Pitch: smoke","Roll: vapor","Turn: smoke","Yaw: smoke","Barrel roll: smoke","Hammerhead: smoke","Falling leaf: smoke","Cobra: smoke","Cobra spin: smoke","Pirouette: smoke","Bell: smoke"};
	static const int op[12]={FLYBY_STEP_AHEAD,FLYBY_STEP_PITCH,FLYBY_STEP_BANK,FLYBY_STEP_TURN,FLYBY_STEP_YAW,FLYBY_STEP_BARREL,FLYBY_STEP_HAMMERHEAD,FLYBY_STEP_LEAF,FLYBY_STEP_COBRA,FLYBY_STEP_CSPIN,FLYBY_STEP_PIROUETTE,FLYBY_STEP_BELL};
	int i,j,row=0;
	long wid,hei;
	BIPOINTS a,b;
	BICOLOR c;
	BiGetWindowSize(&wid,&hei);
	if(pv->scene!=NULL)
	{
		return;   /* a scene's aircraft are listed at the left, each in its track's color */
	}
	for(i=0; i<12; i++)
	{
		long y;
		int used=(i<4);   /* the 1997 kinds are always listed; new kinds only when used */
		for(j=0; j<pv->nStep && used!=BI_TRUE; j++)
		{
			used=(pv->step[j].op==op[i]);
		}
		if(used!=BI_TRUE)
		{
			continue;
		}
		y=22+16*row++;
		PvPathColor(&c,op[i],BI_TRUE);
		BiSetPointS(&a,wid-200,y-5);
		BiSetPointS(&b,wid-176,y-5);
		BiDrawLine2(&a,&b,&c);
		BiSetPointS(&a,wid-200,y-4);
		BiSetPointS(&b,wid-176,y-4);
		BiDrawLine2(&a,&b,&c);
		PvTextAt(wid-168,y,label[i],&PvDimColor);
	}
	if(pv->selStep>=0)
	{
		long y=22+16*row;
		PvColor(&c,255,110,220);
		BiSetPointS(&a,wid-200,y-5);
		BiSetPointS(&b,wid-176,y-5);
		BiDrawLine2(&a,&b,&c);
		BiSetPointS(&a,wid-200,y-4);
		BiSetPointS(&b,wid-176,y-4);
		BiDrawLine2(&a,&b,&c);
		PvTextAt(wid-168,y,"Step picked in editor",&PvDimColor);
	}
}

static void PvDrawGrid(PVSTATE *pv)
{
	long x;
	BIPOINT p1,p2;
	if(pv->showFineGrid==BI_ON)
	{
		BICOLOR fine;
		PvColor(&fine,0,0,110);
		for(x=-2000; x<=2000; x+=100)
		{
			if(x%1000==0)
			{
				continue;
			}
			BiSetPoint(&p1,x,0,-2000);
			BiSetPoint(&p2,x,0, 2000);
			BiOvwLine(&p1,&p2,&fine);
			BiSetPoint(&p1,-2000,0,x);
			BiSetPoint(&p2, 2000,0,x);
			BiOvwLine(&p1,&p2,&fine);
		}
	}
	/* The screensaver's grid (flyby2_s.c DrawScreen) */
	for(x=-20000; x<=20000; x+=1000)
	{
		BiSetPoint(&p1,x,0,-20000);
		BiSetPoint(&p2,x,0, 20000);
		BiOvwLine(&p1,&p2,&BiBlue);
		BiSetPoint(&p1,-20000,0,x);
		BiSetPoint(&p2, 20000,0,x);
		BiOvwLine(&p1,&p2,&BiBlue);
	}
}

static void PvDrawScene3D(PVSTATE *pv,BIPOSATT *eye)
{
	int i,a;
	int ssv=(pv->cam.mode==PV_CAM_SCREENSAVER);
	int n=pv->path.n;   /* every track has this many samples */

	BiClearScreen();
	BiStartBuffer(eye);

	/* Same order as the screensaver: ground pictures, grid, then the
	   buildings, aircraft and smoke sorted together. */
	if(pv->fldLoaded==BI_TRUE && (ssv || pv->showBuildings==BI_ON))
	{
		BiOvwField(&pv->fld,&BiOrgPA);
	}
	PvDrawGrid(pv);

	if(!ssv && pv->showHeightLines==BI_ON)
	{
		BICOLOR sc;
		BIPOINT p1,p2;
		PvColor(&sc,80,90,150);
		for(a=0; a<pv->nAir; a++)
		{
			PVPATH *path=PvPathOf(pv,a);
			for(i=1; i<path->n; i++)
			{
				p1=path->s[i-1].pos.p;
				p2=path->s[i].pos.p;
				p1.y=0.0;
				p2.y=0.0;
				BiOvwLine(&p1,&p2,&sc);
			}
		}
	}

	if(pv->fldLoaded==BI_TRUE && (ssv || pv->showBuildings==BI_ON))
	{
		BiInsField(&pv->fld,&BiOrgPA);
	}

	if(!ssv)
	{
		BICOLOR c;
		for(a=0; a<pv->nAir; a++)
		{
			PVPATH *path=PvPathOf(pv,a);
			if(pv->showHeightLines==BI_ON)
			{
				BICOLOR dc;
				PvColor(&dc,80,90,150);
				for(i=0; i<path->n; i+=20)
				{
					BIPOINT g=path->s[i].pos.p;
					g.y=0.0;
					BiInsLine(&g,&path->s[i].pos.p,&dc);
				}
			}

			for(i=1; i<path->n; i++)
			{
				PvSampleColor(&c,pv,a,i);
				BiInsLine(&path->s[i-1].pos.p,&path->s[i].pos.p,&c);
			}
			for(i=10; i<path->n; i+=10)   /* One mark per second of flight */
			{
				PvSampleColor(&c,pv,a,i);
				BiInsMarker(&path->s[i].pos.p,&c,BIMK_RECT);
			}
		}

		if(pv->ghostEvery>0)
		{
			for(i=0; i<n; i+=pv->ghostEvery)
			{
				if(i!=pv->frame)
				{
					for(a=0; a<pv->nAir; a++)
					{
						BISRF *mdl=PvModelOf(pv,a,BI_TRUE);
						if(mdl!=NULL)
						{
							BiInsSrf(mdl,&PvPathOf(pv,a)->s[i].pos);
						}
					}
				}
			}
		}
		if(pv->nAir>1)
		{
			/* The same moment on every track: a thin line from each of the
			   others to the first aircraft, at the ghosts and now. */
			BICOLOR jc;
			PvColor(&jc,96,100,120);
			for(i=0; i<n; i+=(pv->ghostEvery>0 ? pv->ghostEvery : n))
			{
				for(a=1; a<pv->nAir; a++)
				{
					BiInsLine(&pv->path.s[i].pos.p,&PvPathOf(pv,a)->s[i].pos.p,&jc);
				}
			}
			PvColor(&jc,200,204,224);
			for(a=1; a<pv->nAir; a++)
			{
				BiInsLine(&pv->path.s[pv->frame].pos.p,&PvPathOf(pv,a)->s[pv->frame].pos.p,&jc);
			}
		}
		for(a=0; a<pv->nAir; a++)
		{
			BISRF *mdl=PvModelOf(pv,a,BI_TRUE);
			if(mdl!=NULL)
			{
				BiInsSrf(mdl,&PvPathOf(pv,a)->s[pv->frame].pos);
			}
		}

		if(pv->showCamera==BI_ON)
		{
			/* The screensaver's eye, and a line to the aircraft it keeps */
			BIPOINT e;
			BICOLOR yc;
			int keep=(pv->scene!=NULL ? pv->sf[pv->frame].mainJet : 0);
			PvColor(&yc,255,220,90);
			PvScreensaverEyePoint(&e,&pv->eye);
			BiInsMarker(&e,&yc,BIMK_CIRCLE);
			BiInsLine(&e,&PvPathOf(pv,(keep>=0 && keep<pv->nAir ? keep : 0))->s[pv->frame].pos.p,&yc);
		}
	}
	else
	{
		for(a=0; a<pv->nAir; a++)
		{
			BISRF *mdl=PvModelOf(pv,a,BI_FALSE);
			if(mdl!=NULL)
			{
				BiInsSrf(mdl,&PvPathOf(pv,a)->s[pv->frame].pos);
			}
		}
	}

	if(ssv || pv->showSmoke==BI_ON)
	{
		PvBuildSmoke(pv,pv->frame);
		FlyBySmokeDraw(&pv->smokePlan[0],&pv->smokeClass,&pv->smokeInst,&pv->vaporClass,&pv->vaporInst,pv->smokeTime,eye);
		for(a=1; a<pv->nAir; a++)
		{
			FlyBySmokeDraw(&pv->smokePlan[a],&pv->moreSmokeClass[a-1],&pv->moreSmokeInst[a-1],&pv->moreVaporClass[a-1],&pv->moreVaporInst[a-1],pv->smokeTime,eye);
		}
	}

	BiFlushBuffer();
}

/* Speed of aircraft a in the frame that ends at sample 'frame', m/s. */
static real PvSpeedAt(PVSTATE *pv,int a,int frame)
{
	PVPATH *path=PvPathOf(pv,a);
	BIPOINT d;
	if(path->n<2)
	{
		return 0.0F;
	}
	if(frame<1)
	{
		frame=1;
	}
	BiSubPoint(&d,&path->s[frame].pos.p,&path->s[frame-1].pos.p);
	return BiLengthPoint3(&d)/FLYBY_FRAME_TIME;
}

/* How far off aircraft a's nose aircraft b is, degrees. */
static double PvOffNose(PVSTATE *pv,int a,int b,int frame)
{
	BIPOSATT *pa=&PvPathOf(pv,a)->s[frame].pos;
	BIPOINT d,nose,z;
	real len,dot;
	BiSubPoint(&d,&PvPathOf(pv,b)->s[frame].pos.p,&pa->p);
	len=BiLengthPoint3(&d);
	if(len<=0.001F)
	{
		return 0.0;
	}
	BiSetPoint(&z,0,0,1);
	BiRotLtoG(&nose,&z,&pa->a);
	dot=(nose.x*d.x+nose.y*d.y+nose.z*d.z)/len;
	dot=BiSmaller(1.0F,BiLarger(-1.0F,dot));
	return acos((double)dot)*180.0/3.14159265358979;
}

/* The text of a scene: what it is, what flying it showed, each aircraft
   with its steps, and the figures between the aircraft. */
static int PvDrawSceneText(PVSTATE *pv)
{
	const FLYBY_SCENE_DEF *def=pv->scene;
	const PVSCENESTAT *st=&pv->stat;
	const PVSCENEFRAME *f=&pv->sf[pv->frame];
	int frames=pv->path.n-1,line=0,a,b,i;
	char str[400],txt[200];

	snprintf(str,sizeof(str),"%s   (%s)   scene of %d aircraft%s",(def->name!=NULL ? def->name : "?"),(def->key!=NULL ? def->key : ""),pv->nAir,
	    (def->show ? "" : "   hidden: the screensaver does not fly it"));
	PvText(line++,str,&PvTextColor);

	snprintf(str,sizeof(str),"Frame %d / %d   flight time %.1f s   on screen about %.1f s   %s",
	    pv->frame,frames,(double)pv->frame*0.1,(double)pv->frame*0.046875,
	    (pv->playing==BI_TRUE ? (pv->speed<0.9 ? "PLAYING 1/4x" : (pv->speed>1.1 ? "PLAYING 4x" : "PLAYING 1x")) : "paused"));
	PvText(line++,str,&PvDimColor);

	snprintf(str,sizeof(str),"Starts at %.0f m, %.0f m from the field center   camera %.0f-%.0f m away   ends when aircraft %d has flown its steps",
	    (double)(def->startHeight+pv->lift),(double)def->startDist,(double)def->camMin,(double)def->camMax,
	    ((def->endOn>=0 && def->endOn<pv->nAir) ? def->endOn : 0)+1);
	PvText(line++,str,&PvDimColor);

	/* What flying it showed */
	if(st->endsByItself!=BI_TRUE)
	{
		snprintf(str,sizeof(str),"Never ends by itself: stopped after %d frames (%.0f s on screen). Aircraft %d ends the scene: its last step has to be one that ends.",
		    frames,(double)frames*0.046875,((def->endOn>=0 && def->endOn<pv->nAir) ? def->endOn : 0)+1);
		PvText(line++,str,&PvWarnColor);
	}
	if(pv->lift>0.0F)
	{
		snprintf(str,sizeof(str),"Started %.0f m higher than set (%.0f m) so every aircraft stays %.0f m above the ground",
		    (double)pv->lift,(double)def->startHeight,(double)FLYBY_SCENE_CLEARANCE);
		PvText(line++,str,&PvWarnColor);
	}
	if(st->lowest<0.0F)
	{
		snprintf(str,sizeof(str),"Goes %.0f m below the ground!",(double)-st->lowest);
		PvText(line++,str,&PvWarnColor);
	}
	for(i=0; i<st->nFar; i++)
	{
		snprintf(str,sizeof(str),"Aircraft %d never gets near aircraft %d in its step %d (%s): %.0f m wanted, %.0f m at best",
		    st->lost[i].aircraft+1,st->lost[i].target+1,st->lost[i].step+1,(st->lost[i].form ? "formation" : "follow"),(double)st->lost[i].wanted,(double)st->lost[i].best);
		PvText(line++,str,&PvWarnColor);
	}
	for(a=0; a<pv->nAir; a++)
	{
		if(pv->scMissing[a]==PV_AIRCRAFT_NOT_LINEUP)
		{
			snprintf(str,sizeof(str),"Aircraft %d (%.30s) is not in this version's lineup: the screensaver skips this scene. Drawn here as %.40s.",
			    a+1,(def->aircraft[a].aircraft!=NULL ? def->aircraft[a].aircraft : "?"),(pv->scName[a]!=NULL ? pv->scName[a] : "?"));
			PvText(line++,str,&PvWarnColor);
		}
		else if(pv->scMissing[a]==PV_AIRCRAFT_NOT_TICKED)
		{
			snprintf(str,sizeof(str),"Aircraft %d (%.40s) is not ticked in Settings: the screensaver skips this scene.",a+1,(pv->scName[a]!=NULL ? pv->scName[a] : "?"));
			PvText(line++,str,&PvWarnColor);
		}
	}
	if(st->closest>=0.0F)
	{
		if(st->closest<PV_CLOSE_WARNING)
		{
			snprintf(str,sizeof(str),"Aircraft %d and %d come within %.0f m of each other (frame %d)",st->closestA+1,st->closestB+1,(double)st->closest,st->closestFrame);
			PvText(line++,str,&PvWarnColor);
		}
		else
		{
			snprintf(str,sizeof(str),"Closest: aircraft %d and %d, %.0f m apart (frame %d)",st->closestA+1,st->closestB+1,(double)st->closest,st->closestFrame);
			PvText(line++,str,&PvDimColor);
		}
	}
	snprintf(str,sizeof(str),"Lowest %.0f m, highest %.0f m",(double)st->lowest,(double)st->highest);
	PvText(line++,str,&PvDimColor);
	snprintf(str,sizeof(str),"In view on a %ld x %ld screen: everyone %d%% of the time, the main jet %d%% (%d random camera spots; from this spot %d%% and %d%%)",
	    st->screenW,st->screenH,st->allInView,st->mainInView,PV_FRAMING_SPOTS,st->allHere,st->mainHere);
	PvText(line++,str,(st->allInView<PV_VIEW_WARNING ? &PvWarnColor : &PvDimColor));
	snprintf(str,sizeof(str),"A %.0f m jet at the far end of the scene is %.0f pixels long on that screen",(double)PV_REFERENCE_JET,(double)st->farPixels);
	PvText(line++,str,(st->farPixels<PV_SIZE_WARNING ? &PvWarnColor : &PvDimColor));

	/* Each aircraft, its state now and its steps */
	line++;
	for(a=0; a<pv->nAir; a++)
	{
		const FLYBY_SCENE_PART *part=&def->aircraft[a];
		const PVSAMPLE *cur=&PvPathOf(pv,a)->s[pv->frame];
		BICOLOR col;
		int first=0,last=part->nStep,target=-1;
		const char *doing;
		char who[64];

		if(cur->step>=0 && cur->step<part->nStep)
		{
			target=part->step[cur->step].target;
		}
		who[0]=0;
		if(pv->frame==0)
		{
			doing="at the start";
		}
		else if(f->done[a]!=0)
		{
			doing="steps flown, straight on";
		}
		else if(f->mode[a]==FLYBY_SCENE_MODE_FOLLOW)
		{
			snprintf(who,sizeof(who),"following aircraft %d",target+1);
			doing=who;
		}
		else if(f->mode[a]==FLYBY_SCENE_MODE_FORM)
		{
			snprintf(who,sizeof(who),"in formation on aircraft %d",target+1);
			doing=who;
		}
		else if(f->mode[a]==FLYBY_SCENE_MODE_LEVEL)
		{
			doing="leveling off";
		}
		else
		{
			doing="its own steps";
		}
		snprintf(str,sizeof(str),"%d  %.40s%s%.40s   %.0f m/s   %.0f m high   %s%s%s",a+1,(pv->scName[a]!=NULL ? pv->scName[a] : "?"),
		    ((part->name!=NULL && part->name[0]!=0) ? ", " : ""),((part->name!=NULL) ? part->name : ""),
		    (double)PvSpeedAt(pv,a,pv->frame),(double)cur->pos.p.y,doing,
		    (part->smokeAlways ? "   smoke always on" : ""),(f->mainJet==a ? "   <- the camera keeps this one" : ""));
		PvAircraftColor(&col,a,BI_TRUE);
		PvText(line++,str,&col);

		if(pv->cam.mode==PV_CAM_SCREENSAVER)
		{
			continue;   /* the camera view keeps the picture clear: no step lists */
		}

		/* A long list shows the steps around the one being flown */
		if(part->nStep>9)
		{
			first=(cur->step>3 ? cur->step-3 : 0);
			if(first+9>part->nStep)
			{
				first=part->nStep-9;
			}
			last=first+9;
		}
		if(first>0)
		{
			PvText(line++,"      ...",&PvDimColor);
		}
		for(i=first; i<last; i++)
		{
			int isCur=((cur->step==i && f->done[a]==0) || (pv->frame==0 && i==0));
			int isSel=(pv->selStep==i && pv->selAircraft==a);
			BICOLOR pink;
			PvColor(&pink,255,110,220);   /* the step picked in the editor */
			FlyBySceneStepText(txt,(int)sizeof(txt),&part->step[i]);
			snprintf(str,sizeof(str),"   %s %2d  %s",(isCur ? ">" : " "),i+1,txt);
			PvText(line++,str,(isSel ? &pink : (isCur ? &PvCurColor : &PvDimColor)));
		}
		if(last<part->nStep)
		{
			PvText(line++,"      ...",&PvDimColor);
		}
	}

	/* Between the aircraft, now */
	line++;
	for(a=0; a<pv->nAir; a++)
	{
		for(b=a+1; b<pv->nAir; b++)
		{
			int fr=(pv->frame>0 ? pv->frame : (frames>0 ? 1 : 0));
			real now=PvRange(pv,a,b,pv->frame);
			real closing=(frames>0 ? (PvRange(pv,a,b,fr-1)-PvRange(pv,a,b,fr))/FLYBY_FRAME_TIME : 0.0F);
			snprintf(str,sizeof(str),"%d and %d: %.0f m apart, closing %+.0f m/s   %d is %.0f deg off %d's nose, %d is %.0f deg off %d's nose",
			    a+1,b+1,(double)now,(double)closing,b+1,PvOffNose(pv,a,b,pv->frame),a+1,a+1,PvOffNose(pv,b,a,pv->frame),b+1);
			PvText(line++,str,&PvDimColor);
		}
	}
	return line;
}

static void PvDrawText(PVSTATE *pv)
{
	int i,line;
	char str[256],stp[128];
	PVPATH *path=&pv->path;
	PVSAMPLE *cur=&path->s[pv->frame];
	PVSAMPLE *end=&path->s[path->n-1];
	long h0=path->s[0].pos.a.h;
	int frames=path->n-1;

	PvColor(&PvTextColor,255,255,255);
	PvColor(&PvDimColor ,170,178,214);
	PvColor(&PvCurColor ,255,220,90);
	PvColor(&PvWarnColor,255,107,94);

	line=0;
	if(pv->scene!=NULL)
	{
		PvDrawSceneText(pv);
		goto BOTTOM;
	}
	snprintf(str,sizeof(str),"%s   (%s)",(pv->maneuverName!=NULL ? pv->maneuverName : "?"),(pv->maneuverKey!=NULL ? pv->maneuverKey : ""));
	PvText(line++,str,&PvTextColor);

	snprintf(str,sizeof(str),"Frame %d / %d   flight time %.1f s   on screen about %.1f s   %s",
	    pv->frame,frames,(double)pv->frame*0.1,(double)pv->frame*0.046875,
	    (pv->playing==BI_TRUE ? (pv->speed<0.9 ? "PLAYING 1/4x" : (pv->speed>1.1 ? "PLAYING 4x" : "PLAYING 1x")) : "paused"));
	PvText(line++,str,&PvDimColor);

	snprintf(str,sizeof(str),"Altitude %.0f m   heading %+.0f   pitch %+.0f   bank %+.0f deg",
	    (double)cur->pos.p.y,PvDeg(PvWrap(cur->pos.a.h-h0)),PvDeg(PvWrap(cur->pos.a.p)),PvDeg(PvWrap(cur->pos.a.b)));
	PvText(line++,str,&PvDimColor);

	snprintf(str,sizeof(str),"Starts at %.0f m   lowest %.0f m  highest %.0f m   ends with heading %+.1f  pitch %+.1f  bank %+.1f deg",
	    (double)(pv->startHeight+pv->lift),(double)path->min.y,(double)path->max.y,
	    PvDeg(PvWrap(end->pos.a.h-h0)),PvDeg(PvWrap(end->pos.a.p)),PvDeg(PvWrap(end->pos.a.b)));
	PvText(line++,str,&PvDimColor);

	if(pv->lift>0.0F)
	{
		snprintf(str,sizeof(str),"Started %.0f m higher than set (%.0f m) so the flown path stays %.0f m above the ground",
		    (double)pv->lift,(double)pv->startHeight,MT_GROUND_CLEARANCE);
		PvText(line++,str,&PvWarnColor);
	}
	if(path->min.y<0.0)
	{
		snprintf(str,sizeof(str),"Goes %.0f m below the ground!",(double)-path->min.y);
		PvText(line++,str,&PvWarnColor);
	}
	if(path->truncated==BI_TRUE)
	{
		PvText(line++,"Path cut short: too many frames",&PvWarnColor);
	}

	line++;
	for(i=0; i<pv->nStep; i++)
	{
		int isCur=(cur->step==i || (pv->frame==0 && i==0));
		PvStepText(stp,sizeof(stp),&pv->step[i]);
		snprintf(str,sizeof(str),"%s %2d  %s%s",(isCur ? ">" : " "),i+1,stp,(i==pv->selStep ? "   <- editing" : ""));
		PvText(line++,str,(isCur ? &PvCurColor : &PvDimColor));
	}

BOTTOM:
	if(pv->cam.mode==PV_CAM_SCREENSAVER)
	{
		if(pv->screenW>0 && pv->screenH>0)
		{
			snprintf(str,sizeof(str),"Screensaver camera: %.0f m from the airfield center, %.0f m high (V or drag to leave)   The frame is your %ld x %ld screen",
			    (double)pv->eye.dist,(double)(PV_ALTITUDE+pv->eye.dy),pv->screenW,pv->screenH);
		}
		else
		{
			snprintf(str,sizeof(str),"Screensaver camera: %.0f m from the airfield center, %.0f m high (V or drag to leave)",
			    (double)pv->eye.dist,(double)(PV_ALTITUDE+pv->eye.dy));
		}
		PvTextBottom(pv->help==BI_ON ? 6 : 1,str,&PvCurColor);
	}
	else
	{
		PvDrawLegend(pv);
	}

	{
		char gh[32];
		if(pv->ghostEvery<=0)
		{
			BiStrCopy(gh,sizeof(gh),"off");
		}
		else
		{
			snprintf(gh,sizeof(gh),"every %d s",pv->ghostEvery/10);
		}
		snprintf(str,sizeof(str),"%s x%.0f   ghosts %s   start direction %.0f deg%s%s%s%s%s%s",
		    (pv->scene!=NULL ? "The scene's aircraft" : (pv->aircraftName!=NULL ? pv->aircraftName : "")),(double)pv->scale,gh,PvDeg(pv->startDir&0xffff),
		    (pv->showBuildings==BI_ON ? "   buildings" : ""),
		    (pv->showFineGrid==BI_ON ? "   100 m grid" : ""),
		    (pv->showHeightLines==BI_ON ? "   height lines" : ""),
		    (pv->showSmoke==BI_ON ? "   smoke" : ""),
		    (pv->cam.ortho==BI_ON && pv->cam.mode!=PV_CAM_SCREENSAVER ? "   ORTHO" : ""),
		    (BiZBufferMode==BI_ON ? "" : "   depth test OFF"));
		PvTextBottom(pv->help==BI_ON ? 5 : 0,str,&PvDimColor);
	}

	if(pv->help==BI_ON)
	{
		PvTextBottom(4,"Left drag: rotate   Wheel: zoom   Middle drag: pan   Middle click: center on path point   Right click: reset",&PvDimColor);
		PvTextBottom(3,"Space: play/pause   Left/Right: one frame   Home/End: start/end   -/+: speed   PgUp/PgDn: maneuver",&PvDimColor);
		PvTextBottom(2,"1-6: front/rear/right/left/top/bottom   V: screensaver camera   O: ortho   R: reset view   Z: depth test",&PvDimColor);
		PvTextBottom(1,"B: buildings  G: 100 m grid  L: height lines  S: smoke  C: camera  A: ghosts  X: aircraft size  M: next aircraft",&PvDimColor);
		PvTextBottom(0,"E: maneuver editor   Ctrl+S: save   Ctrl+Z/Y: undo/redo   D: random start   [ ]: start direction   H: hide help   Esc: quit",&PvDimColor);
	}
}

/* The screensaver camera view: the edge of the screen it stands for. */
static void PvDrawScreenFrame(PVSTATE *pv)
{
	BIPROJ screen;
	BIPOINTS p[4];
	BICOLOR c;
	long wid,hei,hw,hh;
	real k;
	int i;
	if(pv->screenW<=0 || pv->screenH<=0)
	{
		return;
	}
	k=PvScreenProjection(pv,&screen);
	BiGetWindowSize(&wid,&hei);
	hw=(long)((real)screen.lx*k/2.0F);
	hh=(long)((real)screen.ly*k/2.0F);
	if(hw>wid/2-1)
	{
		hw=wid/2-1;
	}
	if(hh>hei/2-1)
	{
		hh=hei/2-1;
	}
	BiSetPointS(&p[0],wid/2-hw,hei/2-hh);
	BiSetPointS(&p[1],wid/2+hw,hei/2-hh);
	BiSetPointS(&p[2],wid/2+hw,hei/2+hh);
	BiSetPointS(&p[3],wid/2-hw,hei/2+hh);
	PvColor(&c,150,130,60);
	for(i=0; i<4; i++)
	{
		BiDrawLine2(&p[i],&p[(i+1)%4],&c);
	}
}

void PvDraw(PVSTATE *pv)
{
	BIPROJ prj;
	BIPOSATT eye;
	BIPOINT light;

	if(pv->path.n<=0)
	{
		BiClearScreen();
		return;
	}

	PvViewProjection(pv,&prj);
	BiSetProjection(&prj);
	if(pv->cam.mode!=PV_CAM_SCREENSAVER && pv->cam.ortho==BI_ON)
	{
		BiSetProjectionMode(BIPRJ_ORTHO);
		BiSetOrthoDist(pv->cam.dist);
	}
	else
	{
		BiSetProjectionMode(BIPRJ_PERS);
	}

	PvGetEye(&eye,pv);

	/* Light as in the screensaver: 1000 above the eye. */
	light=eye.p;
	light.y+=1000.0;
	BiSetLightPosition(&light);

	PvDrawScene3D(pv,&eye);
	if(pv->cam.mode==PV_CAM_SCREENSAVER)
	{
		PvDrawScreenFrame(pv);
	}
	PvDrawText(pv);
}
