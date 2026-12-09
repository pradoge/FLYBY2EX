/* FLYBY2 maneuver table and the one-frame flight step. See maneuver.h.
   The maneuvers are in maneuver_table.h. */

#include <stdio.h>
#include <math.h>
#include <impulse.h>

#include "maneuver.h"

/* Build the table from maneuver_table.h: first one step array per
   maneuver, then the list of maneuvers.
   Step fields: op, dist, angle, sgn, rate (deg/s, 0 = normal), size. */
#define AHEAD(d)             {FLYBY_STEP_AHEAD     ,(real)(d),0  ,0  ,0        ,0        },
#define PITCH(a,s)           {FLYBY_STEP_PITCH     ,0        ,(a),(s),0        ,0        },
#define BANK(a,s)            {FLYBY_STEP_BANK      ,0        ,(a),(s),0        ,0        },
#define TURN(a,s)            {FLYBY_STEP_TURN      ,0        ,(a),(s),0        ,0        },
#define PITCH_R(a,s,r)       {FLYBY_STEP_PITCH     ,0        ,(a),(s),(real)(r),0        },
#define BANK_R(a,s,r)        {FLYBY_STEP_BANK      ,0        ,(a),(s),(real)(r),0        },
#define TURN_R(a,s,r)        {FLYBY_STEP_TURN      ,0        ,(a),(s),(real)(r),0        },
#define YAW(a,s)             {FLYBY_STEP_YAW       ,0        ,(a),(s),0        ,0        },
#define YAW_R(a,s,r)         {FLYBY_STEP_YAW       ,0        ,(a),(s),(real)(r),0        },
#define BARREL(a,s,z)        {FLYBY_STEP_BARREL    ,0        ,(a),(s),0        ,(real)(z)},
#define BARREL_R(a,s,z,r)    {FLYBY_STEP_BARREL    ,0        ,(a),(s),(real)(r),(real)(z)},
#define HAMMERHEAD(d,s)      {FLYBY_STEP_HAMMERHEAD,(real)(d),0  ,(s),0        ,0        },
#define HAMMERHEAD_R(d,s,r)  {FLYBY_STEP_HAMMERHEAD,(real)(d),0  ,(s),(real)(r),0        },
#define LEAF(n,s,z)          {FLYBY_STEP_LEAF      ,(real)(n),0  ,(s),0        ,(real)(z)},
#define LEAF_R(n,s,z,r)      {FLYBY_STEP_LEAF      ,(real)(n),0  ,(s),(real)(r),(real)(z)},
#define COBRA(a)             {FLYBY_STEP_COBRA     ,0        ,(a),1  ,0        ,0        },
#define COBRA_R(a,r)         {FLYBY_STEP_COBRA     ,0        ,(a),1  ,(real)(r),0        },
#define CSPIN(a,s)           {FLYBY_STEP_CSPIN     ,0        ,(a),(s),0        ,0        },
#define CSPIN_R(a,s,r)       {FLYBY_STEP_CSPIN     ,0        ,(a),(s),(real)(r),0        },
#define PIROUETTE(a,s)       {FLYBY_STEP_PIROUETTE ,0        ,(a),(s),0        ,0        },
#define PIROUETTE_R(a,s,r)   {FLYBY_STEP_PIROUETTE ,0        ,(a),(s),(real)(r),0        },
#define BELL(a,z)            {FLYBY_STEP_BELL      ,0        ,(a),1  ,0        ,(real)(z)},
#define BELL_R(a,z,r)        {FLYBY_STEP_BELL      ,0        ,(a),1  ,(real)(r),(real)(z)},
#define MANEUVER(key,name) static const FLYBY_STEP FlyByStep_##key[]={
#define MANEUVER_AT(key,name,height) static const FLYBY_STEP FlyByStep_##key[]={
#define MANEUVER_H(key,name) static const FLYBY_STEP FlyByStep_##key[]={
#define MANEUVER_AT_H(key,name,height) static const FLYBY_STEP FlyByStep_##key[]={
#define END_MANEUVER };
#include "maneuver_table.h"
#undef AHEAD
#undef PITCH
#undef BANK
#undef TURN
#undef PITCH_R
#undef BANK_R
#undef TURN_R
#undef YAW
#undef YAW_R
#undef BARREL
#undef BARREL_R
#undef HAMMERHEAD
#undef HAMMERHEAD_R
#undef LEAF
#undef LEAF_R
#undef COBRA
#undef COBRA_R
#undef CSPIN
#undef CSPIN_R
#undef PIROUETTE
#undef PIROUETTE_R
#undef BELL
#undef BELL_R
#undef MANEUVER
#undef MANEUVER_AT
#undef MANEUVER_H
#undef MANEUVER_AT_H
#undef END_MANEUVER

#define AHEAD(d)
#define PITCH(a,s)
#define BANK(a,s)
#define TURN(a,s)
#define PITCH_R(a,s,r)
#define BANK_R(a,s,r)
#define TURN_R(a,s,r)
#define YAW(a,s)
#define YAW_R(a,s,r)
#define BARREL(a,s,z)
#define BARREL_R(a,s,z,r)
#define HAMMERHEAD(d,s)
#define HAMMERHEAD_R(d,s,r)
#define LEAF(n,s,z)
#define LEAF_R(n,s,z,r)
#define COBRA(a)
#define COBRA_R(a,r)
#define CSPIN(a,s)
#define CSPIN_R(a,s,r)
#define PIROUETTE(a,s)
#define PIROUETTE_R(a,s,r)
#define BELL(a,z)
#define BELL_R(a,z,r)
#define MANEUVER(key,name) {#key,name,FLYBY_DEFAULT_START_HEIGHT,(int)(sizeof(FlyByStep_##key)/sizeof(FlyByStep_##key[0])),FlyByStep_##key,1},
#define MANEUVER_AT(key,name,height) {#key,name,(real)(height),(int)(sizeof(FlyByStep_##key)/sizeof(FlyByStep_##key[0])),FlyByStep_##key,1},
#define MANEUVER_H(key,name) {#key,name,FLYBY_DEFAULT_START_HEIGHT,(int)(sizeof(FlyByStep_##key)/sizeof(FlyByStep_##key[0])),FlyByStep_##key,0},
#define MANEUVER_AT_H(key,name,height) {#key,name,(real)(height),(int)(sizeof(FlyByStep_##key)/sizeof(FlyByStep_##key[0])),FlyByStep_##key,0},
#define END_MANEUVER
const FLYBY_MANEUVER FlyByManeuver[]=
{
#include "maneuver_table.h"
};

/* The table and every maneuver's steps must fit (maneuver.h). If the build
   stops in the lines below or in maneuver_table.h (Visual C++: error C2118,
   "negative subscript"), the table has more than FLYBY_MANEUVER_MAX_BUILTIN
   maneuvers, or the maneuver named there has more than
   FLYBY_MANEUVER_MAX_STEPS steps: raise that number. */
typedef char FlyByManeuverTableFits[sizeof(FlyByManeuver)/sizeof(FlyByManeuver[0])<=FLYBY_MANEUVER_MAX_BUILTIN ? 1 : -1];
#undef MANEUVER
#undef MANEUVER_AT
#undef MANEUVER_H
#undef MANEUVER_AT_H
#define FLYBY_STEPS_FIT(key) typedef char FlyByStepsFit_##key[sizeof(FlyByStep_##key)/sizeof(FlyByStep_##key[0])<=FLYBY_MANEUVER_MAX_STEPS ? 1 : -1];
#define MANEUVER(key,name) FLYBY_STEPS_FIT(key)
#define MANEUVER_AT(key,name,height) FLYBY_STEPS_FIT(key)
#define MANEUVER_H(key,name) FLYBY_STEPS_FIT(key)
#define MANEUVER_AT_H(key,name,height) FLYBY_STEPS_FIT(key)
#include "maneuver_table.h"
#undef FLYBY_STEPS_FIT
#undef AHEAD
#undef PITCH
#undef BANK
#undef TURN
#undef PITCH_R
#undef BANK_R
#undef TURN_R
#undef YAW
#undef YAW_R
#undef BARREL
#undef BARREL_R
#undef HAMMERHEAD
#undef HAMMERHEAD_R
#undef LEAF
#undef LEAF_R
#undef COBRA
#undef COBRA_R
#undef CSPIN
#undef CSPIN_R
#undef PIROUETTE
#undef PIROUETTE_R
#undef BELL
#undef BELL_R
#undef MANEUVER
#undef MANEUVER_AT
#undef MANEUVER_H
#undef MANEUVER_AT_H
#undef END_MANEUVER

const int FlyByNumManeuver=(int)(sizeof(FlyByManeuver)/sizeof(FlyByManeuver[0]));

/***************************************************************************/

void FlyByProceed(BIPOSATT *obj,real dist)
{
	BIVECTOR vec;
	BiSetPoint(&vec,0,0,dist);
	BiRotLtoG(&vec,&vec,&obj->a);
	BiAddPoint(&obj->p,&obj->p,&vec);
}


/***************************************************************************/

real FlyByNormalRate(int op)
{
	switch(op)
	{
	case FLYBY_STEP_PITCH:      return  45.0F;   /* 8192 units/s, as in 1997 */
	case FLYBY_STEP_BANK:       return 180.0F;   /* 32768 units/s, as in 1997 */
	case FLYBY_STEP_TURN:       return  45.0F;   /* 8192 units/s, as in 1997 */
	case FLYBY_STEP_YAW:        return FLYBY_YAW_RATE_DEG;
	case FLYBY_STEP_BARREL:     return FLYBY_BARREL_RATE_DEG;
	case FLYBY_STEP_HAMMERHEAD: return FLYBY_PIVOT_RATE_DEG;
	case FLYBY_STEP_LEAF:       return FLYBY_LEAF_RATE_DEG;
	case FLYBY_STEP_COBRA:      return FLYBY_COBRA_RATE_DEG;
	case FLYBY_STEP_CSPIN:      return FLYBY_COBRA_RATE_DEG;
	case FLYBY_STEP_PIROUETTE:  return FLYBY_PIRO_RATE_DEG;
	case FLYBY_STEP_BELL:       return FLYBY_BELL_RATE_DEG;
	}
	return 0.0F;
}

int FlyByStepIsClassic(const FLYBY_STEP *step)
{
	switch(step->op)
	{
	case FLYBY_STEP_AHEAD:
		return BI_TRUE;
	case FLYBY_STEP_PITCH:
	case FLYBY_STEP_BANK:
	case FLYBY_STEP_TURN:
		return (step->rate<=0.0F ? BI_TRUE : BI_FALSE);
	}
	return BI_FALSE;
}

int FlyBySmokeOf(const FLYBY_STEP *step)
{
	switch(step->op)
	{
	case FLYBY_STEP_AHEAD:
		return 0;
	case FLYBY_STEP_BANK:
		return FLYBY_VAPOR;
	case FLYBY_STEP_TURN:
		return FLYBY_SMOKE|FLYBY_VAPOR|FLYBY_SMOKE_BEFORE;
	}
	return FLYBY_SMOKE|FLYBY_VAPOR;
}

/* Angle units per frame. Classic steps: as the 1997 code computes them. */
static long FlyByUnitsPerFrameT(const FLYBY_STEP *step,real t)
{
	long d;
	if(FlyByStepIsClassic(step)==BI_TRUE)
	{
		switch(step->op)
		{
		case FLYBY_STEP_PITCH: return (long)(t*FLYBY_PITCH_RATE);
		case FLYBY_STEP_BANK:  return (long)(t*FLYBY_BANK_RATE);
		case FLYBY_STEP_TURN:  return (long)(t*FLYBY_TURN_RATE);
		}
		return 0;
	}
	if(step->op==FLYBY_STEP_AHEAD)
	{
		return 0;
	}
	{
		real deg=(step->rate>0.0F ? step->rate : FlyByNormalRate(step->op));
		d=(long)(t*deg*65536.0/360.0);
	}
	return (d<1 ? 1 : d);
}

long FlyByUnitsPerFrame(const FLYBY_STEP *step)
{
	return FlyByUnitsPerFrameT(step,FLYBY_FRAME_TIME);
}

/***************************************************************************/

static real FlyByHammerDist(const FLYBY_STEP *step)
{
	return (step->dist>0.0F ? step->dist : FLYBY_DEFAULT_HAMMER_DIST);
}

void FlyByStepBegin(FLYBY_STEPSTATE *st,const FLYBY_STEP *step,const BIPOSATT *obj)
{
	st->dist=step->dist;
	st->ctr=step->angle;
	st->done=0;
	st->phase=0;
	st->speed=FLYBY_SPEED;
	st->a0=obj->a;
	st->frame=0;
	st->idle=0;
	if(step->op==FLYBY_STEP_HAMMERHEAD)
	{
		st->dist=FlyByHammerDist(step);
		st->ctr=0x8000;   /* pivot 180 deg */
	}
}

int FlyByStepActive(const FLYBY_STEPSTATE *st,const FLYBY_STEP *step)
{
	switch(step->op)
	{
	case FLYBY_STEP_AHEAD:
		return (st->dist>0 ? BI_TRUE : BI_FALSE);
	case FLYBY_STEP_HAMMERHEAD:
	case FLYBY_STEP_LEAF:
		return (st->phase<3 ? BI_TRUE : BI_FALSE);
	case FLYBY_STEP_COBRA:
	case FLYBY_STEP_CSPIN:
		return (st->phase<4 ? BI_TRUE : BI_FALSE);
	case FLYBY_STEP_PIROUETTE:
		return (st->phase<5 ? BI_TRUE : BI_FALSE);
	case FLYBY_STEP_BELL:
		return (st->phase<6 ? BI_TRUE : BI_FALSE);
	}
	return (st->ctr>0 ? BI_TRUE : BI_FALSE);
}

/* Barrel roll: the attitude at roll angle 'done' of the barrel, worked out
   from the attitude at the start so that the roll ends exactly where it
   began. The nose swings out from the flight line by up to 'size' degrees
   (easing in over the first 90 degrees of roll and out over the last 90)
   and circles round it while the aircraft rolls, so the aircraft rolls and
   pulls at the same time and corkscrews along the line. */
static void FlyByBarrelAttitude(BIANGLE *a,const FLYBY_STEPSTATE *st,const FLYBY_STEP *step)
{
	long total=step->angle,done=st->done,edge;
	real size=(step->size>0.0F ? step->size : FLYBY_DEFAULT_BARREL_SIZE);
	real ease,beta,phi,sb,cb,sp,cp;
	BIPOINT eye,up;
	BIANGLE a0=st->a0;

	edge=done;
	if(total-done<edge)
	{
		edge=total-done;
	}
	if(edge>0x4000)
	{
		edge=0x4000;
	}
	if(edge<0)
	{
		edge=0;
	}
	ease=sin((double)edge*YSPI/32768.0);             /* 0 at the ends, 1 after 90 deg */
	beta=size*YSPI/180.0*ease;
	phi=(real)(step->sgn>=0 ? 1 : -1)*(real)done*YSPI/32768.0;

	sb=sin(beta);
	cb=cos(beta);
	sp=sin(phi);
	cp=cos(phi);
	/* Nose swung sideways by beta (to the right for a roll to the left, so
	   that the nose moves the way the pilot pulls), then everything rolled
	   by phi about the flight line. */
	{
		real nx=(step->sgn>=0 ? sb : -sb);
		BiSetPoint(&eye,cp*nx,sp*nx,cb);
		BiSetPoint(&up,-sp,cp,0.0);
	}
	BiRotLtoG(&eye,&eye,&a0);
	BiRotLtoG(&up,&up,&a0);
	BiVectorToAngle(a,&eye,&up);
}

/* Falling leaf. Frames per phase: stall and recovery a fixed time, the
   swings 2*size/rate seconds each. Worked out from the attitude at the
   start every frame, so the step always ends exactly 60 deg nose down,
   wings level, on the starting heading, at full speed. */
static long FlyByLeafFrames(const FLYBY_STEP *step,int phase,real t)
{
	real T;
	if(phase==1)
	{
		real size=(step->size>0.0F ? step->size : FLYBY_DEFAULT_LEAF_SIZE);
		real rate=(step->rate>0.0F ? step->rate : FLYBY_LEAF_RATE_DEG);
		long n=(long)(step->dist+0.5F);
		if(n<1)
		{
			n=1;
		}
		T=(real)n*2.0F*size/rate;
	}
	else
	{
		T=(phase==0 ? FLYBY_LEAF_STALL_TIME : FLYBY_LEAF_RECOVER_TIME);
	}
	{
		long f=(long)(T/t+0.5F);
		return (f<1 ? 1 : f);
	}
}

static real FlyByEase(real u)   /* 0..1, smooth at both ends */
{
	if(u<=0.0F)
	{
		return 0.0F;
	}
	if(u>=1.0F)
	{
		return 1.0F;
	}
	return u*u*(3.0F-2.0F*u);
}

#define FLYBY_DEG2UNIT(d) ((long)((d)*65536.0/360.0+((d)>=0 ? 0.5 : -0.5)))

static void FlyByLeafFrame(FLYBY_STEPSTATE *st,const FLYBY_STEP *step,BIPOSATT *obj,real t)
{
	real size=(step->size>0.0F ? step->size : FLYBY_DEFAULT_LEAF_SIZE);
	real pitchIn=(real)st->a0.p*360.0F/65536.0F;
	real pitch,path,yaw=0.0F,bank=0.0F,u;
	long nf=FlyByLeafFrames(step,st->phase,t);
	BIANGLE va;
	BIVECTOR vec;

	st->frame++;
	u=(real)st->frame/(real)nf;
	switch(st->phase)
	{
	case 0:   /* stall: slow down, nose eases to the sinking attitude, flight path bends over */
		{
			real e=FlyByEase(u);
			st->speed=FLYBY_SPEED+(FLYBY_LEAF_SPEED-FLYBY_SPEED)*e;
			pitch=pitchIn+(FLYBY_LEAF_PITCH-pitchIn)*e;
			path=pitchIn+(FLYBY_LEAF_PATH-pitchIn)*e;
		}
		break;
	case 1:   /* swings */
		{
			long n=(long)(step->dist+0.5F);
			real w;
			if(n<1)
			{
				n=1;
			}
			w=(real)sin((double)u*(double)n*YSPI);
			yaw=(real)(step->sgn>=0 ? 1 : -1)*size*w;
			bank=FLYBY_LEAF_ROLL*yaw;
			pitch=FLYBY_LEAF_PITCH-FLYBY_LEAF_DIP*(real)fabs(w);
			st->speed=FLYBY_LEAF_SPEED;
			path=FLYBY_LEAF_PATH;
		}
		break;
	default:  /* recover: nose falls through, speed comes back, flying along the nose again */
		{
			real e=FlyByEase(u);
			st->speed=FLYBY_LEAF_SPEED+(FLYBY_SPEED-FLYBY_LEAF_SPEED)*e;
			pitch=FLYBY_LEAF_PITCH+(FLYBY_LEAF_EXIT_PITCH-FLYBY_LEAF_PITCH)*e;
			path=FLYBY_LEAF_PATH+(FLYBY_LEAF_EXIT_PITCH-FLYBY_LEAF_PATH)*e;
		}
		break;
	}

	/* Move along the flight path (not the nose): heading as at the start */
	va.h=st->a0.h;
	va.p=FLYBY_DEG2UNIT(path);
	va.b=0;
	BiSetPoint(&vec,0,0,st->speed*t);
	BiRotLtoG(&vec,&vec,&va);
	BiAddPoint(&obj->p,&obj->p,&vec);

	obj->a.h=st->a0.h+FLYBY_DEG2UNIT(yaw);
	obj->a.p=FLYBY_DEG2UNIT(pitch);
	obj->a.b=st->a0.b+FLYBY_DEG2UNIT(bank);

	if(st->frame>=nf)
	{
		st->phase++;
		st->frame=0;
		if(st->phase==3)
		{
			obj->a.h=st->a0.h;
			obj->a.p=FLYBY_DEG2UNIT(FLYBY_LEAF_EXIT_PITCH);
			obj->a.b=st->a0.b;
			st->speed=FLYBY_SPEED;
		}
	}
}

/* Cobra. The jet keeps sliding along the line it entered on; the nose is
   pitched up by theta from the entry attitude (about the entry attitude's
   own wing axis, so past 90 deg the tail leads). Worked out from the entry
   attitude every frame; ends exactly at it, at full speed. */
static real FlyByCobraPeak(const FLYBY_STEP *step)
{
	real a=(real)step->angle*360.0F/65536.0F;
	return (a>0.0F ? a : FLYBY_DEFAULT_COBRA_DEG);
}

static long FlyByCobraFrames(const FLYBY_STEP *step,int phase,real t)
{
	real peak=FlyByCobraPeak(step);
	real rate=(step->rate>0.0F ? step->rate : FLYBY_COBRA_RATE_DEG);
	real T;
	switch(phase)
	{
	case 0:  T=peak/rate; break;
	case 1:  T=FLYBY_COBRA_HOLD_TIME; break;
	case 2:  T=peak/(rate*FLYBY_COBRA_DOWN_FACTOR); break;
	default: T=FLYBY_COBRA_RECOVER_TIME; break;
	}
	{
		long f=(long)(T/t+0.5F);
		return (f<1 ? 1 : f);
	}
}

static void FlyByCobraFrame(FLYBY_STEPSTATE *st,const FLYBY_STEP *step,BIPOSATT *obj,real t)
{
	real peak=FlyByCobraPeak(step),theta,u,e;
	long nf=FlyByCobraFrames(step,st->phase,t);
	BIVECTOR vec,eye,up;
	double th;

	st->frame++;
	u=(real)st->frame/(real)nf;
	e=FlyByEase(u);
	switch(st->phase)
	{
	case 0:   /* nose up, speed bleeds off */
		theta=peak*e;
		st->speed=FLYBY_SPEED+(FLYBY_COBRA_SPEED-FLYBY_SPEED)*e;
		break;
	case 1:   /* hold at the top */
		theta=peak;
		st->speed=FLYBY_COBRA_SPEED;
		break;
	case 2:   /* nose back down */
		theta=peak*(1.0F-e);
		st->speed=FLYBY_COBRA_SPEED;
		break;
	default:  /* speed up along the nose again */
		theta=0.0F;
		st->speed=FLYBY_COBRA_SPEED+(FLYBY_SPEED-FLYBY_COBRA_SPEED)*e;
		break;
	}

	/* Slide along the entry line */
	BiSetPoint(&vec,0,0,st->speed*t);
	BiRotLtoG(&vec,&vec,&st->a0);
	BiAddPoint(&obj->p,&obj->p,&vec);

	/* Nose pitched up by theta */
	th=(double)theta*YSPI/180.0;
	BiSetPoint(&eye,0.0,sin(th),cos(th));
	BiSetPoint(&up,0.0,cos(th),-sin(th));
	BiRotLtoG(&eye,&eye,&st->a0);
	BiRotLtoG(&up,&up,&st->a0);
	BiVectorToAngle(&obj->a,&eye,&up);

	if(st->frame>=nf)
	{
		st->phase++;
		st->frame=0;
		if(st->phase==4)
		{
			obj->a=st->a0;
			st->speed=FLYBY_SPEED;
		}
	}
}

/* Cobra spin (user, 2026-11-26): pull up past vertical as in the cobra,
   then the airframe yaws 180 deg about its own vertical axis (a flat spin
   relative to the jet), which brings the nose down, forward and inverted;
   then the nose comes up to level while the jet rolls 180 deg upright.
   All the while it slides on along the line it entered on, slowing and
   sinking. Worked out in the entry attitude's frame every frame; ends
   exactly at the entry attitude, lower, at full speed. sgn +1 = the nose
   swings to the pilot's left. */
static real FlyByCspinPeak(const FLYBY_STEP *step)
{
	real a=(real)step->angle*360.0F/65536.0F;
	return (a>0.0F ? a : FLYBY_DEFAULT_CSPIN_DEG);
}

static long FlyByCspinFrames(const FLYBY_STEP *step,int phase,real t)
{
	real peak=FlyByCspinPeak(step);
	real rate=(step->rate>0.0F ? step->rate : FLYBY_COBRA_RATE_DEG);
	real T;
	switch(phase)
	{
	case 0:  T=peak/rate; break;                                     /* pull up */
	case 1:  T=180.0F/FLYBY_CSPIN_TURN_RATE; break;                    /* flat spin */
	case 2:  T=(180.0F-peak)/(rate*FLYBY_COBRA_DOWN_FACTOR);           /* nose up, roll upright */
	         if(T<FLYBY_CSPIN_ROLL_TIME)
	         {
	             T=FLYBY_CSPIN_ROLL_TIME;
	         }
	         break;
	default: T=FLYBY_CSPIN_RECOVER_TIME; break;                        /* speed back */
	}
	{
		long f=(long)(T/t+0.5F);
		return (f<1 ? 1 : f);
	}
}

static void FlyByCspinFrame(FLYBY_STEPSTATE *st,const FLYBY_STEP *step,BIPOSATT *obj,real t)
{
	real peak=FlyByCspinPeak(step),u,e,sink=0.0F;
	long nf=FlyByCspinFrames(step,st->phase,t);
	double sg=(step->sgn>=0 ? 1.0 : -1.0),th,a,c,s;
	double ex,ey,ez,ux,uy,uz;   /* nose and up in the entry frame (x right, y up, z ahead) */
	BIVECTOR vec,eye,up;

	st->frame++;
	u=(real)st->frame/(real)nf;
	e=FlyByEase(u);
	th=(double)peak*YSPI/180.0;
	switch(st->phase)
	{
	case 0:   /* pull up past vertical, speed bleeds off */
		a=th*(double)e;
		ex=0.0; ey=sin(a);  ez=cos(a);
		ux=0.0; uy=cos(a);  uz=-sin(a);
		st->speed=FLYBY_SPEED+(FLYBY_CSPIN_TOP_SPEED-FLYBY_SPEED)*e;
		break;
	case 1:   /* yaw 180 about the jet's own up axis: nose swings sideways, then down */
		a=YSPI*(double)e;
		c=cos(a);
		s=sin(a);
		ux=0.0; uy=cos(th); uz=-sin(th);                 /* unchanged */
		ex=-sg*s; ey=sin(th)*c; ez=cos(th)*c;            /* peak nose turned toward the side */
		st->speed=FLYBY_CSPIN_TOP_SPEED+(FLYBY_CSPIN_SPIN_SPEED-FLYBY_CSPIN_TOP_SPEED)*e;
		sink=FLYBY_CSPIN_SINK*e;
		break;
	case 2:   /* nose up to level while rolling 180 back upright */
		{
			double p=-(YSPI-th)*(1.0-(double)e);         /* -(180-peak) .. 0 */
			double phi=YSPI*(1.0-(double)e);             /* 180 .. 0 deg of roll */
			ex=0.0; ey=sin(p); ez=cos(p);
			ux=sg*sin(phi);                              /* upright up, rolled about the nose */
			uy=cos(p)*cos(phi);
			uz=-sin(p)*cos(phi);
			st->speed=FLYBY_CSPIN_SPIN_SPEED+(FLYBY_CSPIN_PULL_SPEED-FLYBY_CSPIN_SPIN_SPEED)*e;
			sink=FLYBY_CSPIN_SINK*(1.0F-e)+FLYBY_CSPIN_DIVE_SINK*(real)sin((double)u*YSPI);
		}
		break;
	default:  /* level, speed back along the nose */
		ex=0.0; ey=0.0; ez=1.0;
		ux=0.0; uy=1.0; uz=0.0;
		st->speed=FLYBY_CSPIN_PULL_SPEED+(FLYBY_SPEED-FLYBY_CSPIN_PULL_SPEED)*e;
		break;
	}

	/* Slide along the entry line, and sink */
	BiSetPoint(&vec,0,0,st->speed*t);
	BiRotLtoG(&vec,&vec,&st->a0);
	vec.y-=sink*t;
	BiAddPoint(&obj->p,&obj->p,&vec);

	BiSetPoint(&eye,ex,ey,ez);
	BiSetPoint(&up,ux,uy,uz);
	BiRotLtoG(&eye,&eye,&st->a0);
	BiRotLtoG(&up,&up,&st->a0);
	BiVectorToAngle(&obj->a,&eye,&up);

	if(st->frame>=nf)
	{
		st->phase++;
		st->frame=0;
		if(st->phase==4)
		{
			obj->a=st->a0;
			st->speed=FLYBY_SPEED;
		}
	}
}

/* Nose and up of the entry frame (x right, y up, z ahead) turned to world
   by the entry attitude, and made the attitude. */
static void FlyBySetEntryAttitude(BIANGLE *a,const BIANGLE *a0,double ex,double ey,double ez,double ux,double uy,double uz)
{
	BIVECTOR eye,up;
	BiSetPoint(&eye,ex,ey,ez);
	BiSetPoint(&up,ux,uy,uz);
	BiRotLtoG(&eye,&eye,a0);
	BiRotLtoG(&up,&up,a0);
	BiVectorToAngle(a,&eye,&up);
}

/* Move dist along the entry frame's direction pitched up by p radians. */
static void FlyByMoveEntryPitch(BIPOSATT *obj,const BIANGLE *a0,double p,real dist)
{
	BIVECTOR vec;
	BiSetPoint(&vec,0.0,sin(p)*dist,cos(p)*dist);
	BiRotLtoG(&vec,&vec,a0);
	BiAddPoint(&obj->p,&obj->p,&vec);
}

/* v turned by angle t about the unit axis k (Rodrigues). */
static void FlyByTurnAbout(double v[3],const double k[3],double t)
{
	double c=cos(t),s=sin(t),d=v[0]*k[0]+v[1]*k[1]+v[2]*k[2],w[3];
	w[0]=v[0]*c+(k[1]*v[2]-k[2]*v[1])*s+k[0]*d*(1.0-c);
	w[1]=v[1]*c+(k[2]*v[0]-k[0]*v[2])*s+k[1]*d*(1.0-c);
	w[2]=v[2]*c+(k[0]*v[1]-k[1]*v[0])*s+k[2]*d*(1.0-c);
	v[0]=w[0];
	v[1]=w[1];
	v[2]=w[2];
}

static long FlyByFramesFor(real T,real t)
{
	long f=(long)(T/t+0.5F);
	return (f<1 ? 1 : f);
}

/* Split-throttle pirouette (user, 2026-11-27). The climb angle A, then the
   nose goes round 180 deg about the entry line (the nose sweeps sideways
   across the horizon to A nose-down) while the jet rolls 180 deg about its
   nose so it comes out upright; the flight path arcs over from +A to -A.
   Worked out in the entry frame; ends exactly at the entry attitude. */
static real FlyByPiroAngle(const FLYBY_STEP *step)
{
	real a=(real)step->angle*360.0F/65536.0F;
	return (a>0.0F ? a : FLYBY_DEFAULT_PIRO_DEG);
}

static long FlyByPiroFrames(const FLYBY_STEP *step,int phase,real t)
{
	real A=FlyByPiroAngle(step);
	real rate=(step->rate>0.0F ? step->rate : FLYBY_PIRO_RATE_DEG);
	switch(phase)
	{
	case 0:  return FlyByFramesFor(A/FLYBY_PIRO_PULL_RATE,t);
	case 1:  return FlyByFramesFor(FLYBY_PIRO_CLIMB_TIME,t);
	case 2:  return FlyByFramesFor(180.0F/rate,t);
	case 3:  return FlyByFramesFor(A/FLYBY_PIRO_OUT_RATE,t);
	}
	return FlyByFramesFor(FLYBY_PIRO_RECOVER_TIME,t);
}

static void FlyByPiroFrame(FLYBY_STEPSTATE *st,const FLYBY_STEP *step,BIPOSATT *obj,real t)
{
	double A=(double)FlyByPiroAngle(step)*YSPI/180.0,sg=(step->sgn>=0 ? 1.0 : -1.0);
	long nf=FlyByPiroFrames(step,st->phase,t);
	real u,e;
	double p;

	st->frame++;
	u=(real)st->frame/(real)nf;
	e=FlyByEase(u);
	st->idle=0;
	switch(st->phase)
	{
	case 0:   /* pull up to the climb */
		p=A*(double)e;
		st->speed=FLYBY_SPEED+(FLYBY_PIRO_PULL_SPEED-FLYBY_SPEED)*u;
		break;
	case 1:   /* climb, slowing */
		p=A;
		st->speed=FLYBY_PIRO_PULL_SPEED+(FLYBY_PIRO_TOP_SPEED-FLYBY_PIRO_PULL_SPEED)*u;
		break;
	case 2:   /* throttles split: the nose goes round */
		{
			double n[3],up[3],z[3]={0.0,0.0,1.0},a=sg*YSPI*(double)e,path=A-2.0*A*(double)u;
			n[0]=0.0;  n[1]=sin(A);  n[2]=cos(A);
			up[0]=0.0; up[1]=cos(A); up[2]=-sin(A);
			FlyByTurnAbout(n,z,a);                     /* +: nose to the left (-x) */
			FlyByTurnAbout(up,z,a);
			FlyByTurnAbout(up,n,a);                    /* and roll so it comes out upright */
			st->idle=(int)sg;
			st->speed=FLYBY_PIRO_TOP_SPEED+(FLYBY_PIRO_PIVOT_SPEED-FLYBY_PIRO_TOP_SPEED)*u;
			FlyByMoveEntryPitch(obj,&st->a0,path,st->speed*t);
			FlyBySetEntryAttitude(&obj->a,&st->a0,n[0],n[1],n[2],up[0],up[1],up[2]);
		}
		goto next;
	case 3:   /* throttles matched: pull out of the dive */
		p=-A*(1.0-(double)e);
		st->speed=FLYBY_PIRO_PIVOT_SPEED+(FLYBY_PIRO_OUT_SPEED-FLYBY_PIRO_PIVOT_SPEED)*u;
		break;
	default:  /* level, speed back */
		p=0.0;
		st->speed=FLYBY_PIRO_OUT_SPEED+(FLYBY_SPEED-FLYBY_PIRO_OUT_SPEED)*e;
		break;
	}
	FlyByMoveEntryPitch(obj,&st->a0,p,st->speed*t);
	FlyBySetEntryAttitude(&obj->a,&st->a0,0.0,sin(p),cos(p),0.0,cos(p),-sin(p));
next:
	if(st->frame>=nf)
	{
		st->phase++;
		st->frame=0;
		if(st->phase==5)
		{
			obj->a=st->a0;
			st->speed=FLYBY_SPEED;
			st->idle=0;
		}
	}
}

/* Kvochur's bell (user, 2026-11-27). Pull up to the bell angle B, climb
   until the speed is gone, slide back tail first, then the nose falls
   forward (toward the belly) through the horizon to the dive angle; dive,
   pull out level, speed up. Ends exactly at the entry attitude. */
static real FlyByBellAngle(const FLYBY_STEP *step)
{
	real a=(real)step->angle*360.0F/65536.0F;
	return (a>0.0F ? a : FLYBY_DEFAULT_BELL_DEG);
}

static long FlyByBellFrames(const FLYBY_STEP *step,int phase,real t)
{
	real B=FlyByBellAngle(step);
	real rate=(step->rate>0.0F ? step->rate : FLYBY_BELL_RATE_DEG);
	switch(phase)
	{
	case 0:  return FlyByFramesFor(B/rate,t);
	case 1:  return FlyByFramesFor(FLYBY_BELL_CLIMB_TIME,t);
	case 2:  return FlyByFramesFor(FLYBY_BELL_SLIDE_TIME,t);
	case 3:  return FlyByFramesFor((B+FLYBY_BELL_DIVE_DEG)/FLYBY_BELL_DROP_RATE,t);
	case 4:  return FlyByFramesFor(FLYBY_BELL_DIVE_DEG/FLYBY_BELL_OUT_RATE,t);
	}
	return FlyByFramesFor(FLYBY_BELL_RECOVER_TIME,t);
}

static void FlyByBellFrame(FLYBY_STEPSTATE *st,const FLYBY_STEP *step,BIPOSATT *obj,real t)
{
	double B=(double)FlyByBellAngle(step)*YSPI/180.0,D=(double)FLYBY_BELL_DIVE_DEG*YSPI/180.0;
	long nf=FlyByBellFrames(step,st->phase,t);
	real u,e;
	double p,path;

	st->frame++;
	u=(real)st->frame/(real)nf;
	e=FlyByEase(u);
	switch(st->phase)
	{
	case 0:   /* pull up */
		p=B*(double)e;
		path=p;
		st->speed=FLYBY_SPEED+(FLYBY_BELL_PULL_SPEED-FLYBY_SPEED)*u;
		break;
	case 1:   /* climb until it stops (the speed runs out evenly) */
		p=B;
		path=B;
		st->speed=FLYBY_BELL_PULL_SPEED*(1.0F-u);
		break;
	case 2:   /* slide back tail first: size meters, speeding up then stopping */
		{
			real slide=(step->size>=0.0F ? step->size : FLYBY_DEFAULT_BELL_SLIDE);
			real T=(real)nf*t;
			p=B;
			path=B;
			/* -v(u) = 2*slide/T * sin^2-ish: here (pi/2)(slide/T) sin(pi u), which covers slide meters */
			st->speed=-(real)(YSPI*0.5*(double)slide/(double)T*sin((double)u*YSPI));
		}
		break;
	case 3:   /* the nose falls forward through the horizon; it starts to fall */
		p=B-(B+D)*(double)e;
		path=-YSPI*0.5;                                 /* falling straight down */
		st->speed=FLYBY_BELL_DROP_SPEED*u;
		break;
	case 4:   /* dive, pull out level */
		p=-D*(1.0-(double)e);
		path=p;
		st->speed=FLYBY_BELL_DROP_SPEED+(FLYBY_BELL_OUT_SPEED-FLYBY_BELL_DROP_SPEED)*u;
		break;
	default:  /* level, speed back */
		p=0.0;
		path=0.0;
		st->speed=FLYBY_BELL_OUT_SPEED+(FLYBY_SPEED-FLYBY_BELL_OUT_SPEED)*e;
		break;
	}
	FlyByMoveEntryPitch(obj,&st->a0,path,st->speed*t);
	FlyBySetEntryAttitude(&obj->a,&st->a0,0.0,sin(p),cos(p),0.0,cos(p),-sin(p));
	if(st->frame>=nf)
	{
		st->phase++;
		st->frame=0;
		if(st->phase==6)
		{
			obj->a=st->a0;
			st->speed=FLYBY_SPEED;
		}
	}
}

/* One frame. Classic steps: the same arithmetic, in the same order, as the
   loops in flyby2_s.c (move 100 m/s * t along the nose, then turn by a
   whole number of angle units). Other steps turn at their own rate and
   the last frame turns only what is left, so they end exactly. */
void FlyByStepFrame(FLYBY_STEPSTATE *st,const FLYBY_STEP *step,BIPOSATT *obj,real t)
{
	real vel=t*FLYBY_SPEED;
	long d;
	int classic=FlyByStepIsClassic(step);

	if(step->op==FLYBY_STEP_LEAF)
	{
		FlyByLeafFrame(st,step,obj,t);
		return;
	}
	if(step->op==FLYBY_STEP_COBRA)
	{
		FlyByCobraFrame(st,step,obj,t);
		return;
	}
	if(step->op==FLYBY_STEP_CSPIN)
	{
		FlyByCspinFrame(st,step,obj,t);
		return;
	}
	if(step->op==FLYBY_STEP_PIROUETTE)
	{
		FlyByPiroFrame(st,step,obj,t);
		return;
	}
	if(step->op==FLYBY_STEP_BELL)
	{
		FlyByBellFrame(st,step,obj,t);
		return;
	}
	if(step->op==FLYBY_STEP_HAMMERHEAD)
	{
		real D=FlyByHammerDist(step);
		real v0=FLYBY_SPEED,v1=FLYBY_HAMMER_SLOWEST;
		real s,move;
		switch(st->phase)
		{
		case 0:   /* slow down evenly over D meters */
			s=D-st->dist;
			st->speed=(real)sqrt(BiLarger(v1*v1,v0*v0-(v0*v0-v1*v1)*s/D));
			move=st->speed*t;
			FlyByProceed(obj,move);
			st->dist-=move;
			if(st->dist<=0)
			{
				st->phase=1;
			}
			break;
		case 1:   /* pivot, nearly stopped */
			FlyByProceed(obj,v1*t);
			d=FlyByUnitsPerFrameT(step,t);
			if(d>st->ctr)
			{
				d=st->ctr;
			}
			BiPitchUp(&obj->a,&obj->a,0,step->sgn*d);
			st->ctr-=d;
			if(st->ctr<=0)
			{
				st->phase=2;
				st->dist=D;
			}
			break;
		case 2:   /* speed up evenly over D meters */
			s=D-st->dist;
			st->speed=(real)sqrt(BiSmaller(v0*v0,v1*v1+(v0*v0-v1*v1)*s/D));
			move=st->speed*t;
			FlyByProceed(obj,move);
			st->dist-=move;
			if(st->dist<=0)
			{
				st->phase=3;
			}
			break;
		default:
			st->phase=3;
			break;
		}
		return;
	}

	FlyByProceed(obj,vel);
	if(step->op==FLYBY_STEP_AHEAD)
	{
		st->dist-=vel;
		return;
	}

	d=FlyByUnitsPerFrameT(step,t);
	if(classic!=BI_TRUE && d>st->ctr)
	{
		d=st->ctr;   /* end exactly */
	}
	switch(step->op)
	{
	case FLYBY_STEP_PITCH:
		BiPitchUp(&obj->a,&obj->a,step->sgn*d,0);
		break;
	case FLYBY_STEP_BANK:
		obj->a.b+=step->sgn*d;
		break;
	case FLYBY_STEP_TURN:
		obj->a.h+=step->sgn*d;
		break;
	case FLYBY_STEP_YAW:
		BiPitchUp(&obj->a,&obj->a,0,step->sgn*d);
		break;
	case FLYBY_STEP_BARREL:
		st->done+=d;
		FlyByBarrelAttitude(&obj->a,st,step);
		break;
	default:
		break;
	}
	st->ctr-=d;
}
