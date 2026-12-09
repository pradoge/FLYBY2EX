#include <stddef.h>
#include <string.h>
#include <math.h>

#include <impulse.h>

#include "maneuver.h"
#include "flown.h"
#include "scene.h"

/* Scenes: see scene.h. The second pilot and the scene loop were proved
   frame for frame against the Bucket 10-0 prototype (dogfights.md). */

/***************************************************************************/
/* The second pilot's handling. */

#define FS_DEG          (YSPI/180.0)
#define FS_AIM_AHEAD    110.0   /* m: FORM aims this far ahead of its spot (or one second of flight, if more) */
#define FS_AIM_TIME     1.2     /* s: FOLLOW aims this far along the other's path past its station (at most at him) */
#define FS_TURN_GAIN    2.0     /* 1/s: turn rate asked per radian the aim point is off the nose */
#define FS_BANK_GAIN    10.0    /* the lift is pointed at: this x the aim error + straight up */
#define FS_ROLL_RATE    150.0   /* deg/s the wanted bank moves */
#define FS_SPEED_GAIN   0.35    /* m/s asked per meter behind the station */
#define FS_SPEED_MIN    55.0    /* m/s */
#define FS_SPEED_MAX    140.0
#define FS_LEAD_MAX     20.0    /* deg: the wanted nose never leads the real nose by more */
#define FS_REACT        0.8     /* s: a follower answers the other's speed changes this late */
#define FS_ALPHA        19.0    /* deg: a chasing pilot pulls to this angle of attack (the scripted moves
                                   stop at 17, the wing stalls at 20): a scripted turn is the tightest the
                                   wing gives, so a follower with the same limit could never close a gap */
#define FS_BRAKE_OVER   4.0     /* m/s over the wanted speed at which the speed brake starts to open */
#define FS_BRAKE_SPAN   10.0    /* m/s more for the brake fully open */
#define FS_AHEAD_MIN    40.0    /* m: FOLLOW's aim point is at least this far ahead */
#define FS_WAIT_AHEAD   20.0    /* m: FOLLOW waits while the other is less than this far ahead ... */
#define FS_WAIT_MAX     4.0     /* s: ... for at most this long ... */
#define FS_WAIT_CLOSING 3.0     /* m/s: ... and only while he closes at least this fast (after the first second) */
#define FS_OVERSHOT     5.0     /* m: FOLLOW ends when the other is this far behind */
#define FS_FAR          1000.0  /* m: aim point for flying straight on */
#define FS_PLACEHOLDER  1.0e7F  /* m: the straight leg that stands for a FOLLOW or FORM step */

/* Smoke as in 1997 while the second pilot flies: smoke while the path bends,
   vapor while it bends or rolls. A piece of smoke and a gap each last at
   least a second: a smoke set keeps only 8 pieces (ARS_MAX_TIP_PER_INST). */
#define FS_SMOKE_ON     6.0     /* deg/s the path bends: smoke starts */
#define FS_SMOKE_OFF    3.0     /* deg/s: smoke stops */
#define FS_SMOKE_HOLD   10      /* frames a piece of smoke or a gap lasts at least */
#define FS_VAPOR_ROLL   30.0    /* deg/s of roll: vapor */
#define FS_VAPOR_HOLD   3       /* frames the vapor stays on after that */

static double FsDot(const double a[3],const double b[3])
{
	return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

static double FsNorm(double a[3])
{
	double l=sqrt(FsDot(a,a));
	if(l>1e-12)
	{
		a[0]/=l;
		a[1]/=l;
		a[2]/=l;
	}
	return l;
}

static void FsCross(double o[3],const double a[3],const double b[3])
{
	o[0]=a[1]*b[2]-a[2]*b[1];
	o[1]=a[2]*b[0]-a[0]*b[2];
	o[2]=a[0]*b[1]-a[1]*b[0];
}

static double FsClamp(double x,double lo,double hi)
{
	return (x<lo ? lo : (x>hi ? hi : x));
}

/* Where aircraft a was at time s (seconds since the scene started), and how
   fast: its path between the frame ends, straight on past the last one and
   straight back before the start. */
static void FsPathAt(const FLYBY_SCENE_FLIGHT *sf,int a,double s,double p[3],double v[3])
{
	double x=s/0.1;
	long i,last=sf->nPath-1;
	int k;

	if(x>=(double)last)
	{
		const double *lp=sf->pathP[a][last%FLYBY_SCENE_HISTORY],*lv=sf->pathV[a][last%FLYBY_SCENE_HISTORY];
		for(k=0; k<3; k++)
		{
			v[k]=lv[k];
			p[k]=lp[k]+v[k]*(s-(double)last*0.1);
		}
		return;
	}
	if(x<=0)
	{
		for(k=0; k<3; k++)
		{
			v[k]=sf->startV[a][k];
			p[k]=sf->startP[a][k]+v[k]*s;
		}
		return;
	}
	i=(long)x;
	if(i<sf->nPath-FLYBY_SCENE_HISTORY)
	{
		i=sf->nPath-FLYBY_SCENE_HISTORY;   /* older than what is kept (FLYBY_SCENE_MAX_BEHIND keeps it from happening) */
		x=(double)i;
	}
	x-=(double)i;
	{
		const double *p0=sf->pathP[a][i%FLYBY_SCENE_HISTORY],*p1=sf->pathP[a][(i+1)%FLYBY_SCENE_HISTORY];
		const double *v0=sf->pathV[a][i%FLYBY_SCENE_HISTORY],*v1=sf->pathV[a][(i+1)%FLYBY_SCENE_HISTORY];
		for(k=0; k<3; k++)
		{
			p[k]=p0[k]+(p1[k]-p0[k])*x;
			v[k]=v0[k]+(v1[k]-v0[k])*x;
		}
	}
}

/* The second pilot's hands: turn the wanted nose toward the point car, bank
   so the lift points there, and ask for the speed vd. */
static void FsSteer(FLYBY_FLOWN *f,double h,const double car[3],double vd)
{
	double d[3],e[3],ax[3],tmp[3],lt[3],r[3],V,c,s,err,cap,rate,l,ph,th;
	int k;

	V=sqrt(FsDot(f->v,f->v));
	for(k=0; k<3; k++)
	{
		d[k]=car[k]-f->p[k];
	}
	FsNorm(d);
	c=FsClamp(FsDot(f->wantNose,d),-1,1);
	err=acos(c);

	/* Turn rate: no more than the wing gives at this speed, easing off near
	   the angle-of-attack limit (as the scripted moves do). */
	cap=146.0*FS_ALPHA*FS_DEG*V/10000.0;
	if(cap<8.0*FS_DEG)
	{
		cap=8.0*FS_DEG;
	}
	rate=FS_TURN_GAIN*err;
	if(rate>cap)
	{
		rate=cap;
	}
	rate*=FsClamp((FS_ALPHA*FS_DEG+4.0*FS_DEG-fabs(f->alpha))/(6.0*FS_DEG),0.1,1.0);

	FsCross(ax,f->wantNose,d);
	l=FsNorm(ax);
	if(l>1e-6 && err>1e-5)
	{
		th=rate*h;
		if(th>err)
		{
			th=err;
		}
		c=cos(th);
		s=sin(th);
		FsCross(tmp,ax,f->wantNose);
		for(k=0; k<3; k++)
		{
			f->wantNose[k]=f->wantNose[k]*c+tmp[k]*s;
		}
		FsNorm(f->wantNose);
	}

	/* The wanted nose stays within reach of the real one. */
	c=FsClamp(FsDot(f->wantNose,f->nose),-1,1);
	if(acos(c)>FS_LEAD_MAX*FS_DEG)
	{
		FsCross(ax,f->nose,f->wantNose);
		if(FsNorm(ax)>1e-6)
		{
			c=cos(FS_LEAD_MAX*FS_DEG);
			s=sin(FS_LEAD_MAX*FS_DEG);
			FsCross(tmp,ax,f->nose);
			for(k=0; k<3; k++)
			{
				f->wantNose[k]=f->nose[k]*c+tmp[k]*s;
			}
			FsNorm(f->wantNose);
		}
	}

	/* Bank: the lift points along the aim error plus straight up. */
	c=FsDot(d,f->wantNose);
	for(k=0; k<3; k++)
	{
		e[k]=d[k]-c*f->wantNose[k];
	}
	lt[0]=FS_BANK_GAIN*e[0];
	lt[1]=FS_BANK_GAIN*e[1]+1.0;
	lt[2]=FS_BANK_GAIN*e[2];
	c=FsDot(lt,f->wantNose);
	for(k=0; k<3; k++)
	{
		lt[k]-=c*f->wantNose[k];
	}
	if(FsNorm(lt)<1e-6)
	{
		lt[0]=0;
		lt[1]=1;
		lt[2]=0;
	}
	c=FsDot(f->wantUp,f->wantNose);
	for(k=0; k<3; k++)
	{
		f->wantUp[k]-=c*f->wantNose[k];
	}
	FsNorm(f->wantUp);
	FsCross(r,f->wantUp,f->wantNose);
	ph=atan2(FsDot(lt,r),FsDot(lt,f->wantUp));
	th=FsClamp(ph,-FS_ROLL_RATE*FS_DEG*h,FS_ROLL_RATE*FS_DEG*h);
	c=cos(th);
	s=sin(th);
	for(k=0; k<3; k++)
	{
		f->wantUp[k]=f->wantUp[k]*c+r[k]*s;
	}
	FsNorm(f->wantUp);

	vd=FsClamp(vd,FS_SPEED_MIN,FS_SPEED_MAX);
	f->speedWant=vd;
	f->thrFix=-1;
	f->brake=FsClamp((V-vd-FS_BRAKE_OVER)/FS_BRAKE_SPAN,0,1);
}

/* A point far ahead on the level heading the pilot wants: flying straight on. */
static void FsStraightOn(const FLYBY_FLOWN *f,const double own[3],double nh[3],double car[3])
{
	int k;
	nh[0]=f->wantNose[0];
	nh[1]=0;
	nh[2]=f->wantNose[2];
	if(FsNorm(nh)<1e-6)
	{
		nh[0]=own[0];
		nh[2]=own[2];
		FsNorm(nh);
	}
	for(k=0; k<3; k++)
	{
		car[k]=f->p[k]+nh[k]*FS_FAR;
	}
}

/* Is t another aircraft of the scene? (A FOLLOW or FORM step that names
   none is a leg of no length.) */
static int FsTargetOk(const FLYBY_SCENE_FLIGHT *sf,int a,int t)
{
	return (t>=0 && t<sf->n && t!=a);
}

/* The second pilot: called by the flight model in every integration step
   (FLYBY_FLOWN.hook). */
static void FsPilot(FLYBY_FLOWN *f,double h)
{
	FLYBY_SCENE_FLIGHT *sf=(FLYBY_SCENE_FLIGHT *)f->hookUser;
	int a=(int)(f-sf->fl),k;
	const FLYBY_SCENE_STEP *m;
	double V,own[3];

	if(f->cur<0 || f->cur>=sf->nPlan[a])
	{
		return;
	}
	m=(f->cur<sf->nReal[a] ? &sf->def->aircraft[a].step[f->cur] : NULL);   /* NULL: flying on after its steps */
	V=sqrt(FsDot(f->v,f->v));
	for(k=0; k<3; k++)
	{
		own[k]=(V>1 ? f->v[k]/V : f->nose[k]);
	}
	sf->mode[a]=FLYBY_SCENE_MODE_OWN;

	if(m!=NULL && m->kind==FLYBY_SCENE_SPEED)
	{
		sf->speedBase[a]=FsClamp((double)m->a,FS_SPEED_MIN,FS_SPEED_MAX);
	}

	if(m!=NULL && (m->kind==FLYBY_SCENE_FOLLOW || m->kind==FLYBY_SCENE_FORM) && FsTargetOk(sf,a,m->target) && f->ahead && f->stunt==0)
	{
		int t=m->target,end=0;
		double tp[3],tv[3],car[3],vd,up[3]={0,1,0},me[3];

		if(!sf->guideOn[a] || sf->guideStep[a]!=f->cur)
		{
			/* The step starts. */
			sf->guideOn[a]=1;
			sf->guideStep[a]=f->cur;
			sf->tGuide[a]=f->t;
			sf->leveling[a]=0;
			sf->waiting[a]=0;
		}
		FsPathAt(sf,t,f->t,tp,tv);

		if(m->kind==FLYBY_SCENE_FOLLOW)
		{
			/* Pursuit. The station is where he was "behind / 100" seconds
			   ago, plus the height. The aim point is a little further along
			   his path (at most at him), and always ahead of this aircraft. */
			double behind=FsClamp((double)m->a,0.0,(double)FLYBY_SCENE_MAX_BEHIND);
			double tau=behind/100.0,des[3],dv[3],tv2[3],tp2[3],Vt,rel[3],c1[3],ahead;
			int q,ok=0;

			FsPathAt(sf,t,f->t-tau,des,dv);
			des[1]+=(double)m->b;
			for(q=0; q<3 && !ok; q++)
			{
				double sq=(q==0 ? f->t-tau+(tau<FS_AIM_TIME ? tau : FS_AIM_TIME) : (q==1 ? f->t : f->t+1.0));
				FsPathAt(sf,t,sq,c1,tp2);
				c1[1]+=(double)m->b;
				for(k=0; k<3; k++)
				{
					rel[k]=c1[k]-f->p[k];
				}
				ahead=FsDot(rel,own);
				if(ahead>=FS_AHEAD_MIN)
				{
					ok=1;
				}
			}
			for(k=0; k<3; k++)
			{
				car[k]=c1[k];
			}

			/* Speed: his speed a moment ago, plus more the farther behind the station. */
			FsPathAt(sf,t,f->t-FS_REACT,tp2,tv2);
			Vt=sqrt(FsDot(tv2,tv2));
			for(k=0; k<3; k++)
			{
				rel[k]=des[k]-f->p[k];
			}
			vd=Vt+FS_SPEED_GAIN*FsDot(rel,own);

			for(k=0; k<3; k++)
			{
				rel[k]=tp[k]-f->p[k];
			}
			if(sf->follows[t]==a && sf->follows[a]==t && sf->tGuide[a]<sf->tGuide[t])
			{
				end=1;   /* He has started to follow me: the tables are turned, my (older) follow is over. */
			}
			else if(f->t-sf->tGuide[a]<0.05 || sf->waiting[a])
			{
				/* He is not ahead of me yet: straight on and slow until he
				   comes past (for a while, and only while he is catching up). */
				double rv[3];
				for(k=0; k<3; k++)
				{
					rv[k]=tv[k]-f->v[k];
				}
				if(FsDot(rel,own)<FS_WAIT_AHEAD && f->t-sf->tGuide[a]<FS_WAIT_MAX && (FsDot(rv,own)>FS_WAIT_CLOSING || f->t-sf->tGuide[a]<1.0))
				{
					double nh[3];
					sf->waiting[a]=1;
					FsStraightOn(f,own,nh,car);
					vd=FS_SPEED_MIN;
				}
				else
				{
					sf->waiting[a]=0;
				}
			}
			else if(FsDot(rel,own)<-FS_OVERSHOT)
			{
				end=1;   /* He is behind me now: overshot. */
				sf->overshot[a]=1;
			}
			sf->mode[a]=FLYBY_SCENE_MODE_FOLLOW;
		}
		else
		{
			/* Formation: a spot fixed to his level heading. The aim point is
			   ahead of the spot along his heading and never behind this
			   aircraft, so dropping back is done with speed, not by turning. */
			double vth[3],rth[3],st[3],along,Vt,L;

			vth[0]=tv[0];
			vth[1]=0;
			vth[2]=tv[2];
			if(FsNorm(vth)<1e-6)
			{
				vth[0]=own[0];
				vth[1]=0;
				vth[2]=own[2];
				FsNorm(vth);
			}
			FsCross(rth,up,vth);
			FsNorm(rth);
			Vt=sqrt(FsDot(tv,tv));
			for(k=0; k<3; k++)
			{
				st[k]=tp[k]-(double)m->a*vth[k]+(double)m->b*rth[k]+(double)m->c*up[k];
			}
			for(k=0; k<3; k++)
			{
				me[k]=st[k]-f->p[k];
			}
			along=FsDot(me,vth);
			L=(V*1.0>FS_AIM_AHEAD ? V*1.0 : FS_AIM_AHEAD);
			for(k=0; k<3; k++)
			{
				car[k]=st[k]+vth[k]*(along>=0 ? L : L-along);
			}
			car[1]+=tv[1]*1.0;   /* he is climbing or sinking: so am I */
			vd=Vt+FS_SPEED_GAIN*along;
			sf->mode[a]=FLYBY_SCENE_MODE_FORM;
		}

		if(m->seconds>0 && f->t-sf->tGuide[a]>=(double)m->seconds)
		{
			end=1;
		}
		FsSteer(f,h,car,vd);
		if(end)
		{
			f->aheadLeft=0;   /* the placeholder leg is over: on to the next step */
			sf->guideOn[a]=0;
			sf->leveling[a]=1;
		}
		return;
	}

	sf->guideOn[a]=0;
	if(f->stunt!=0 || f->nMove>0)
	{
		sf->leveling[a]=0;
		if(f->stunt!=0)
		{
			return;
		}
	}
	if(sf->leveling[a] && f->ahead)
	{
		/* After a FOLLOW or FORM: wings level, nose to the horizon. */
		double car[3],nh[3];
		FsStraightOn(f,own,nh,car);
		FsSteer(f,h,car,sf->speedBase[a]);
		sf->mode[a]=FLYBY_SCENE_MODE_LEVEL;
		if(fabs(f->wantNose[1])<0.002 && f->wantUp[1]>0.99995)
		{
			sf->leveling[a]=0;
			f->wantNose[0]=nh[0];
			f->wantNose[1]=0;
			f->wantNose[2]=nh[2];
			f->wantUp[0]=0;
			f->wantUp[1]=1;
			f->wantUp[2]=0;
		}
		return;
	}

	/* Its own steps: hold the speed set by SPEED. */
	f->speedWant=sf->speedBase[a];
	f->brake=FsClamp((V-sf->speedBase[a]-FS_BRAKE_OVER)/FS_BRAKE_SPAN,0,1);
}

/***************************************************************************/
/* The scene loop. */

static int FsEndOn(const FLYBY_SCENE_DEF *def,int n);

int FlyBySceneFlightStep(const FLYBY_SCENE_FLIGHT *sf,int a)
{
	int cur=sf->fl[a].cur;
	return (cur<sf->nReal[a] ? cur : sf->nReal[a]-1);
}

void FlyBySceneFlightBegin(FLYBY_SCENE_FLIGHT *sf,const FLYBY_SCENE_DEF *def,const BIPOSATT *lead)
{
	int a,i,k;

	sf->def=def;
	sf->n=(def->nAircraft<FLYBY_SCENE_MAX_AIRCRAFT ? def->nAircraft : FLYBY_SCENE_MAX_AIRCRAFT);
	sf->frame=0;
	sf->mainJet=0;
	sf->mainBefore=0;
	sf->mainSince=-FLYBY_SCENE_MAX_FRAMES;
	for(a=0; a<sf->n; a++)
	{
		const FLYBY_SCENE_PART *part=&def->aircraft[a];
		BIVECTOR off;
		FLYBY_STEP *s;

		/* The flight model's steps: FOLLOW and FORM are long straight legs
		   the second pilot ends, SPEED a leg of no length. */
		sf->nReal[a]=(part->nStep<FLYBY_SCENE_MAX_STEPS ? part->nStep : FLYBY_SCENE_MAX_STEPS);
		for(i=0; i<sf->nReal[a]; i++)
		{
			s=&sf->plan[a][i];
			if(part->step[i].kind==FLYBY_SCENE_NATIVE)
			{
				*s=part->step[i].step;
			}
			else
			{
				s->op=FLYBY_STEP_AHEAD;
				s->dist=((part->step[i].kind==FLYBY_SCENE_SPEED || !FsTargetOk(sf,a,part->step[i].target)) ? 0.0F : FS_PLACEHOLDER);
				s->angle=0;
				s->sgn=1;
				s->rate=0.0F;
				s->size=0.0F;
			}
		}
		sf->nPlan[a]=sf->nReal[a];
		if(a!=FsEndOn(def,sf->n))
		{
			/* Flies on until the scene ends. */
			s=&sf->plan[a][sf->nPlan[a]++];
			s->op=FLYBY_STEP_AHEAD;
			s->dist=FS_PLACEHOLDER;
			s->angle=0;
			s->sgn=1;
			s->rate=0.0F;
			s->size=0.0F;
		}

		/* Where it starts: from aircraft 0, in aircraft 0's own directions. */
		sf->pos[a]=*lead;
		if(a>0)
		{
			BiSetPoint(&off,part->right,part->up,-part->back);
			BiRotLtoG(&off,&off,&lead->a);
			BiAddPoint(&sf->pos[a].p,&sf->pos[a].p,&off);
			sf->pos[a].a.h+=part->heading;
		}

		FlyByFlownBegin(&sf->fl[a],sf->plan[a],sf->nPlan[a],&sf->pos[a]);
		sf->fl[a].hook=FsPilot;
		sf->fl[a].hookUser=sf;

		sf->speedBase[a]=100;
		sf->tGuide[a]=0;
		sf->guideOn[a]=0;
		sf->guideStep[a]=-1;
		sf->leveling[a]=0;
		sf->waiting[a]=0;
		sf->follows[a]=-1;
		sf->overshot[a]=0;
		sf->mode[a]=FLYBY_SCENE_MODE_OWN;
		for(k=0; k<3; k++)
		{
			sf->startP[a][k]=sf->fl[a].p[k];
			sf->startV[a][k]=sf->fl[a].v[k];
			sf->pathP[a][0][k]=sf->fl[a].p[k];
			sf->pathV[a][0][k]=sf->fl[a].v[k];
		}

		sf->smoke[a]=(part->smokeAlways!=0 ? (FLYBY_SMOKE|FLYBY_VAPOR) : 0);
		sf->smokeOn[a]=0;
		sf->smokeSince[a]=99;
		sf->vaporHold[a]=0;
		sf->before[a]=sf->pos[a];
		sf->before2[a]=sf->pos[a];
	}
	sf->nPath=1;
}

/* The aircraft whose steps end the scene. */
static int FsEndOn(const FLYBY_SCENE_DEF *def,int n)
{
	return ((def->endOn>=0 && def->endOn<n) ? def->endOn : 0);
}

int FlyBySceneFlightActive(const FLYBY_SCENE_FLIGHT *sf)
{
	if(sf->frame+1>=FLYBY_SCENE_MAX_FRAMES)
	{
		return BI_FALSE;
	}
	return FlyByFlownActive(&sf->fl[FsEndOn(sf->def,sf->n)]);
}

/* Smoke for the frame just flown (1997 style). */
static int FsSmoke(FLYBY_SCENE_FLIGHT *sf,int a)
{
	const FLYBY_SCENE_PART *part=&sf->def->aircraft[a];
	int c=sf->fl[a].cur,flags=0,guided;
	double w=0,rr;
	long db;

	guided=(sf->mode[a]!=FLYBY_SCENE_MODE_OWN || (c>=0 && c<sf->nReal[a] && part->step[c].kind>=FLYBY_SCENE_FOLLOW));

	/* How fast it rolls and how fast its path bends, deg/s. */
	db=(long)((short)(sf->pos[a].a.b-sf->before[a].a.b));
	rr=fabs((double)db*360.0/65536.0)/0.1;
	if(sf->frame>=2)
	{
		double v0[3],v1[3];
		v0[0]=sf->before[a].p.x-sf->before2[a].p.x;
		v0[1]=sf->before[a].p.y-sf->before2[a].p.y;
		v0[2]=sf->before[a].p.z-sf->before2[a].p.z;
		v1[0]=sf->pos[a].p.x-sf->before[a].p.x;
		v1[1]=sf->pos[a].p.y-sf->before[a].p.y;
		v1[2]=sf->pos[a].p.z-sf->before[a].p.z;
		if(FsNorm(v0)>1e-6 && FsNorm(v1)>1e-6)
		{
			w=acos(FsClamp(FsDot(v0,v1),-1,1))/FS_DEG/0.1;
		}
	}

	if(guided)
	{
		sf->smokeSince[a]++;
		if(!sf->smokeOn[a] && w>=FS_SMOKE_ON && sf->smokeSince[a]>=FS_SMOKE_HOLD)
		{
			sf->smokeOn[a]=1;
			sf->smokeSince[a]=0;
		}
		else if(sf->smokeOn[a] && w<=FS_SMOKE_OFF && sf->smokeSince[a]>=FS_SMOKE_HOLD)
		{
			sf->smokeOn[a]=0;
			sf->smokeSince[a]=0;
		}
		if(sf->smokeOn[a] || rr>=FS_VAPOR_ROLL)
		{
			sf->vaporHold[a]=FS_VAPOR_HOLD;
		}
		else if(sf->vaporHold[a]>0)
		{
			sf->vaporHold[a]--;
		}
		flags=(sf->smokeOn[a] ? FLYBY_SMOKE : 0)|((sf->smokeOn[a] || sf->vaporHold[a]>0) ? FLYBY_VAPOR : 0);
	}
	else
	{
		sf->smokeOn[a]=0;
		sf->smokeSince[a]=99;
		sf->vaporHold[a]=0;
		if(c>=0 && c<sf->nReal[a] && part->step[c].kind==FLYBY_SCENE_NATIVE)
		{
			flags=FlyBySmokeOf(&sf->plan[a][c])&(FLYBY_SMOKE|FLYBY_VAPOR);
		}
	}
	return flags;
}

void FlyBySceneFlightFrame(FLYBY_SCENE_FLIGHT *sf)
{
	int a,k,main;
	long at=sf->nPath%FLYBY_SCENE_HISTORY;

	for(a=0; a<sf->n; a++)
	{
		sf->before2[a]=sf->before[a];
		sf->before[a]=sf->pos[a];
		sf->overshot[a]=0;
	}

	/* Every aircraft flies the frame seeing the others as they were at its start. */
	for(a=0; a<sf->n; a++)
	{
		FlyByFlownFrame(&sf->fl[a],&sf->pos[a],FLYBY_FRAME_TIME);
	}
	for(a=0; a<sf->n; a++)
	{
		for(k=0; k<3; k++)
		{
			sf->pathP[a][at][k]=sf->fl[a].p[k];
			sf->pathV[a][at][k]=sf->fl[a].v[k];
		}
	}
	for(a=0; a<sf->n; a++)
	{
		const FLYBY_SCENE_PART *part=&sf->def->aircraft[a];
		int c=sf->fl[a].cur;
		sf->follows[a]=((sf->mode[a]==FLYBY_SCENE_MODE_FOLLOW && c>=0 && c<sf->nReal[a] && FsTargetOk(sf,a,part->step[c].target)) ? part->step[c].target : -1);
	}

	/* The main jet: the one being followed (the first aircraft's target if
	   several follow). A follower that has just overshot is in front now and
	   becomes the main jet at once. */
	main=sf->mainJet;
	for(a=sf->n-1; a>=0; a--)
	{
		if(sf->overshot[a])
		{
			main=a;
		}
	}
	for(a=sf->n-1; a>=0; a--)
	{
		int c=sf->fl[a].cur;
		if((sf->mode[a]==FLYBY_SCENE_MODE_FOLLOW || sf->mode[a]==FLYBY_SCENE_MODE_FORM) && c>=0 && c<sf->nReal[a] && FsTargetOk(sf,a,sf->def->aircraft[a].step[c].target))
		{
			main=sf->def->aircraft[a].step[c].target;
		}
	}
	sf->frame++;
	sf->nPath++;
	if(main!=sf->mainJet)
	{
		sf->mainBefore=sf->mainJet;
		sf->mainJet=main;
		sf->mainSince=sf->frame;
	}

	for(a=0; a<sf->n; a++)
	{
		sf->smoke[a]=(sf->def->aircraft[a].smokeAlways!=0 ? (FLYBY_SMOKE|FLYBY_VAPOR) : FsSmoke(sf,a));
	}
}

real FlyBySceneLift(const FLYBY_SCENE_DEF *def,real *lowest)
{
	static FLYBY_SCENE_FLIGHT sf;   /* big: not on the stack */
	BIPOSATT lead;
	real low;
	int a;

	BiSetPoint(&lead.p,0,def->startHeight,def->startDist);
	lead.a.h=0x8000;
	lead.a.p=0;
	lead.a.b=0;
	FlyBySceneFlightBegin(&sf,def,&lead);
	low=sf.pos[0].p.y;
	for(a=0; a<sf.n; a++)
	{
		if(sf.pos[a].p.y<low)
		{
			low=sf.pos[a].p.y;
		}
	}
	while(FlyBySceneFlightActive(&sf)==BI_TRUE)
	{
		FlyBySceneFlightFrame(&sf);
		for(a=0; a<sf.n; a++)
		{
			if(sf.pos[a].p.y<low)
			{
				low=sf.pos[a].p.y;
			}
		}
	}
	if(lowest!=NULL)
	{
		*lowest=low;
	}
	return (low<FLYBY_SCENE_CLEARANCE ? FLYBY_SCENE_CLEARANCE-low : 0.0F);
}

/***************************************************************************/
/* The built-in scenes. All hidden until approved (user, 2026-11-27).
   Angles are in angle units (0x10000 = 360 degrees) as in maneuver_table.h;
   the degrees are in the notes. */

#define FS_NONE              -1,0.0F,0.0F,0.0F,0.0F
#define S_AHEAD(m)           {FLYBY_SCENE_NATIVE,{FLYBY_STEP_AHEAD,(real)(m),0,1,0.0F,0.0F},FS_NONE}
#define S_BANK(units,sign)   {FLYBY_SCENE_NATIVE,{FLYBY_STEP_BANK,0.0F,(units),(sign),0.0F,0.0F},FS_NONE}
#define S_TURN(units,sign)   {FLYBY_SCENE_NATIVE,{FLYBY_STEP_TURN,0.0F,(units),(sign),0.0F,0.0F},FS_NONE}
#define S_COBRA(units)       {FLYBY_SCENE_NATIVE,{FLYBY_STEP_COBRA,0.0F,(units),1,0.0F,0.0F},FS_NONE}
#define S_SPEED(v)           {FLYBY_SCENE_SPEED,{FLYBY_STEP_AHEAD,0.0F,0,1,0.0F,0.0F},-1,(real)(v),0.0F,0.0F,0.0F}
#define S_FOLLOW(t,behind,above,sec)     {FLYBY_SCENE_FOLLOW,{FLYBY_STEP_AHEAD,0.0F,0,1,0.0F,0.0F},(t),(real)(behind),(real)(above),0.0F,(real)(sec)}
#define S_FORM(t,back,right,above,sec)   {FLYBY_SCENE_FORM,{FLYBY_STEP_AHEAD,0.0F,0,1,0.0F,0.0F},(t),(real)(back),(real)(right),(real)(above),(real)(sec)}
#define FS_COUNT(x)          ((int)(sizeof(x)/sizeof((x)[0])))
/* An aircraft's step count in the table. More than FLYBY_SCENE_MAX_STEPS
   steps stop the build where the count is used (Visual C++: error C2118,
   "negative subscript"): raise FLYBY_SCENE_MAX_STEPS (scene.h). */
#define FS_STEPS(x)          (FS_COUNT(x)+0*(int)sizeof(char[FS_COUNT(x)<=FLYBY_SCENE_MAX_STEPS ? 1 : -1]))

/* CHASE. The defender flies a full circle to the left beside the field
   center, reverses over the center and flies a half circle to the right.
   The attacker has one step: follow. */
static const FLYBY_SCENE_STEP FsChaseDefender[]=
{
	S_AHEAD(470),
	S_BANK(13653,1),     /* 75 deg left */
	S_TURN(65536,1),     /* 360 deg left */
	S_BANK(27307,-1),    /* 150 deg right */
	S_TURN(32768,-1),    /* 180 deg right */
	S_BANK(13653,1),     /* 75 deg left */
	S_AHEAD(150)
};
static const FLYBY_SCENE_STEP FsChaseAttacker[]=
{
	S_FOLLOW(0,120,8,0)
};

/* COBRA_SWAP. The Su-27 is ahead and the F-14 follows it. The Su-27 flies a
   cobra, the F-14 overshoots overhead and breaks left, and the Su-27 follows
   the F-14: the roles swap. */
static const FLYBY_SCENE_STEP FsSwapSu27[]=
{
	S_AHEAD(300),
	S_COBRA(21845),      /* 120 deg */
	S_FOLLOW(1,120,-8,0)
};
static const FLYBY_SCENE_STEP FsSwapF14[]=
{
	S_FOLLOW(0,110,25,0),
	S_SPEED(85),
	S_AHEAD(120),
	S_BANK(12743,1),     /* 70 deg left */
	S_TURN(36409,1),     /* 200 deg left */
	S_BANK(12743,-1),    /* 70 deg right */
	S_AHEAD(350)
};

/* ESCORT. The bomber flies straight on, a little slower. Two escorts join
   on its wings, fly with it, then break away outward. */
static const FLYBY_SCENE_STEP FsEscortBomber[]=
{
	S_SPEED(90),
	S_AHEAD(3000)
};
static const FLYBY_SCENE_STEP FsEscortRight[]=
{
	S_FORM(0,22,42,2,13),
	S_BANK(10923,-1),    /* 60 deg right */
	S_TURN(14564,-1),    /* 80 deg right */
	S_BANK(10923,1),     /* 60 deg left */
	S_AHEAD(250)
};
static const FLYBY_SCENE_STEP FsEscortLeft[]=
{
	S_FORM(0,22,-42,2,14),
	S_BANK(10923,1),     /* 60 deg left */
	S_TURN(14564,1),     /* 80 deg left */
	S_BANK(10923,-1),    /* 60 deg right */
	S_AHEAD(400)
};

/* key, name, show, start height, start distance, camera from - to, ends on,
   aircraft: name, lineup key, version, back, right, up, heading, smoke
   always, steps. The camera distance is set per scene (user, 2026-11-27). */
const FLYBY_SCENE_DEF FlyBySceneTable[]=
{
	{"CHASE","Tail chase: full circle and reversal",0,150.0F,500.0F,50.0F,199.0F,0,2,
		{
			{"Defender","F14",0,0.0F,0.0F,0.0F,0,0,FS_STEPS(FsChaseDefender),FsChaseDefender},
			{"Attacker","SU27",0,220.0F,30.0F,10.0F,0,0,FS_STEPS(FsChaseAttacker),FsChaseAttacker}
		}
	},
	{"COBRA_SWAP","Cobra overshoot: the roles swap",0,150.0F,500.0F,50.0F,199.0F,1,2,
		{
			{"Su-27","SU27",0,0.0F,0.0F,0.0F,0,0,FS_STEPS(FsSwapSu27),FsSwapSu27},
			{"F-14","F14",0,200.0F,0.0F,25.0F,0,0,FS_STEPS(FsSwapF14),FsSwapF14}
		}
	},
	{"ESCORT","Bomber with two escorts",0,150.0F,850.0F,150.0F,300.0F,1,3,
		{
			{"Bomber","B2",0,0.0F,0.0F,0.0F,0,0,FS_STEPS(FsEscortBomber),FsEscortBomber},
			{"Escort 1","SU27",0,170.0F,90.0F,25.0F,0,0,FS_STEPS(FsEscortRight),FsEscortRight},
			{"Escort 2","SU27",0,200.0F,-110.0F,-20.0F,0,0,FS_STEPS(FsEscortLeft),FsEscortLeft}
		}
	}
};
const int FlyByNumScene=FS_COUNT(FlyBySceneTable);

/* The table must fit FLYBY_SCENE_MAX_BUILTIN (scene.h): the list of scenes
   (scenelayer.h) has room for that many built-in ones. If the build stops
   on the next line (Visual C++: error C2118, "negative subscript"), the
   table has outgrown it: raise FLYBY_SCENE_MAX_BUILTIN. */
typedef char FlyBySceneTableFits[sizeof(FlyBySceneTable)/sizeof(FlyBySceneTable[0])<=FLYBY_SCENE_MAX_BUILTIN ? 1 : -1];

const FLYBY_SCENE_DEF *FlyBySceneFind(const char *key)
{
	int i;
	for(i=0; i<FlyByNumScene; i++)
	{
		if(strcmp(FlyBySceneTable[i].key,key)==0)
		{
			return &FlyBySceneTable[i];
		}
	}
	return NULL;
}
