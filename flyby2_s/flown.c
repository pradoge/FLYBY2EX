/* FLYBY2 flown maneuvers (Bucket 13): a small built-in flight simulator
   that flies a maneuver's steps live. See flown.h.

   Units: meters, seconds, radians inside (degrees in the constants where
   noted); 0.1 s per frame in FLYBY2, flown in FLYBY_FLOWN_SUBSTEP steps.
   Directions are world vectors as in BIPOINT (x right, y up, z ahead at
   heading 0). Model coordinates: nose +z, up +y, pilot's right +x. */

#include <stdio.h>
#include <math.h>
#include <impulse.h>

#include "maneuver.h"
#include "flown.h"

#define DEG (YSPI/180.0)

/* Constants. A tuning build (FLYBY_FLOWN_TUNING, workspace tools only)
   makes them variables so the track tools can scan values. */
#ifdef FLYBY_FLOWN_TUNING
#define FW_PARAM(name,value) static double name=value;
#else
#define FW_PARAM(name,value) static const double name=value;
#endif

/* Lift, drag and thrust: YS Flight's F-22 at 22 t, worked out at
   100 m/s (FLYBY_SPEED). Accelerations in m/s^2. */
FW_PARAM(FwKL     ,146.0)   /* lift per radian of angle of attack at 100 m/s */
FW_PARAM(FwAc     , 20.0)   /* deg: the wing stalls past this angle of attack */
FW_PARAM(FwFlat   ,  3.0)   /* deg: lift stays flat this far past the stall, then falls away (YS FLATCLR) */
FW_PARAM(FwAlim   , 17.0)   /* deg: the pilot's normal angle-of-attack limit in a pull */
FW_PARAM(FwKY     , 80.0)   /* side force per radian of sideslip */
FW_PARAM(FwD0     ,  0.9)   /* drag, clean */
FW_PARAM(FwDi     ,122.0)   /* drag from lift, per (angle of attack in radians)^2: YS Flight's CdConst with the flap and gear
                               drag of its landing reference divided out (user chose it over 272, 2026-11-27) */
FW_PARAM(FwDa     ,133.0)   /* flat-plate drag past the stall */
FW_PARAM(FwDb     , 12.0)   /* speed brake */
FW_PARAM(FwTmax   , 16.0)   /* full afterburner */
FW_PARAM(FwSpool  ,  0.8)   /* s: engine spool time */
FW_PARAM(FwG      ,  9.8)   /* gravity */
FW_PARAM(FwTrimLo , 35.0)   /* m/s: below this, gravity bends the path fully */
FW_PARAM(FwTrimHi , 90.0)   /* m/s: above this, the pilot holds the line against gravity */
FW_PARAM(FwBrakeOn,150.0)   /* m/s: faster than this the pilot opens the speed brake (steep dives in your own plans) */
FW_PARAM(FwBrakeFull,20.0)  /* m/s: fully open this much faster */

/* The pilot */
FW_PARAM(FwRamp   ,  0.5)   /* s: each move eases in and out over this */
FW_PARAM(FwKp     ,  1.5)   /* attitude hold: rate asked per radian of attitude error, 1/s */
FW_PARAM(FwTauP   , 0.25)   /* s: pitch rate lag in a post-stall pull */
FW_PARAM(FwTauR   , 0.30)   /* s: roll rate lag (YS CROLLMAN 3) */
FW_PARAM(FwHand   ,  1.5)   /* s: the pilot takes control back gradually over this */

/* The airframe's rotation (YS Flight's laws). Pitch and yaw answer like a
   spring and damper on angle of attack and sideslip; control strength
   scales with dynamic pressure; without control the nose weathercocks
   into the airflow; rotation keeps its momentum, damped by the air. */
FW_PARAM(FwKP     ,  8.0)   /* pitch spring (YS CPITMANE) */
FW_PARAM(FwBP     ,  3.0)   /* pitch damper (YS CPITSTAB 2, softened) */
FW_PARAM(FwKYs    ,  5.0)   /* yaw spring (YS CYAWMANE) */
FW_PARAM(FwBY     ,  3.0)   /* yaw damper (YS CYAWSTAB) */
FW_PARAM(FwAmax   , 20.0)   /* deg: most angle of attack the elevator asks for (YS MXIPTAOA) */
FW_PARAM(FwSSA    ,  5.0)   /* deg: most sideslip the rudder asks for (YS MXIPTSSA) */
FW_PARAM(FwQfull  , 0.38)   /* dynamic pressure (1 = 100 m/s) for full control: about 62 m/s */
FW_PARAM(FwKwP    ,  8.0)   /* weathercock stiffness in pitch at 100 m/s, 1/s^2 */
FW_PARAM(FwKwY    ,  6.0)   /* weathercock stiffness in yaw at 100 m/s, 1/s^2 */
FW_PARAM(FwKd     ,  3.0)   /* air damping of rotation at 100 m/s, 1/s */
FW_PARAM(FwKr     ,  3.3)   /* rudder kick: yaw acceleration at 100 m/s, rad/s^2 */
FW_PARAM(FwKsplit ,  2.2)   /* split throttles: yaw acceleration, rad/s^2 (engines, so at any speed) */
FW_PARAM(FwKdih   ,  2.0)   /* roll into a sideslip */

/* Thrust vectoring: direct rate control when slow and with the throttle
   up (YS: full below 100 kt, none above 180 kt, up to 90 deg/s). */
FW_PARAM(FwPsm1   , 51.0)   /* m/s: full below this */
FW_PARAM(FwPsm2   , 93.0)   /* m/s: none above this */
FW_PARAM(FwPsmRate, 90.0)   /* deg/s: fastest rotation */
FW_PARAM(FwKpsm   ,  2.5)   /* gain (YS uses 8, which snatches) */
FW_PARAM(FwPsmT1  , 0.15)   /* throttle (fraction of full) where it starts to work (YS 0.2) */
FW_PARAM(FwPsmT2  , 0.50)   /* throttle where it works fully (YS 0.8) */

/* Pilot scripts */
FW_PARAM(FwAligned , 0.906) /* "nose along the path": cosine of 25 deg */
FW_PARAM(FwTakeBack, 28.0)  /* m/s: falling, the pilot takes it back from this speed */
FW_PARAM(FwHammerRud,38.0)  /* m/s: Hammerhead: full rudder at this speed up the line */
FW_PARAM(FwHammerOut,60.0)  /* m/s: Hammerhead: done diving at this speed */
FW_PARAM(FwPiroBrake,35.0)  /* m/s: Pirouette: the auto-throttle aims for this in the climb */
FW_PARAM(FwPiroSplit,50.0)  /* m/s: Pirouette: split the throttles at this speed */
FW_PARAM(FwPiroYaw ,170.0)  /* deg: Pirouette: throttles matched after this much yaw */
FW_PARAM(FwPiroOut , 40.0)  /* m/s: Pirouette: the pilot takes it back from this speed */
FW_PARAM(FwCobraThr, 45.0)  /* m/s: Cobra, Cobra spin: the auto-throttle aims for this in the pull */
FW_PARAM(FwCobraTau, 0.6)   /* s: Cobra pull eases in over this */
FW_PARAM(FwCobraIdle,3.0)   /* thrust in the Cobra pull, m/s^2 */
FW_PARAM(FwSpinThr , 10.0)  /* thrust in the Cobra spin's yaw, m/s^2 */
FW_PARAM(FwSpinTau , 0.8)   /* s: Cobra spin yaw eases in over this */
FW_PARAM(FwStopped ,  3.0)  /* m/s: Bell: it has stopped climbing */
FW_PARAM(FwBellPush, 0.9)   /* Bell: stick push, rad/s^2 */
FW_PARAM(FwBellPushT,0.8)   /* s: Bell: how long the push lasts */
FW_PARAM(FwRecRate , 45.0)  /* deg/s: pull onto the entry line in a recovery */
FW_PARAM(FwBarrelTilt,8.0)  /* deg: the barrel roll's axis is raised mid-roll so it comes out at its entry height */

/* Falling leaf: idle and brake with the nose high until slow and sinking;
   then each swing is a drop (wing and nose down to one side, low power)
   and a catch (nose back up, wings level, the engines holding it up).
   Sides alternate; a dive ends it. */
FW_PARAM(FwLeafUp  , 65.0)  /* deg: nose-high attitude */
FW_PARAM(FwLeafDown,-45.0)  /* deg: nose in the drop */
FW_PARAM(FwLeafBank, 65.0)  /* deg: bank in the drop */
FW_PARAM(FwLeafExit,-60.0)  /* deg: nose in the dive out (the LEAF step ends 60 deg nose-down) */
FW_PARAM(FwLeafThr , 13.0)  /* thrust with the nose high, m/s^2 */
FW_PARAM(FwLeafThrDn,5.0)   /* thrust in the drop, m/s^2 */
FW_PARAM(FwLeafSink, 14.0)  /* m/s: the first drop waits until it sinks this fast */
FW_PARAM(FwLeafSlew,  1.8)  /* s: time to move between attitudes (at the normal rate) */
FW_PARAM(FwLeafWait,  0.4)  /* s: longest wait after an attitude change */
FW_PARAM(FwLeafLo  ,  0.6)  /* drop when slower than this times the 1 g stall speed */
FW_PARAM(FwLeafHi  , 1.25)  /* catch when faster than this times the 1 g stall speed */
FW_PARAM(FwLeafDone, 60.0)  /* m/s: the dive out ends at this speed */
FW_PARAM(FwLeafFast,  1.6)  /* faster than this times the 1 g stall speed during the swings: idle and brake */
FW_PARAM(FwLeafTsMin, 0.5)  /* the step's rate scales the swing time, but only between these */
FW_PARAM(FwLeafTsMax, 2.0)  /* multiples of the normal time (slow swings would climb away on the engines) */

#ifdef FLYBY_FLOWN_TUNING
#define FW_TUNE(name) {#name,&name},
FLYBY_FLOWNTUNE FlyByFlownTune[]=
{
	FW_TUNE(FwBrakeOn) FW_TUNE(FwBrakeFull) FW_TUNE(FwLeafFast) FW_TUNE(FwLeafTsMin) FW_TUNE(FwLeafTsMax)
	FW_TUNE(FwKL) FW_TUNE(FwAc) FW_TUNE(FwFlat) FW_TUNE(FwAlim) FW_TUNE(FwKY) FW_TUNE(FwD0) FW_TUNE(FwDi)
	FW_TUNE(FwDa) FW_TUNE(FwDb) FW_TUNE(FwTmax) FW_TUNE(FwSpool) FW_TUNE(FwG) FW_TUNE(FwTrimLo) FW_TUNE(FwTrimHi)
	FW_TUNE(FwRamp) FW_TUNE(FwKp) FW_TUNE(FwTauP) FW_TUNE(FwTauR) FW_TUNE(FwHand)
	FW_TUNE(FwKP) FW_TUNE(FwBP) FW_TUNE(FwKYs) FW_TUNE(FwBY) FW_TUNE(FwAmax) FW_TUNE(FwSSA) FW_TUNE(FwQfull)
	FW_TUNE(FwKwP) FW_TUNE(FwKwY) FW_TUNE(FwKd) FW_TUNE(FwKr) FW_TUNE(FwKsplit) FW_TUNE(FwKdih)
	FW_TUNE(FwPsm1) FW_TUNE(FwPsm2) FW_TUNE(FwPsmRate) FW_TUNE(FwKpsm) FW_TUNE(FwPsmT1) FW_TUNE(FwPsmT2)
	FW_TUNE(FwAligned) FW_TUNE(FwTakeBack) FW_TUNE(FwHammerRud) FW_TUNE(FwHammerOut) FW_TUNE(FwPiroBrake)
	FW_TUNE(FwPiroSplit) FW_TUNE(FwPiroYaw) FW_TUNE(FwPiroOut) FW_TUNE(FwCobraThr) FW_TUNE(FwCobraTau)
	FW_TUNE(FwCobraIdle) FW_TUNE(FwSpinThr) FW_TUNE(FwSpinTau) FW_TUNE(FwStopped) FW_TUNE(FwBellPush)
	FW_TUNE(FwBellPushT) FW_TUNE(FwRecRate) FW_TUNE(FwBarrelTilt)
	FW_TUNE(FwLeafUp) FW_TUNE(FwLeafDown) FW_TUNE(FwLeafBank) FW_TUNE(FwLeafExit) FW_TUNE(FwLeafThr)
	FW_TUNE(FwLeafThrDn) FW_TUNE(FwLeafSink) FW_TUNE(FwLeafSlew) FW_TUNE(FwLeafWait) FW_TUNE(FwLeafLo)
	FW_TUNE(FwLeafHi) FW_TUNE(FwLeafDone)
	{NULL,NULL}
};
#endif


/* Vector helpers */
static double Dot(const double *a,const double *b)
{
	return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
static void Cross(double *o,const double *a,const double *b)
{
	o[0]=a[1]*b[2]-a[2]*b[1];
	o[1]=a[2]*b[0]-a[0]*b[2];
	o[2]=a[0]*b[1]-a[1]*b[0];
}
static double Normalize(double *a)
{
	double l;
	l=sqrt(Dot(a,a));
	if(l>1e-12)
	{
		a[0]/=l;
		a[1]/=l;
		a[2]/=l;
	}
	return l;
}
static double Clamp(double x,double lo,double hi)
{
	return (x<lo ? lo : (x>hi ? hi : x));
}
static double Min(double a,double b)
{
	return (a<b ? a : b);
}
static double Ease(double u)
{
	u=Clamp(u,0.0,1.0);
	return u*u*(3.0-2.0*u);
}

/* Turn an attitude (nose, up): pitch up dp, yaw right dy, roll right dr
   (radians), then make it orthonormal again. */
static void Turn(double *n,double *u,double dp,double dy,double dr)
{
	double r[3],c,s,t;
	int i;
	if(dp!=0.0)
	{
		c=cos(dp);
		s=sin(dp);
		for(i=0; i<3; i++)
		{
			t=n[i]*c+u[i]*s;
			u[i]=u[i]*c-n[i]*s;
			n[i]=t;
		}
	}
	if(dy!=0.0)
	{
		Cross(r,u,n);
		c=cos(dy);
		s=sin(dy);
		for(i=0; i<3; i++)
		{
			n[i]=n[i]*c+r[i]*s;
		}
	}
	if(dr!=0.0)
	{
		Cross(r,u,n);
		c=cos(dr);
		s=sin(dr);
		for(i=0; i<3; i++)
		{
			u[i]=u[i]*c+r[i]*s;
		}
	}
	Normalize(n);
	t=Dot(u,n);
	for(i=0; i<3; i++)
	{
		u[i]-=t*n[i];
	}
	Normalize(u);
}

/* Turn a vector about the world's vertical axis (a level turn). */
static void TurnWorldY(double *v,double d)
{
	double c,s,x,z;
	c=cos(d);
	s=sin(d);
	x=v[0];
	z=v[2];
	v[0]=x*c-z*s;
	v[2]=x*s+z*c;
}

/* Lift coefficient (in radians of angle of attack): linear to the stall,
   flat for FwFlat degrees, then falling to flat-plate lift by 40 deg. */
static double LiftCoefficient(double a)
{
	double s,ac,af,c2;
	s=(a<0 ? -1.0 : 1.0);
	ac=FwAc*DEG;
	af=40.0*DEG;
	a=fabs(a);
	if(a<=ac)
	{
		return s*a;
	}
	if(a<=ac+FwFlat*DEG)
	{
		return s*ac;
	}
	c2=0.15*sin(2.0*af);
	if(a<=af)
	{
		return s*(ac+(c2-ac)*(a-ac-FwFlat*DEG)/(af-ac-FwFlat*DEG));
	}
	return s*0.15*sin(2.0*a);
}

int FlyByFlownSupported(const FLYBY_STEP *step,int nStep)
{
	int i;
	for(i=0; i<nStep; i++)
	{
		switch(step[i].op)
		{
		case FLYBY_STEP_AHEAD:
		case FLYBY_STEP_PITCH:
		case FLYBY_STEP_BANK:
		case FLYBY_STEP_TURN:
		case FLYBY_STEP_YAW:
		case FLYBY_STEP_BARREL:
		case FLYBY_STEP_HAMMERHEAD:
		case FLYBY_STEP_LEAF:
		case FLYBY_STEP_COBRA:
		case FLYBY_STEP_CSPIN:
		case FLYBY_STEP_PIROUETTE:
		case FLYBY_STEP_BELL:
			break;
		default:
			return 0;
		}
	}
	return 1;
}

void FlyByFlownBegin(FLYBY_FLOWN *f,const FLYBY_STEP *step,int nStep,const BIPOSATT *start)
{
	BIPOINT e,u;
	BIANGLE a;
	int i;

	a=start->a;
	BiAngleToVector(&e,&u,&a);

	f->step=step;
	f->nStep=nStep;
	f->next=0;
	f->cur=-1;
	f->idle=0;
	f->hook=NULL;
	f->hookUser=NULL;

	f->p[0]=start->p.x;
	f->p[1]=start->p.y;
	f->p[2]=start->p.z;
	f->nose[0]=e.x;
	f->nose[1]=e.y;
	f->nose[2]=e.z;
	f->up[0]=u.x;
	f->up[1]=u.y;
	f->up[2]=u.z;
	for(i=0; i<3; i++)
	{
		f->wantNose[i]=f->nose[i];
		f->wantUp[i]=f->up[i];
		f->v[i]=FLYBY_SPEED*f->nose[i];
		f->entryNose[i]=f->nose[i];
		f->entryUp[i]=f->up[i];
		f->leafFrom[i]=0;
		f->leafTo[i]=0;
	}
	f->qRate=0;
	f->yRate=0;
	f->rRate=0;
	f->alpha=0;

	f->nMove=0;
	f->ahead=0;
	f->aheadLeft=0;

	f->stunt=0;
	f->phase=0;
	f->tStunt=0;
	f->tPhase=0;
	f->sAcc=0;
	f->speedWant=FLYBY_SPEED;
	f->thrFix=-1;
	f->brake=0;
	f->thr=FwD0;
	f->t=0;
	f->letGo=0;
	f->rudder=0;
	f->split=0;
	f->yawDone=0;
	f->tHand=-10.0;
	f->postStall=0;
	f->vector=0;
	f->nudge=0;

	f->swing=0;
	f->leafH=0;
	f->leafB=0;
}

int FlyByFlownActive(const FLYBY_FLOWN *f)
{
	return (f->next<f->nStep || f->nMove>0 || f->stunt!=0 || f->ahead!=0);
}

/* Start a move of the wanted attitude. */
static void AddMove(FLYBY_FLOWN *f,int op,double total,double sgn,double rate,int pst,double ramp)
{
	FLYBY_FLOWNMOVE *m;
	if(f->nMove>=FLYBY_FLOWN_MAX_MOVE)
	{
		return;
	}
	m=&f->move[f->nMove++];
	m->op=op;
	m->total=total;
	m->sgn=sgn;
	m->rate=rate;
	m->pst=pst;
	m->done=0;
	m->t0=f->t;
	m->ramp=ramp;
}

/* Start the next steps of the plan. Pitch, roll, turn and yaw steps start
   while the last move is still easing out, so moves overlap. AHEAD and the
   scripted steps wait until every move is done. */
static void StartNext(FLYBY_FLOWN *f)
{
	for(;;)
	{
		const FLYBY_STEP *st;
		int i;
		if(f->next>=f->nStep || f->stunt!=0 || f->ahead!=0)
		{
			return;
		}
		st=&f->step[f->next];
		if(st->op==FLYBY_STEP_AHEAD)
		{
			if(f->nMove>0)
			{
				return;
			}
			f->ahead=1;
			f->aheadLeft=st->dist;
			f->cur=f->next++;
			return;
		}
		if(st->op==FLYBY_STEP_PITCH || st->op==FLYBY_STEP_BANK || st->op==FLYBY_STEP_TURN || st->op==FLYBY_STEP_YAW)
		{
			for(i=0; i<f->nMove; i++)
			{
				if(f->move[i].total-f->move[i].done>f->move[i].rate*f->move[i].ramp*0.5)
				{
					return;   /* wait until the last move eases off */
				}
			}
			if(f->nMove>=FLYBY_FLOWN_MAX_MOVE)
			{
				return;
			}
			AddMove(f,st->op,(double)st->angle*YSPI/32768.0,(st->sgn>=0 ? 1.0 : -1.0),
			        (double)(st->rate>0.0F ? st->rate : FlyByNormalRate(st->op))*DEG,0,FwRamp);
			f->cur=f->next++;
			continue;
		}
		if(f->nMove>0)
		{
			return;
		}
		f->stunt=st->op;
		f->phase=0;
		f->tStunt=f->t;
		f->cur=f->next++;
		for(i=0; i<3; i++)
		{
			f->entryNose[i]=f->wantNose[i];
			f->entryUp[i]=f->wantUp[i];
		}
		return;
	}
}

static void EndStunt(FLYBY_FLOWN *f)
{
	f->stunt=0;
	f->thrFix=-1;
	f->brake=0;
	f->idle=0;
	f->speedWant=FLYBY_SPEED;
	f->letGo=0;
	f->rudder=0;
	f->split=0;
	f->postStall=0;
	f->vector=0;
	f->nudge=0;
}

/* Entry frame (x right, y up, z ahead, as the script started) to world. */
static void EntryToWorld(const FLYBY_FLOWN *f,const double *e,double *o)
{
	double r0[3];
	int i;
	Cross(r0,f->entryUp,f->entryNose);
	for(i=0; i<3; i++)
	{
		o[i]=e[0]*r0[i]+e[1]*f->entryUp[i]+e[2]*f->entryNose[i];
	}
}

/* Phases shared by the scripts' endings */
#define FW_PHASE_RECOVER 90   /* pulling onto the entry line */
#define FW_PHASE_LEVEL   91   /* leveling the wings */

/* "Coming around": the pilot takes it back, rolls the lift toward the
   entry line and pulls the nose onto it; then levels the wings. */
static void Recover(FLYBY_FLOWN *f,double pullRate)
{
	double c,ut[3],l;
	int i;
	c=Dot(f->nose,f->entryNose);
	f->letGo=0;
	f->tHand=f->t;
	f->postStall=0;
	f->nudge=0;
	for(i=0; i<3; i++)
	{
		ut[i]=f->entryNose[i]-c*f->nose[i];
		f->wantNose[i]=f->nose[i];
	}
	l=Normalize(ut);
	if(l>0.08)
	{
		for(i=0; i<3; i++)
		{
			f->wantUp[i]=ut[i];
		}
		AddMove(f,FLYBY_STEP_PITCH,acos(Clamp(c,-1.0,1.0)),1.0,pullRate,0,FwRamp);
	}
	else
	{
		for(i=0; i<3; i++)
		{
			f->wantNose[i]=f->entryNose[i];
			f->wantUp[i]=f->entryUp[i];
		}
	}
	f->phase=FW_PHASE_RECOVER;
}

static void LevelWings(FLYBY_FLOWN *f)
{
	double r[3],ph;
	Cross(r,f->wantUp,f->wantNose);
	ph=atan2(Dot(f->entryUp,r),Dot(f->entryUp,f->wantUp));   /* roll right by this much */
	if(fabs(ph)>0.02)
	{
		AddMove(f,FLYBY_STEP_BANK,fabs(ph),(ph>0 ? -1.0 : 1.0),180.0*DEG,0,FwRamp);
	}
}

/* Falling leaf: wanted attitude from yaw, pitch and bank (degrees) about
   the entry heading and bank. */
static void LeafWant(FLYBY_FLOWN *f,double yaw,double pitch,double bank)
{
	BIANGLE a;
	BIPOINT e,u;
	a.h=(long)(f->leafH+yaw*65536.0/360.0);
	a.p=(long)(pitch*65536.0/360.0);
	a.b=(long)(f->leafB+bank*65536.0/360.0);
	BiAngleToVector(&e,&u,&a);
	f->wantNose[0]=e.x;
	f->wantNose[1]=e.y;
	f->wantNose[2]=e.z;
	f->wantUp[0]=u.x;
	f->wantUp[1]=u.y;
	f->wantUp[2]=u.z;
}

/* Hammerhead: idle and brake up the line; full rudder while there is still
   some air on it; momentum and gravity bring the nose over and down; the
   pilot takes it straight down once it is aligned. */
static void StuntHammerhead(FLYBY_FLOWN *f,double V,double along,double cosA,double sg)
{
	int i;
	if(f->phase==0)
	{
		f->speedWant=0;
		f->thrFix=0;
		f->brake=1.0;
		if(along<=FwHammerRud || f->t-f->tStunt>12.0)
		{
			f->phase=1;
			f->tPhase=f->t;
			f->letGo=1;
			f->rudder=-sg;
			f->brake=0;
			f->thrFix=2.0;
		}
	}
	else if(f->phase==1)
	{
		if((f->v[1]<0.0 && V>=FwTakeBack && cosA>FwAligned) || f->t-f->tPhase>16.0)
		{
			f->phase=2;
			f->letGo=0;
			f->tHand=f->t;
			f->rudder=0;
			f->thrFix=-1;
			f->speedWant=FLYBY_SPEED;
			for(i=0; i<3; i++)
			{
				f->wantNose[i]=-f->entryNose[i];   /* straight down, as after a 180 deg yaw */
				f->wantUp[i]=f->entryUp[i];
			}
		}
	}
	else if(V>=FwHammerOut || f->t-f->tStunt>40.0)
	{
		EndStunt(f);
	}
}

/* Split-throttle pirouette: pull to the climb angle with the brake out; at
   FwPiroSplit split the throttles and let go, so the engines yaw it toward
   the idle side; throttles matched after FwPiroYaw of yaw; the nose swings
   to where the jet is going, then a rolling pull-out onto the entry line. */
static void StuntPirouette(FLYBY_FLOWN *f,double V,double cosA,double sg,double ang)
{
	if(ang<=0)
	{
		ang=FLYBY_DEFAULT_PIRO_DEG*DEG;
	}
	if(f->phase==0)
	{
		AddMove(f,FLYBY_STEP_PITCH,ang,1.0,FLYBY_PIRO_PULL_RATE*DEG,0,FwRamp);
		f->speedWant=FwPiroBrake;
		f->brake=1.0;
		f->phase=1;
	}
	else if(f->phase==1)
	{
		if(f->nMove==0 && (V<=FwPiroSplit || f->t-f->tStunt>10.0))
		{
			f->phase=2;
			f->tPhase=f->t;
			f->brake=0;
			f->thrFix=7.0;
			f->idle=(int)sg;
			f->letGo=1;
			f->split=-sg;
			f->yawDone=0;
		}
	}
	else if(f->phase==2)
	{
		if(f->yawDone>=FwPiroYaw*DEG || f->t-f->tPhase>7.0)
		{
			f->phase=3;   /* throttles matched */
			f->tPhase=f->t;
			f->split=0;
			f->idle=0;
			f->thrFix=-1;
			f->speedWant=FLYBY_SPEED;
		}
	}
	else if((V>=FwPiroOut && cosA>FwAligned) || f->t-f->tPhase>8.0)
	{
		Recover(f,FLYBY_PIRO_PULL_RATE*DEG);
	}
}

/* Pugachev's cobra: post-stall pull with the throttle back (the belly is
   the brake), a short hold, nose down at a fraction of the rate with full
   power. */
static void StuntCobra(FLYBY_FLOWN *f,const FLYBY_STEP *st,double ang)
{
	double rate;
	rate=(double)(st->rate>0.0F ? st->rate : FLYBY_COBRA_RATE_DEG)*DEG;
	if(ang<=0)
	{
		ang=FLYBY_DEFAULT_COBRA_DEG*DEG;
	}
	if(f->phase==0)
	{
		AddMove(f,FLYBY_STEP_PITCH,ang,1.0,rate,1,FwCobraTau);
		f->speedWant=FwCobraThr;
		f->thrFix=FwCobraIdle;
		f->phase=1;
	}
	else if(f->phase==1)
	{
		if(f->nMove==0)
		{
			f->phase=2;
			f->tPhase=f->t;
		}
	}
	else if(f->phase==2)
	{
		if(f->t-f->tPhase>=FLYBY_COBRA_HOLD_TIME)
		{
			AddMove(f,FLYBY_STEP_PITCH,ang,-1.0,rate*FLYBY_COBRA_DOWN_FACTOR,1,FwCobraTau);
			f->speedWant=FLYBY_SPEED;
			f->thrFix=-1;
			f->phase=3;
		}
	}
	else if(f->nMove==0)
	{
		EndStunt(f);
	}
}

/* Barrel roll: the scripted barrel-roll attitude (maneuver.c) is what the
   pilot aims for; the path comes from the wing. */
static void StuntBarrel(FLYBY_FLOWN *f,const FLYBY_STEP *st,double h,double sg,double ang)
{
	double total,size,rn,rem,rate,edge,beta,phi,e[3],u[3],t,th,c,sn,y;
	int i;
	total=(ang>0 ? ang : 2.0*YSPI);
	size=(double)(st->size>0.0F ? st->size : FLYBY_DEFAULT_BARREL_SIZE)*DEG;
	rn=(double)(st->rate>0.0F ? st->rate : FLYBY_BARREL_RATE_DEG)*DEG;
	if(f->phase==0)
	{
		f->sAcc=0;
		f->tPhase=f->t;
		f->phase=1;
	}
	rem=total-f->sAcc;
	rate=Min(rn,rn*(f->t-f->tPhase+h)/FwRamp);
	rate=Min(rate,sqrt(2.0*(rn/FwRamp)*rem));
	if(rate<2.0*DEG)
	{
		rate=2.0*DEG;
	}
	f->sAcc+=rate*h;
	if(f->sAcc>total)
	{
		f->sAcc=total;
	}
	edge=Min(Min(f->sAcc,total-f->sAcc),YSPI*0.5);
	beta=size*sin(edge);
	phi=sg*f->sAcc;
	e[0]=cos(phi)*sg*sin(beta);
	e[1]=sin(phi)*sg*sin(beta);
	e[2]=cos(beta);
	u[0]=-sin(phi);
	u[1]=cos(phi);
	u[2]=0;

	th=FwBarrelTilt*DEG*sin(YSPI*f->sAcc/total)*sin(YSPI*f->sAcc/total);
	c=cos(th);
	sn=sin(th);
	y=e[1]*c+e[2]*sn;
	e[2]=e[2]*c-e[1]*sn;
	e[1]=y;
	y=u[1]*c+u[2]*sn;
	u[2]=u[2]*c-u[1]*sn;
	u[1]=y;

	EntryToWorld(f,e,f->wantNose);
	EntryToWorld(f,u,f->wantUp);
	Normalize(f->wantNose);
	t=Dot(f->wantUp,f->wantNose);
	for(i=0; i<3; i++)
	{
		f->wantUp[i]-=t*f->wantNose[i];
	}
	Normalize(f->wantUp);
	if(f->sAcc>=total)
	{
		for(i=0; i<3; i++)
		{
			f->wantNose[i]=f->entryNose[i];
			f->wantUp[i]=f->entryUp[i];
		}
		EndStunt(f);
	}
}

/* Kvochur's bell: pull to vertical at idle, coast to a stop, the pilot
   lets go, slide back the set distance tail first, a stick push starts the
   nose forward, the weathercock flips it, recovery. */
static void StuntBell(FLYBY_FLOWN *f,const FLYBY_STEP *st,double V,double along,double cosA,double ang)
{
	double slide;
	slide=(double)(st->size>=0.0F ? st->size : FLYBY_DEFAULT_BELL_SLIDE);
	if(ang<=0)
	{
		ang=FLYBY_DEFAULT_BELL_DEG*DEG;
	}
	if(f->phase==0)
	{
		AddMove(f,FLYBY_STEP_PITCH,ang,1.0,(double)(st->rate>0.0F ? st->rate : FLYBY_BELL_RATE_DEG)*DEG,0,FwRamp);
		f->speedWant=0;
		f->thrFix=0;
		f->phase=1;
	}
	else if(f->phase==1)
	{
		if((f->nMove==0 && along<=FwStopped) || f->t-f->tStunt>16.0)
		{
			f->phase=2;
			f->letGo=1;
			f->sAcc=f->p[1];
			f->tPhase=f->t;
		}
	}
	else if(f->phase==2)
	{
		if(f->sAcc-f->p[1]>=slide || f->t-f->tPhase>6.0)
		{
			f->phase=3;
			f->tPhase=f->t;
			f->nudge=-FwBellPush;
		}
	}
	else if(f->phase==3)
	{
		if(f->t-f->tPhase>=FwBellPushT)
		{
			f->nudge=0;
			f->phase=4;
			f->tPhase=f->t;
		}
	}
	else if((f->v[1]<0.0 && V>=FwTakeBack && cosA>FwAligned) || f->t-f->tPhase>12.0)
	{
		f->thrFix=-1;
		f->speedWant=FLYBY_SPEED;
		Recover(f,FwRecRate*DEG);
	}
}

/* Cobra spin: cobra pull with the throttle back; then power up and thrust
   vectoring swings it 180 deg about its own vertical axis until the nose
   is down; then a rolling pull-out (it rolls upright as the nose comes up). */
static void StuntCobraSpin(FLYBY_FLOWN *f,const FLYBY_STEP *st,double sg,double ang)
{
	if(ang<=0)
	{
		ang=FLYBY_DEFAULT_CSPIN_DEG*DEG;
	}
	if(f->phase==0)
	{
		AddMove(f,FLYBY_STEP_PITCH,ang,1.0,(double)(st->rate>0.0F ? st->rate : FLYBY_COBRA_RATE_DEG)*DEG,1,FwCobraTau);
		f->speedWant=FwCobraThr;
		f->thrFix=FwCobraIdle;
		f->postStall=1;
		f->phase=1;
	}
	else if(f->phase==1)
	{
		if(f->nMove==0)
		{
			f->phase=2;
			f->thrFix=FwSpinThr;
			f->vector=1;
			AddMove(f,FLYBY_STEP_YAW,YSPI,sg,FwPsmRate*DEG,1,FwSpinTau);
		}
	}
	else if(f->nMove==0)
	{
		f->thrFix=-1;
		f->speedWant=FLYBY_SPEED;
		Recover(f,FwRecRate*DEG);
	}
}

/* Falling leaf. The classic falling leaf is a series of stalls with the
   stick held back: a wing and the nose drop to one side and the jet slides
   down that way, gaining speed; opposite rudder and the returning airflow
   bring the nose back up, the speed runs out, it stalls again and drops
   the other way. The airshow version does the same rocking on engine
   power at very low forward speed. Speed, pitch and bank swing up and
   down. Step: dist = swings, size = deg the nose swings to the side,
   rate scales the swing time. */
static void StuntLeaf(FLYBY_FLOWN *f,const FLYBY_STEP *st,double V,double cosA,double sg)
{
	double size,vs,ts,slew,wait,u,cur[3];
	long n;
	int i;

	size=(double)(st->size>0.0F ? st->size : FLYBY_DEFAULT_LEAF_SIZE);
	vs=FLYBY_SPEED*sqrt(FwG/(FwKL*FwAc*DEG));   /* 1 g stall speed */
	ts=(double)FLYBY_LEAF_RATE_DEG/(double)(st->rate>0.0F ? st->rate : FLYBY_LEAF_RATE_DEG);   /* a faster rate = quicker swings */
	ts=Clamp(ts,FwLeafTsMin,FwLeafTsMax);
	slew=FwLeafSlew*ts;
	wait=FwLeafWait*ts;
	n=(long)(st->dist+0.5F);
	if(n<1)
	{
		n=1;
	}
	if(f->phase==0)
	{
		BIANGLE a;
		BIPOINT e,up;
		double pitch;
		BiSetPoint(&e,f->entryNose[0],f->entryNose[1],f->entryNose[2]);
		BiSetPoint(&up,f->entryUp[0],f->entryUp[1],f->entryUp[2]);
		BiVectorToAngle(&a,&e,&up);
		f->leafH=(double)a.h;
		f->leafB=(double)a.b;
		pitch=(double)a.p*360.0/65536.0;
		if(pitch>180.0)
		{
			pitch-=360.0;
		}
		f->leafFrom[0]=0;
		f->leafFrom[1]=pitch;
		f->leafFrom[2]=0;
		f->leafTo[0]=0;
		f->leafTo[1]=FwLeafUp;
		f->leafTo[2]=0;
		f->phase=1;   /* idle, stick back */
		f->tPhase=f->t;
		f->swing=0;
		f->postStall=1;
		f->vector=0;
		f->brake=1.0;
		f->thrFix=0;
		f->speedWant=0;
	}
	u=Ease((f->t-f->tPhase)/slew);
	for(i=0; i<3; i++)
	{
		cur[i]=f->leafFrom[i]+(f->leafTo[i]-f->leafFrom[i])*u;
	}
	LeafWant(f,cur[0],cur[1],cur[2]);
	if(f->phase==1)
	{
		/* Nose high, slowing: wait for the stall */
		if((u>=1.0 && V<=FwLeafLo*vs && (f->swing>0 || f->v[1]<-FwLeafSink)) || f->t-f->tPhase>(f->swing==0 ? 9.0 : slew+wait))
		{
			for(i=0; i<3; i++)
			{
				f->leafFrom[i]=cur[i];
			}
			f->tPhase=f->t;
			f->brake=0;
			f->thrFix=FwLeafThrDn;
			f->vector=1;
			if(f->swing>=n)
			{
				f->leafTo[0]=0;   /* dive out */
				f->leafTo[1]=FwLeafExit;
				f->leafTo[2]=0;
				f->phase=3;
				f->thrFix=-1;
				f->speedWant=FLYBY_SPEED;
			}
			else
			{
				double side;
				side=((f->swing&1)==0 ? sg : -sg);
				f->leafTo[0]=side*size;   /* wing and nose drop to this side */
				f->leafTo[1]=FwLeafDown;
				f->leafTo[2]=side*FwLeafBank;
				f->phase=2;
			}
		}
	}
	else if(f->phase==2)
	{
		/* Sliding down that side, gaining speed: catch it and bring the nose back up */
		if((u>=1.0 && V>=FwLeafHi*vs) || f->t-f->tPhase>slew+wait)
		{
			for(i=0; i<3; i++)
			{
				f->leafFrom[i]=cur[i];
			}
			f->leafTo[0]=0;
			f->leafTo[1]=FwLeafUp;
			f->leafTo[2]=0;
			f->swing++;
			f->phase=1;
			f->tPhase=f->t;
			f->thrFix=FwLeafThr;
		}
	}
	else if((u>=1.0 && V>=FwLeafDone && cosA>0.9) || f->t-f->tPhase>9.0)
	{
		EndStunt(f);
	}
	if(f->stunt==FLYBY_STEP_LEAF && (f->phase==2 || (f->phase==1 && f->swing>0)))
	{
		/* Too fast for a falling leaf (slow or odd plans): idle and brake until it slows again */
		if(V>FwLeafFast*vs)
		{
			f->thrFix=0;
			f->brake=1.0;
		}
		else
		{
			f->thrFix=(f->phase==2 ? FwLeafThrDn : FwLeafThr);
			f->brake=0;
		}
	}
}

static void Stunt(FLYBY_FLOWN *f,double h)
{
	const FLYBY_STEP *st;
	double V,sg,ang,along,cosA;

	st=&f->step[f->cur];
	V=sqrt(Dot(f->v,f->v));
	sg=(st->sgn>=0 ? 1.0 : -1.0);
	ang=(double)st->angle*YSPI/32768.0;
	along=Dot(f->v,f->nose);
	cosA=(V>0.5 ? along/V : 1.0);

	if(f->phase==FW_PHASE_RECOVER)
	{
		if(f->nMove==0)
		{
			LevelWings(f);
			f->phase=FW_PHASE_LEVEL;
		}
		return;
	}
	if(f->phase==FW_PHASE_LEVEL)
	{
		if(f->nMove==0)
		{
			EndStunt(f);
		}
		return;
	}

	switch(f->stunt)
	{
	case FLYBY_STEP_HAMMERHEAD:
		StuntHammerhead(f,V,along,cosA,sg);
		break;
	case FLYBY_STEP_PIROUETTE:
		StuntPirouette(f,V,cosA,sg,ang);
		break;
	case FLYBY_STEP_COBRA:
		StuntCobra(f,st,ang);
		break;
	case FLYBY_STEP_BARREL:
		StuntBarrel(f,st,h,sg,ang);
		break;
	case FLYBY_STEP_BELL:
		StuntBell(f,st,V,along,cosA,ang);
		break;
	case FLYBY_STEP_CSPIN:
		StuntCobraSpin(f,st,sg,ang);
		break;
	case FLYBY_STEP_LEAF:
		StuntLeaf(f,st,V,cosA,sg);
		break;
	default:
		EndStunt(f);
		break;
	}
}

/* One integration step of h seconds. */
static void Substep(FLYBY_FLOWN *f,double h)
{
	double V,vh[3],qd,r[3],on[3],ou[3],or_[3],ffq,ffy,ffr,ep,ey,er,a[3],Lh[3],Sh[3];
	double cl,beta,vn,vu,vr,D,T,sup,gp[3],sa2,k,brake;
	int i,j;

	StartNext(f);
	if(f->stunt!=0)
	{
		Stunt(f,h);
	}
	V=sqrt(Dot(f->v,f->v));
	qd=(V/FLYBY_SPEED)*(V/FLYBY_SPEED);   /* dynamic pressure, 1 = 100 m/s */
	for(i=0; i<3; i++)
	{
		vh[i]=(V>0.5 ? f->v[i]/V : f->nose[i]);
	}
	Cross(r,f->up,f->nose);
	vn=Dot(f->v,f->nose);
	vu=Dot(f->v,f->up);
	vr=Dot(f->v,r);
	f->alpha=(V>0.5 ? atan2(-vu,vn) : 0.0);
	beta=(V>0.5 ? atan2(vr,sqrt(vn*vn+vu*vu)) : 0.0);

	/* The pilot moves the attitude he wants */
	for(i=0; i<3; i++)
	{
		on[i]=f->wantNose[i];
		ou[i]=f->wantUp[i];
	}
	Cross(or_,ou,on);
	for(i=0; i<f->nMove; i++)
	{
		FLYBY_FLOWNMOVE *m;
		double rem,rate,d;
		m=&f->move[i];
		rem=m->total-m->done;
		rate=Min(m->rate,m->rate*(f->t-m->t0+h)/m->ramp);   /* ease in */
		rate=Min(rate,sqrt(2.0*(m->rate/m->ramp)*rem));    /* ease out */
		if((m->op==FLYBY_STEP_PITCH || m->op==FLYBY_STEP_TURN) && m->pst==0)
		{
			/* No faster than the wing can bend the path at this speed (pulls, and level
			   turns since 13e); ease off near the limit */
			double cap;
			cap=FwKL*FwAlim*DEG*V/(FLYBY_SPEED*FLYBY_SPEED);
			if(cap<8.0*DEG)
			{
				cap=8.0*DEG;
			}
			rate=Min(rate,cap);
			rate*=Clamp((FwAlim*DEG+4.0*DEG-fabs(f->alpha))/(6.0*DEG),0.1,1.0);
		}
		if(rate<2.0*DEG)
		{
			rate=2.0*DEG;
		}
		d=rate*h;
		if(d>rem)
		{
			d=rem;
		}
		m->done+=d;
		switch(m->op)
		{
		case FLYBY_STEP_PITCH:
			Turn(f->wantNose,f->wantUp,m->sgn*d,0,0);
			break;
		case FLYBY_STEP_BANK:
			Turn(f->wantNose,f->wantUp,0,0,-m->sgn*d);
			break;
		case FLYBY_STEP_YAW:
			Turn(f->wantNose,f->wantUp,0,-m->sgn*d,0);
			break;
		case FLYBY_STEP_TURN:
			TurnWorldY(f->wantNose,m->sgn*d);
			TurnWorldY(f->wantUp,m->sgn*d);
			break;
		}
	}
	for(i=0,j=0; i<f->nMove; i++)
	{
		if(f->move[i].total-f->move[i].done>1e-9)
		{
			f->move[j++]=f->move[i];
		}
	}
	f->nMove=j;

	if(f->hook!=NULL)
	{
		f->hook(f,h);   /* a scene's second pilot (scene.c) */
	}

	/* Rates the pilot's moves ask for (feed-forward) */
	ffq=0;
	ffy=0;
	ffr=0;
	for(i=0; i<3; i++)
	{
		ffq+=(f->wantNose[i]-on[i])*ou[i];
		ffy+=(f->wantNose[i]-on[i])*or_[i];
		ffr+=(f->wantUp[i]-ou[i])*or_[i];
	}
	ffq/=h;
	ffy/=h;
	ffr/=h;

	/* The airframe: rotation rates build and decay; slower when slow */
	ep=atan2(Dot(f->wantNose,f->up),Dot(f->wantNose,f->nose));   /* pitch error */
	ey=atan2(Dot(f->wantNose,r),Dot(f->wantNose,f->nose));       /* yaw error */
	er=atan2(Dot(f->wantUp,r),Dot(f->wantUp,f->up));             /* roll error */
	{
		double mc,hb,ka,kp,wv,vhn,vhu,vhr,gain,damp,dq,dy,dr,epl,eyl,pr;
		int pst;

		mc=Clamp(qd/FwQfull,0.0,1.0);               /* control strength */
		hb=Clamp((f->t-f->tHand)/FwHand,0.0,1.0);   /* the pilot takes it back gently */
		ka=(f->letGo ? 0.0 : mc*hb);                /* aerodynamic control */
		kp=(f->letGo ? 0.0 : hb*Clamp((FwPsm2-V)/(FwPsm2-FwPsm1),0.0,1.0)*Clamp((f->thr/FwTmax-FwPsmT1)/(FwPsmT2-FwPsmT1),0.0,1.0));   /* thrust vectoring */
		wv=(1.0-ka)*qd;                             /* weathercock where the pilot is not holding it */
		vhn=Dot(vh,f->nose);
		vhu=Dot(vh,f->up);
		vhr=Dot(vh,r);
		epl=ep;
		pr=FwPsmRate*DEG;
		pst=0;
		for(i=0; i<f->nMove; i++)
		{
			if(f->move[i].pst)
			{
				pst=1;
			}
		}
		if(V<0.5)
		{
			vhu=0;
			vhr=0;
			vhn=1;
		}
		if(f->stunt==FLYBY_STEP_COBRA || f->postStall)
		{
			pst=1;
		}
		if(pst==0)
		{
			/* The wing is asked for at most FwAmax; if it is already past that, the pilot can only ease it back */
			double hi,lo;
			hi=(f->alpha>FwAmax*DEG ? f->alpha : FwAmax*DEG);
			lo=(f->alpha<-15.0*DEG ? f->alpha : -15.0*DEG);
			epl=Clamp(f->alpha+ep,lo,hi)-f->alpha;
		}
		eyl=Clamp(ey,-FwSSA*DEG,FwSSA*DEG);              /* the rudder asks for at most this much slip */
		gain=(vhn<0 ? 2.0-sqrt(vhu*vhu+vhr*vhr) : 1.0);  /* tail first: it wants to swap ends */
		damp=(1.0-ka)*FwKd*V/FLYBY_SPEED+0.15;
		if(pst)
		{
			/* Post-stall pull: rate command with a lag (the softer response of the second draft) */
			dq=f->nudge+(ka/FwTauP+(f->vector ? kp*FwKpsm : 0.0))*(Clamp(ffq+FwKp*ep,-4.0,4.0)-f->qRate)
			  +FwKwP*wv*vhu*gain-damp*f->qRate;
		}
		else
		{
			dq=f->nudge+(ka*(FwKP*epl+FwBP*(ffq-f->qRate))+kp*FwKpsm*(Clamp(ffq+FwKp*ep,-pr,pr)-f->qRate))
			  +FwKwP*wv*vhu*gain-damp*f->qRate;
		}
		dy=ka*(FwKYs*eyl+FwBY*(ffy-f->yRate))+kp*FwKpsm*(Clamp(ffy+FwKp*ey,-pr,pr)-f->yRate)
		  +FwKwY*wv*vhr*gain-damp*f->yRate+f->rudder*FwKr*(qd+0.02)+f->split*FwKsplit;
		if(f->letGo)
		{
			dr=mc*(0.0-f->rRate)/FwTauR-FwKdih*qd*vhr-0.15*f->rRate;
		}
		else
		{
			dr=(mc*hb+kp)*(Clamp(ffr+FwKp*er,-6.28,6.28)-f->rRate)/FwTauR-0.15*f->rRate;
		}
		f->qRate+=dq*h;
		f->yRate+=dy*h;
		f->rRate+=dr*h;
		f->yawDone+=fabs(f->yRate)*h;
	}
	Turn(f->nose,f->up,f->qRate*h,f->yRate*h,f->rRate*h);

	/* Forces: gravity (partly trimmed out at speed), lift, side force, drag, thrust */
	a[0]=0;
	a[1]=-FwG;
	a[2]=0;
	k=Dot(a,vh);
	for(i=0; i<3; i++)
	{
		gp[i]=a[i]-k*vh[i];
	}
	sup=Clamp((V-FwTrimLo)/(FwTrimHi-FwTrimLo),0.0,1.0);
	for(i=0; i<3; i++)
	{
		a[i]-=sup*gp[i];
	}
	cl=LiftCoefficient(f->alpha);
	for(i=0; i<f->nMove; i++)
	{
		if(f->move[i].pst && f->move[i].op==FLYBY_STEP_PITCH)
		{
			cl=0.05*sin(2.0*f->alpha);   /* snapped through the stall: flat-plate lift only */
		}
	}
	k=Dot(f->up,vh);
	for(i=0; i<3; i++)
	{
		Lh[i]=f->up[i]-k*vh[i];
	}
	if(Normalize(Lh)>1e-6)
	{
		for(i=0; i<3; i++)
		{
			a[i]+=FwKL*qd*cl*Lh[i];
		}
	}
	k=Dot(r,vh);
	for(i=0; i<3; i++)
	{
		Sh[i]=r[i]-k*vh[i];
	}
	if(Normalize(Sh)>1e-6)
	{
		for(i=0; i<3; i++)
		{
			a[i]-=FwKY*qd*Clamp(beta,-0.44,0.44)*Sh[i];
		}
	}
	{
		/* Flat-plate drag only past the stall */
		double e;
		e=acos(Clamp(Dot(vh,f->nose),-1.0,1.0))-15.0*DEG;
		e=Clamp(e,0.0,YSPI*0.5);
		sa2=sin(e)*sin(e);
	}
	brake=f->brake;
	if(V>FwBrakeOn)
	{
		/* Far too fast: the pilot opens the speed brake */
		double b;
		b=Clamp((V-FwBrakeOn)/FwBrakeFull,0.0,1.0);
		if(b>brake)
		{
			brake=b;
		}
	}
	D=qd*(FwD0+FwDi*cl*cl+FwDa*sa2+FwDb*brake);
	for(i=0; i<3; i++)
	{
		a[i]-=D*vh[i];
	}
	T=(f->thrFix>=0 ? f->thrFix : Clamp(D+FwG*vh[1]+1.0*(f->speedWant-V),0.0,FwTmax));   /* auto-throttle */
	f->thr+=(T-f->thr)*(1.0-exp(-h/FwSpool));
	for(i=0; i<3; i++)
	{
		a[i]+=f->thr*f->nose[i];
	}
	for(i=0; i<3; i++)
	{
		f->v[i]+=a[i]*h;
		f->p[i]+=f->v[i]*h;
	}
	if(f->ahead)
	{
		f->aheadLeft-=V*h;
		if(f->aheadLeft<=0)
		{
			f->ahead=0;
		}
	}
	f->t+=h;
}

void FlyByFlownFrame(FLYBY_FLOWN *f,BIPOSATT *obj,real dt)
{
	BIPOINT e,u;
	double h;
	int s;
	h=(double)dt/(double)FLYBY_FLOWN_SUBSTEP;
	for(s=0; s<FLYBY_FLOWN_SUBSTEP; s++)
	{
		Substep(f,h);
	}
	obj->p.x=(real)f->p[0];
	obj->p.y=(real)f->p[1];
	obj->p.z=(real)f->p[2];
	BiSetPoint(&e,f->nose[0],f->nose[1],f->nose[2]);
	BiSetPoint(&u,f->up[0],f->up[1],f->up[2]);
	BiVectorToAngle(&obj->a,&e,&u);
}
