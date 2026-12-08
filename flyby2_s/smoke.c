/* Smoke and vapor per aircraft (Bucket 14a). See smoke.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <impulse.h>
#include <aurora.h>

#include "lineup.h"
#include "settings.h"
#include "smoketable.h"
#include "smoke.h"

int FlyBySmokeOneByOne=0;
long FlyBySmokeTriangles=0;

/* The 1997 numbers (FlyBySmokeSetInit as it was in flyby2_s.c). */
#define FLYBY_SMOKE_1997_RIBBON_T0     0.2F    /* a ribbon point is shown from 0.2 s old ... */
#define FLYBY_SMOKE_1997_RIBBON_T1     30.0F   /* ... to 30 s */
#define FLYBY_SMOKE_1997_VAPOR_T0      0.1F    /* vapor from 0.1 s old ... */
#define FLYBY_SMOKE_1997_VAPOR_T1      1.0F    /* ... to 1 s */
#define FLYBY_SMOKE_1997_VAPOR_WIDTH   10.0F   /* two lines 10 m apart */
#define FLYBY_SMOKE_WIDEST             10.0F   /* a ribbon is never wider (unless it begins wide, SmokeWidth=Engines) */
#define FLYBY_SMOKE_GROWTH             3.0F    /* m a second a ribbon widens */

/* The new layouts show a point at once (it rides on the aircraft) and show
   as many points as 1997 did. At 0.1 s a frame 1997 drew a ribbon point
   from 2 frames old to 299 (the 300th is a hair over 30 s: 300 x 0.1F) and
   a vapor point from 1 frame old to 9: 297 and 8 steps of trail. Starting
   at 0 frames old, the same steps end at 297 and 8 frames: the lives below
   end halfway to the next frame, so no rounding decides it. Where 1997's
   ribbon first appeared (0.2 s old) it was 0.6 m wide, and so is a thin
   ribbon where it begins. */
#define FLYBY_SMOKE_RIBBON_LIFE        29.75F
#define FLYBY_SMOKE_VAPOR_LIFE         0.85F
#define FLYBY_SMOKE_THIN_START         (FLYBY_SMOKE_GROWTH*FLYBY_SMOKE_1997_RIBBON_T0)

/* Merged drawing: a run of ribbons that overlap is drawn as one piece
   unless the aircraft rolls so fast between the two points that one wide
   piece would show coarser facets than the ribbons do: half the run's
   width x how far the wing line turns / how far apart the points are, at
   most this (side-smoke.md, "Merged drawing"; a 360 turn merges, a roll at
   18 degrees a frame does not). A variable only for the tests (smoke.h). */
double FlyBySmokeTwistTolerance=0.03;

/***************************************************************************/

const FLYBY_SMOKE_GEOMETRY *FlyBySmokeGeometry(int aircraft,int version)
{
	int i;
	if(aircraft<0 || aircraft>=FlyByNumAircraft)
	{
		return NULL;
	}
	for(i=0; i<FlyBySmokeTableSize; i++)
	{
		if(FlyBySmokeTable[i].version==version && strcmp(FlyBySmokeTable[i].key,FlyByAircraft[aircraft].key)==0)
		{
			return &FlyBySmokeTable[i];
		}
	}
	return NULL;
}

void FlyBySmokePlan1997(FLYBY_SMOKE_PLAN *plan)
{
	memset(plan,0,sizeof(*plan));
	plan->layout=FLYBY_SMOKE_LAYOUT_1997;
	plan->nRibbon=1;
	plan->x[0]=0.0F;
	plan->w0[0]=0.0F;
	plan->wMax[0]=FLYBY_SMOKE_WIDEST;
	plan->span=FLYBY_SMOKE_1997_VAPOR_WIDTH;
}

/* The plan from a table entry and a tune whose fields are all set. */
static void FlyBySmokePlanFrom(FLYBY_SMOKE_PLAN *plan,const FLYBY_SMOKE_GEOMETRY *g,const FLYBY_SMOKE_TUNE *tune)
{
	const FLYBY_SMOKE_RIBBON *rib;
	int i,n,wide;
	real z;

	FlyBySmokePlan1997(plan);
	if(g==NULL || tune->layout==FLYBY_SMOKE_LAYOUT_1997)
	{
		return;
	}

	switch(tune->layout)
	{
	case FLYBY_SMOKE_LAYOUT_ONE:
		rib=&g->one;
		n=1;
		break;
	case FLYBY_SMOKE_LAYOUT_GROUPS:
		rib=g->group;
		n=g->nGroup;
		break;
	default:
		rib=g->engine;
		n=g->nEngine;
		break;
	}
	if(n<1 || n>FLYBY_SMOKE_MAX_RIBBONS)
	{
		return;   /* a bad table entry: the 1997 smoke */
	}

	wide=(tune->width!=FLYBY_SMOKE_WIDTH_THIN);
	plan->layout=tune->layout;
	plan->nRibbon=n;
	z=0.0F;
	for(i=0; i<n; i++)
	{
		/* All of an aircraft's ribbons begin on one line across it: as far
		   back as the one that has to begin furthest back. */
		real base=(tune->from==FLYBY_SMOKE_FROM_EXHAUST ? (real)rib[i].z : (real)g->tail);
		real zi=BiSmaller(base-(real)tune->gap10/10.0F,(real)(wide ? rib[i].clearWide : rib[i].clear));
		z=(i==0 ? zi : BiSmaller(z,zi));

		plan->x[i]=(real)rib[i].x;
		plan->w0[i]=FLYBY_SMOKE_THIN_START+(wide ? (real)rib[i].w : 0.0F);
		switch(tune->width)
		{
		case FLYBY_SMOKE_WIDTH_ENGINES:        /* as wide as its exhaust, then 10 m wider at most */
			plan->wMax[i]=(real)rib[i].w+FLYBY_SMOKE_WIDEST;
			break;
		case FLYBY_SMOKE_WIDTH_ENGINES_MAX10:  /* as wide as its exhaust, 10 m at most (or its exhaust's width) */
			plan->wMax[i]=BiLarger(FLYBY_SMOKE_WIDEST,(real)rib[i].w);
			break;
		default:                               /* thin, 10 m at most, as 1997 */
			plan->wMax[i]=FLYBY_SMOKE_WIDEST;
			break;
		}
	}
	plan->start.x=0.0F;
	plan->start.y=(real)g->y;
	plan->start.z=z;
	plan->vapor.x=0.0F;
	plan->vapor.y=(real)g->tip[1];
	plan->vapor.z=BiSmaller((real)g->tip[2]-(real)tune->vaporGap10/10.0F,(real)g->tipClear);
	plan->span=2.0F*(real)g->tip[0];
}

void FlyBySmokePlanMake(FLYBY_SMOKE_PLAN *plan,int aircraft,int version,const FLYBY_SETTINGS *set)
{
	FLYBY_SMOKE_TUNE tune;
	if(set!=NULL && aircraft>=0 && aircraft<FLYBY_MAX_AIRCRAFT)
	{
		tune=set->smokeTune[aircraft];
	}
	else
	{
		FlyBySettingsSmokeTuneDefaults(&tune);
	}
	FlyBySettingsSmokeTuneResolve(&tune);   /* -1 -> the defaults */
	FlyBySmokePlanFrom(plan,FlyBySmokeGeometry(aircraft,version),&tune);
}

/***************************************************************************/

void FlyBySmokeSetInit(ARSMOKECLASS *smokeClass,ARSMOKECLASS *vaporClass,ARSMOKEINST *smokeInst,ARSMOKEINST *vaporInst)
{
	int stp[3];
	BIPOINT bbx[2];
	FLYBY_SMOKE_PLAN plan;

	ArInitSmokeClass(smokeClass);
	ArInitSmokeClass(vaporClass);

	/* The library thins far smoke: every point within 200 m of the eye,
	   every 2nd to 500 m, every 4th beyond. */
	stp[0]=1;
	stp[1]=2;
	stp[2]=4;
	BiSetPoint(&bbx[0],200,200,200);
	BiSetPoint(&bbx[1],500,500,500);
	ArSetSmokeBoundingBox(smokeClass,stp,bbx);
	ArSetSmokeBoundingBox(vaporClass,stp,bbx);

	ArSetSmokeType(smokeClass,ARS_RIBBONSMOKE);
	ArSetSmokeType(vaporClass,ARS_TRAILSMOKE);

	FlyBySmokePlan1997(&plan);
	FlyBySmokeClassPlan(smokeClass,vaporClass,&plan);

	ArInitSmokeInstance(smokeInst,1000,100);
	ArInitSmokeInstance(vaporInst,100,10);
}

void FlyBySmokeClassPlan(ARSMOKECLASS *smokeClass,ARSMOKECLASS *vaporClass,const FLYBY_SMOKE_PLAN *plan)
{
	if(plan->layout==FLYBY_SMOKE_LAYOUT_1997)
	{
		ArSetSmokeLife(smokeClass,ARS_RIBBONSMOKE,FLYBY_SMOKE_1997_RIBBON_T0,FLYBY_SMOKE_1997_RIBBON_T1);
		ArSetSmokeLife(vaporClass,ARS_TRAILSMOKE,FLYBY_SMOKE_1997_VAPOR_T0,FLYBY_SMOKE_1997_VAPOR_T1);
		ArSetSmokeWidth(smokeClass,ARS_RIBBONSMOKE,0.0F,FLYBY_SMOKE_WIDEST,FLYBY_SMOKE_GROWTH);
		ArSetSmokeWidth(vaporClass,ARS_TRAILSMOKE,FLYBY_SMOKE_1997_VAPOR_WIDTH,FLYBY_SMOKE_1997_VAPOR_WIDTH,0.0F);
	}
	else
	{
		/* The ribbon's life and growth (its widths are the plan's, per
		   ribbon: FlyBySmokeDraw); the vapor as wide as the wingspan. */
		ArSetSmokeLife(smokeClass,ARS_RIBBONSMOKE,0.0F,FLYBY_SMOKE_RIBBON_LIFE);
		ArSetSmokeLife(vaporClass,ARS_TRAILSMOKE,0.0F,FLYBY_SMOKE_VAPOR_LIFE);
		ArSetSmokeWidth(smokeClass,ARS_RIBBONSMOKE,plan->w0[0],plan->wMax[0],FLYBY_SMOKE_GROWTH);
		ArSetSmokeWidth(vaporClass,ARS_TRAILSMOKE,plan->span,plan->span,0.0F);
	}
}

/***************************************************************************/

/* A point given in the aircraft's model coordinates -> the world, for an
   aircraft flying at pos. The only place where the smoke code turns a model
   point into a world point (the start of the ribbons and of the vapor);
   Bucket 15 adds the rotation point here. */
static void FlyBySmokeModelToWorld(BIPOINT *world,const BIPOINT *model,const BIPOSATT *pos)
{
	BIPOSATT at;
	BIAXIS axs;
	BIPOINT off;
	at=*pos;
	BiMakeAxis(&axs,&at);
	BiRotFastLtoG(&off,model,&axs.t);
	BiAddPoint(world,&at.p,&off);
}

void FlyBySmokeLay(const FLYBY_SMOKE_PLAN *plan,ARSMOKEINST *inst,int vapor,const BIPOSATT *pos,real t)
{
	BIPOSATT at;
	at=*pos;
	if(plan->layout!=FLYBY_SMOKE_LAYOUT_1997)
	{
		/* The place where the trail begins, carried with the aircraft. */
		FlyBySmokeModelToWorld(&at.p,(vapor!=0 ? &plan->vapor : &plan->start),pos);
	}
	ArAppendSmokeNode(inst,&at,t);
}

/***************************************************************************/
/* The ribbons, drawn the way the library draws one (asmoke.c,
   ArInsSmokeTips and ArInsRibbonSmoke: the same thinning with distance,
   life, color, width rule and corner order), for all of an aircraft's
   ribbons at once. */

/* asmoke.c ArInsSmokeStep: every point near the eye, every 2nd or 4th further out. */
static int FlyBySmokeStep(const BIPOINT *ndp,const BIPOINT *eye,const ARSMOKECLASS *cla)
{
	int i;
	BIPOINT dif;
	dif.x=BiAbs(eye->x-ndp->x);
	dif.y=BiAbs(eye->y-ndp->y);
	dif.z=BiAbs(eye->z-ndp->z);
	for(i=0; i<2; i++)
	{
		if(dif.x<cla->bbx[i].x && dif.y<cla->bbx[i].y && dif.z<cla->bbx[i].z)
		{
			break;
		}
	}
	return cla->stp[i];
}

/* asmoke.c ArGetCurrentSmokeColor (in signed numbers: the library's
   unsigned difference would go wrong for a color that gets darker; the
   screensaver's start and end colors are the same). */
static void FlyBySmokeColor(BICOLOR *c,const ARSMOKEATTR *att,real rt)
{
	if(rt<att->tc)
	{
		c->r=(unsigned)((int)att->inic.r+(int)((real)((int)att->endc.r-(int)att->inic.r)*rt/att->tc));
		c->g=(unsigned)((int)att->inic.g+(int)((real)((int)att->endc.g-(int)att->inic.g)*rt/att->tc));
		c->b=(unsigned)((int)att->inic.b+(int)((real)((int)att->endc.b-(int)att->inic.b)*rt/att->tc));
	}
	else
	{
		*c=att->endc;
	}
}

/* One four-sided piece between the newer point n and the older point m,
   from left0 to right0 across at n and from left1 to right1 at m, as
   ArInsRibbonSmoke makes its two triangles. */
static void FlyBySmokeQuad(const ARSMOKENODE *n,const ARSMOKENODE *m,real left0,real right0,real left1,real right1,BICOLOR *c)
{
	BIPOINT sq[4],tri[3];
	sq[0].x=n->axs.p.x+n->left.x*right0;
	sq[0].y=n->axs.p.y+n->left.y*right0;
	sq[0].z=n->axs.p.z+n->left.z*right0;
	sq[1].x=n->axs.p.x+n->left.x*left0;
	sq[1].y=n->axs.p.y+n->left.y*left0;
	sq[1].z=n->axs.p.z+n->left.z*left0;
	sq[2].x=m->axs.p.x+m->left.x*right1;
	sq[2].y=m->axs.p.y+m->left.y*right1;
	sq[2].z=m->axs.p.z+m->left.z*right1;
	sq[3].x=m->axs.p.x+m->left.x*left1;
	sq[3].y=m->axs.p.y+m->left.y*left1;
	sq[3].z=m->axs.p.z+m->left.z*left1;

	tri[0]=sq[0];
	tri[1]=sq[1];
	tri[2]=sq[2];
	BiInsPolyg(3,tri,c);
	tri[0]=sq[2];
	tri[1]=sq[1];
	tri[2]=sq[3];
	BiInsPolyg(3,tri,c);
	FlyBySmokeTriangles+=2;
}

/* The ribbons between the newer point n and the older point m. */
static void FlyBySmokePiece(const FLYBY_SMOKE_PLAN *plan,const ARSMOKEATTR *att,const ARSMOKENODE *node,int n,int m,real t)
{
	real rt0,rt1,h0[FLYBY_SMOKE_MAX_RIBBONS],h1[FLYBY_SMOKE_MAX_RIBBONS],turn;
	BICOLOR c;
	int i,j,k,q;

	rt0=t-node[n].t;
	rt1=t-node[m].t;
	if(!(att->t0<=rt0 && rt1<=att->t1))
	{
		return;
	}
	FlyBySmokeColor(&c,att,rt0);
	for(i=0; i<plan->nRibbon; i++)
	{
		h0[i]=BiSmaller(plan->w0[i]+att->dw*rt0,plan->wMax[i])/2.0F;
		h1[i]=BiSmaller(plan->w0[i]+att->dw*rt1,plan->wMax[i])/2.0F;
	}
	if(plan->nRibbon==1 || FlyBySmokeOneByOne!=0)
	{
		for(i=0; i<plan->nRibbon; i++)
		{
			FlyBySmokeQuad(&node[n],&node[m],plan->x[i]-h0[i],plan->x[i]+h0[i],plan->x[i]-h1[i],plan->x[i]+h1[i],&c);
		}
		return;
	}

	/* How fast the wing line turns along this piece (radians a meter). */
	{
		real dl,dp;
		dl=sqrt((node[m].left.x-node[n].left.x)*(node[m].left.x-node[n].left.x)+
		        (node[m].left.y-node[n].left.y)*(node[m].left.y-node[n].left.y)+
		        (node[m].left.z-node[n].left.z)*(node[m].left.z-node[n].left.z));
		dp=sqrt((node[m].axs.p.x-node[n].axs.p.x)*(node[m].axs.p.x-node[n].axs.p.x)+
		        (node[m].axs.p.y-node[n].axs.p.y)*(node[m].axs.p.y-node[n].axs.p.y)+
		        (node[m].axs.p.z-node[n].axs.p.z)*(node[m].axs.p.z-node[n].axs.p.z));
		turn=dl/BiLarger(dp,1.0e-6);
	}

	/* Runs of ribbons (left to right) that touch or overlap at the newer,
	   narrower end overlap all the way to the older end: one piece from the
	   run's leftmost edge to its rightmost. */
	k=0;
	while(k<plan->nRibbon)
	{
		j=k;
		while(j+1<plan->nRibbon && plan->x[j+1]-plan->x[j]<=h0[j]+h0[j+1])
		{
			j++;
		}
		if(j==k)
		{
			FlyBySmokeQuad(&node[n],&node[m],plan->x[k]-h0[k],plan->x[k]+h0[k],plan->x[k]-h1[k],plan->x[k]+h1[k],&c);
		}
		else if(((plan->x[j]+h1[j])-(plan->x[k]-h1[k]))/2.0F*turn>FlyBySmokeTwistTolerance)
		{
			for(q=k; q<=j; q++)   /* rolling: each ribbon follows the twist on its own */
			{
				FlyBySmokeQuad(&node[n],&node[m],plan->x[q]-h0[q],plan->x[q]+h0[q],plan->x[q]-h1[q],plan->x[q]+h1[q],&c);
			}
		}
		else
		{
			real l0=plan->x[k]-h0[k],r0=plan->x[k]+h0[k],l1=plan->x[k]-h1[k],r1=plan->x[k]+h1[k];
			for(q=k+1; q<=j; q++)
			{
				l0=BiSmaller(l0,plan->x[q]-h0[q]);
				r0=BiLarger(r0,plan->x[q]+h0[q]);
				l1=BiSmaller(l1,plan->x[q]-h1[q]);
				r1=BiLarger(r1,plan->x[q]+h1[q]);
			}
			FlyBySmokeQuad(&node[n],&node[m],l0,r0,l1,r1,&c);
		}
		k=j+1;
	}
}

/* asmoke.c ArInsSmokeTips, the ribbon part: one piece of trail from its
   oldest point nEnd to its newest nSta. */
static void FlyBySmokeRibbons(const FLYBY_SMOKE_PLAN *plan,const ARSMOKECLASS *cla,const ARSMOKEINST *inst,int nEnd,int nSta,real t,const BIPOSATT *eye)
{
	int n,m,stp;
	m=nEnd;
	while(m<nSta)
	{
		stp=FlyBySmokeStep(&inst->pth[m].axs.p,&eye->p,cla);
		n=BiSmaller(nSta,m+stp);
		while(n>m && cla->rbn.t0>t-inst->pth[n].t)
		{
			n--;
		}
		if(m<n)
		{
			FlyBySmokePiece(plan,&cla->rbn,inst->pth,n,m,t);
		}
		m+=stp;
	}
}

void FlyBySmokeDraw(const FLYBY_SMOKE_PLAN *plan,ARSMOKECLASS *smokeClass,ARSMOKEINST *smokeInst,
                    ARSMOKECLASS *vaporClass,ARSMOKEINST *vaporInst,real t,BIPOSATT *eye)
{
	if(plan->layout==FLYBY_SMOKE_LAYOUT_1997)
	{
		ArInsSmoke(smokeClass,smokeInst,t,eye);
	}
	else
	{
		int i;
		for(i=0; i<smokeInst->nTip; i++)
		{
			FlyBySmokeRibbons(plan,smokeClass,smokeInst,smokeInst->tip[i*2],smokeInst->tip[i*2+1],t,eye);
		}
	}
	ArInsSmoke(vaporClass,vaporInst,t,eye);
}
