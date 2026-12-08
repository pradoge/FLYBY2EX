/* Exhaust glow flicker. See glow.h. */

#include <windows.h>

#include <impulse.h>

#include "lineup.h"
#include "glow.h"

/* The glow colors. With the default swings (glow.h) the hotter shades are
   the user's tuning in the phone viewer, 2026-11-25:
     red 992 -> 17376 (r31 g16 b0)     orange 17376 -> 23523 (r31 g22 b3)
     light orange 17384 -> 23531       deep orange 12256 -> 18403
     salmon 24559 -> 30706 (r31 g29 b18) */
static const int FlyByGlowColors[]=
{
	FLYBY_GLOW_RED,FLYBY_GLOW_ORANGE,FLYBY_GLOW_LIGHTORANGE,FLYBY_GLOW_DEEPORANGE,FLYBY_GLOW_SALMON
};
#define FLYBY_GLOW_NUM_COLORS ((int)(sizeof(FlyByGlowColors)/sizeof(FlyByGlowColors[0])))

static int FlyByGlowIsColor(int col15)
{
	int i;
	for(i=0; i<FLYBY_GLOW_NUM_COLORS; i++)
	{
		if(FlyByGlowColors[i]==col15)
		{
			return 1;
		}
	}
	return 0;
}

int FlyByGlowDefaultSwing10(int col15)
{
	if(col15==FLYBY_GLOW_RED)
	{
		return FLYBY_GLOW_SWING10_RED;
	}
	return (FlyByGlowIsColor(col15) ? FLYBY_GLOW_SWING10_OTHER : 0);
}

/* round(x/10) for x>=0, halves up (the phone viewer's floor(x+.5)). */
static int FlyByGlowRoundTenths(int x)
{
	return (x+5)/10;
}

int FlyByGlowAlternateSwing(int col15,int swing10)
{
	int g=(col15>>10)&31,r=(col15>>5)&31,b=col15&31;
	if(!FlyByGlowIsColor(col15))
	{
		return col15;
	}
	if(swing10<0)
	{
		swing10=0;
	}
	g+=FlyByGlowRoundTenths(2*swing10);
	if(col15!=FLYBY_GLOW_RED)
	{
		b+=FlyByGlowRoundTenths(swing10);
	}
	g=(g<31 ? g : 31);
	b=(b<31 ? b : 31);
	return (g<<10)|(r<<5)|b;
}

int FlyByGlowAlternate(int col15)
{
	return FlyByGlowAlternateSwing(col15,FlyByGlowDefaultSwing10(col15));
}

/* Same conversion as the SRF loader (imodel.c), so the colors compare equal. */
static void FlyByGlowColor(BICOLOR *col,int col15)
{
	col->g=(unsigned)(((col15>>10)&31)*255/31);
	col->r=(unsigned)(((col15>> 5)&31)*255/31);
	col->b=(unsigned)(((col15    )&31)*255/31);
}

static int FlyByGlowSameColor(const BICOLOR *a,const BICOLOR *b)
{
	return (a->r==b->r && a->g==b->g && a->b==b->b);
}

static const int FlyByGlowLadder[]=
{
	FLYBY_GLOW_RED,FLYBY_GLOW_DEEPORANGE,FLYBY_GLOW_ORANGE,FLYBY_GLOW_LIGHTORANGE,FLYBY_GLOW_SALMON,FLYBY_GLOW_YELLOW
};
#define FLYBY_GLOW_LADDER_N ((int)(sizeof(FlyByGlowLadder)/sizeof(FlyByGlowLadder[0])))

int FlyByGlowIdleColor(int col15)
{
	int i;
	for(i=0; i<FLYBY_GLOW_LADDER_N; i++)
	{
		if(FlyByGlowLadder[i]==col15)
		{
			i+=FLYBY_GLOW_IDLE_RUNGS;
			return FlyByGlowLadder[i<FLYBY_GLOW_LADDER_N ? i : FLYBY_GLOW_LADDER_N-1];
		}
	}
	return col15;
}

/* Which engine each glow face belongs to (the mean x of its corners: the
   NOR center is (0,0,0) on faces without one), its own colors, and the
   idle color. */
static void FlyByGlowRemember(FLYBY_GLOW *glow,const BISRF *srf,int col15)
{
	int i;
	glow->idle=0;
	FlyByGlowColor(&glow->idleCol,FlyByGlowIdleColor(col15));
	for(i=0; i<glow->n; i++)
	{
		const BISRFPOLYGON *p=&srf->p[glow->face[i]];
		real x=0.0F;
		int k;
		for(k=0; k<p->nVt; k++)
		{
			x+=srf->v[p->vt[k]].p.x;
		}
		if(p->nVt>0)
		{
			x/=(real)p->nVt;
		}
		glow->side[i]=(x<-0.01F ? -1 : (x>0.01F ? 1 : 0));
		glow->col[i]=p->col;
		glow->hot[i]=p->glowCol;
	}
}

void FlyByGlowSplit(FLYBY_GLOW *glow,BISRF *srf,int idle)
{
	int i,side=(idle>0 ? -1 : (idle<0 ? 1 : 0));
	if(idle==glow->idle)
	{
		return;
	}
	for(i=0; i<glow->n; i++)
	{
		BISRFPOLYGON *p=&srf->p[glow->face[i]];
		if(side!=0 && glow->side[i]==side)
		{
			p->col=glow->idleCol;   /* steady: no hotter half */
			p->glowCol=glow->idleCol;
		}
		else
		{
			p->col=glow->col[i];
			p->glowCol=glow->hot[i];
		}
	}
	glow->idle=idle;
}

void FlyByGlowFind(FLYBY_GLOW *glow,BISRF *srf,int col15)
{
	FlyByGlowFindTuned(glow,srf,col15,-1,-1,-1,-1);
}

void FlyByGlowFindTuned(FLYBY_GLOW *glow,BISRF *srf,int col15,int swing10,int steps,int blink,int on)
{
	int i;
	BICOLOR base,alt;
	glow->n=0;
	glow->idle=0;
	glow->on=(on!=0 ? 1 : 0);   /* -1: on */
	glow->blink=(blink>=1 ? blink : FLYBY_GLOW_BLINK);
	if(swing10<0)
	{
		swing10=FlyByGlowDefaultSwing10(col15);
	}
	if(steps<1)
	{
		steps=FLYBY_GLOW_MIN_STEPS;
	}
	if(col15==FLYBY_GLOW_NONE || srf==NULL)
	{
		return;
	}
	FlyByGlowColor(&base,col15);
	FlyByGlowColor(&alt,FlyByGlowAlternateSwing(col15,swing10));
	for(i=0; i<srf->np; i++)
	{
		if(FlyByGlowSameColor(&srf->p[i].col,&base))
		{
			if(glow->n>=FLYBY_GLOW_MAX_FACES)
			{
#ifdef _DEBUG
				OutputDebugStringA("FLYBY2: a model has more than FLYBY_GLOW_MAX_FACES glow faces; the rest stay steady.\n");
#endif
				break;
			}
			srf->p[i].glowCol=alt;
			srf->p[i].glowSteps=steps;
			srf->p[i].glowOn=0;
			glow->face[glow->n++]=i;
		}
	}
	FlyByGlowRemember(glow,srf,col15);
}

void FlyByGlowFindAircraft(FLYBY_GLOW *glow,BISRF *srf,int aircraft,const FLYBY_GLOW_TUNE *tune)
{
	int col15=(0<=aircraft && aircraft<FlyByNumAircraft ? FlyByAircraft[aircraft].glow : FLYBY_GLOW_NONE);
	if(tune==NULL)
	{
		FlyByGlowFindTuned(glow,srf,col15,-1,-1,-1,-1);
	}
	else if(tune->color<0 || tune->color==col15 || !FlyByGlowIsColor(tune->color) || col15==FLYBY_GLOW_NONE)
	{
		FlyByGlowFindTuned(glow,srf,col15,tune->swing10,tune->steps,tune->blink,tune->flicker);
	}
	else
	{
		/* Glow color changed (12e): find the faces by the model's own glow
		   color, then paint them the new color; the hotter shade and the
		   default swing follow the new color. Call on a freshly loaded model
		   (the faces no longer have the old color afterwards). */
		int i,swing10=(tune->swing10>=0 ? tune->swing10 : FlyByGlowDefaultSwing10(tune->color));
		BICOLOR col,alt;
		FlyByGlowFindTuned(glow,srf,col15,swing10,tune->steps,tune->blink,tune->flicker);
		FlyByGlowColor(&col,tune->color);
		FlyByGlowColor(&alt,FlyByGlowAlternateSwing(tune->color,swing10));
		for(i=0; i<glow->n; i++)
		{
			srf->p[glow->face[i]].col=col;
			srf->p[glow->face[i]].glowCol=alt;
		}
		FlyByGlowRemember(glow,srf,tune->color);
	}
}

int FlyByGlowGuess(const BISRF *srf)
{
	int i,k,found=FLYBY_GLOW_NONE;
	BICOLOR col[FLYBY_GLOW_NUM_COLORS];

	if(srf==NULL)
	{
		return FLYBY_GLOW_NONE;
	}
	for(k=0; k<FLYBY_GLOW_NUM_COLORS; k++)
	{
		FlyByGlowColor(&col[k],FlyByGlowColors[k]);
	}
	for(i=0; i<srf->np; i++)
	{
		for(k=0; k<FLYBY_GLOW_NUM_COLORS; k++)
		{
			if(FlyByGlowSameColor(&srf->p[i].col,&col[k]))
			{
				if(found!=FLYBY_GLOW_NONE && found!=FlyByGlowColors[k])
				{
					return FLYBY_GLOW_NONE;   /* Two glow colors: can't tell which is the glow. */
				}
				found=FlyByGlowColors[k];
			}
		}
	}
	return found;
}

/* The blink is counted from the first call, offset by half a frame, so with
   steady frame timing (frames drawn every 46.875 ms) the shade changes
   between frames and the pattern stays exact. With classic 1997 timing
   (frames 31-62 ms apart) it is the same speed on average but less even. */
/* Half-blinks of one frame since the first call, or -1 without a clock. */
static LONGLONG FlyByGlowTick(void)
{
	static int ready=0;
	static LARGE_INTEGER freq,origin;
	static LONGLONG half,offset;
	LARGE_INTEGER now;

	if(ready==0)
	{
		if(QueryPerformanceFrequency(&freq)==0 || freq.QuadPart<=0)
		{
			return -1;
		}
		half=freq.QuadPart*FLYBY_GLOW_HALF_USEC/1000000;
		offset=freq.QuadPart*FLYBY_GLOW_FRAME_USEC/2000000;  /* half a frame */
		if(half<=0)
		{
			return -1;
		}
		QueryPerformanceCounter(&origin);
		ready=1;
	}
	QueryPerformanceCounter(&now);
	return (now.QuadPart-origin.QuadPart+offset)/half;
}

int FlyByGlowPhase(void)
{
	LONGLONG tick=FlyByGlowTick();
	return (tick<0 ? 0 : (int)(tick&1));
}

int FlyByGlowPhaseOf(const FLYBY_GLOW *glow)
{
	LONGLONG tick;
	if(glow==NULL || glow->on==0)
	{
		return 0;
	}
	tick=FlyByGlowTick();
	if(tick<0)
	{
		return 0;
	}
	return (int)((tick/(glow->blink>=1 ? glow->blink : 1))&1);
}

void FlyByGlowApply(const FLYBY_GLOW *glow,BISRF *srf,int phase)
{
	int i,on=(phase!=0 ? 1 : 0);
	for(i=0; i<glow->n; i++)
	{
		srf->p[glow->face[i]].glowOn=on;
	}
}
