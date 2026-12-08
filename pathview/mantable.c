/* Editable copy of the maneuver table, and reading/writing
   flyby2_s/maneuver_table.h (see mantable.h). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#include <impulse.h>

#include "maneuver.h"
#include "mantable.h"
#include "flown.h"
#include <bistr.h>

/***************************************************************************/

/* The 1997 maneuvers (flyby2_s.c FlyByStraight ... FlyBy360 of the
   original program). They are fixed: the editor can hide them but not
   change them (Copy makes an editable one), and the settings file can
   only hide or show them. Kept here so any of them can be restored. */
#define O_AHEAD(d)   {FLYBY_STEP_AHEAD,(real)(d),0,0,0,0}
#define O_PITCH(a,s) {FLYBY_STEP_PITCH,0,(a),(s),0,0}
#define O_BANK(a,s)  {FLYBY_STEP_BANK ,0,(a),(s),0,0}
#define O_TURN(a,s)  {FLYBY_STEP_TURN ,0,(a),(s),0,0}

static const FLYBY_STEP OrgStraight[]={O_AHEAD(1000)};
static const FLYBY_STEP OrgRoll[]={O_AHEAD(300),O_BANK(65536,1),O_AHEAD(300)};
static const FLYBY_STEP OrgLoop[]={O_AHEAD(500),O_PITCH(65536,1),O_AHEAD(500)};
static const FLYBY_STEP OrgClimb[]={O_AHEAD(450),O_PITCH(12800,1),O_AHEAD(500)};
static const FLYBY_STEP OrgEight[]=
{
	O_AHEAD(400),O_PITCH(0x4000,1),O_AHEAD(50),O_PITCH(0x6000,1),O_BANK(0x18000,1),
	O_PITCH(0x6000,1),O_AHEAD(50),O_PITCH(0x6000,1),O_BANK(0x18000,1),O_PITCH(0x2000,1),
	O_AHEAD(400)
};
static const FLYBY_STEP Org360[]={O_AHEAD(450),O_BANK(12800,1),O_TURN(65536,1),O_BANK(12800,-1),O_AHEAD(500)};

#define O_N(a) ((int)(sizeof(a)/sizeof(a[0])))
#define O_H FLYBY_DEFAULT_START_HEIGHT
static const FLYBY_MANEUVER MtOrg[]=
{
	{"STRAIGHT","Straight 1997",O_H,O_N(OrgStraight),OrgStraight,1},
	{"ROLL"    ,"Roll 1997"    ,O_H,O_N(OrgRoll)    ,OrgRoll,1},
	{"LOOP"    ,"Loop 1997"    ,O_H,O_N(OrgLoop)    ,OrgLoop,1},
	{"CLIMB"   ,"Climb 1997"   ,O_H,O_N(OrgClimb)   ,OrgClimb,1},
	{"EIGHT"   ,"Eight 1997"   ,O_H,O_N(OrgEight)   ,OrgEight,1},
	{"TURN360" ,"360 turn 1997",O_H,O_N(Org360)     ,Org360,1},
};

const FLYBY_MANEUVER *MtOriginal(const char *key)
{
	int i;
	for(i=0; i<O_N(MtOrg); i++)
	{
		if(strcmp(MtOrg[i].key,key)==0)
		{
			return &MtOrg[i];
		}
	}
	return NULL;
}

/***************************************************************************/

static void MtCopyMan(MTMAN *man,const char *key,const char *name,real startHeight,const FLYBY_STEP *step,int nStep,int show)
{
	int i;
	BiStrCopy(man->key,sizeof(man->key),key);
	MtSetName(man,name);
	man->startHeight=startHeight;
	man->show=(show!=0);
	man->nStep=(nStep<MT_MAX_STEP ? nStep : MT_MAX_STEP);
	for(i=0; i<man->nStep; i++)
	{
		man->step[i]=step[i];
	}
}

void MtFromCompiled(MTLIST *lst)
{
	int i;
	lst->n=0;
	for(i=0; i<FlyByNumManeuver && lst->n<MT_MAX_MANEUVER; i++)
	{
		const FLYBY_MANEUVER *m=&FlyByManeuver[i];
		MtCopyMan(&lst->man[lst->n++],m->key,m->name,m->startHeight,m->step,m->nStep,m->show);
	}
}

int MtSameStep(const FLYBY_STEP *a,const FLYBY_STEP *b)
{
	if(a->op!=b->op)
	{
		return BI_FALSE;
	}
	if(a->op==FLYBY_STEP_AHEAD)
	{
		return (a->dist==b->dist ? BI_TRUE : BI_FALSE);
	}
	if((a->sgn<0)!=(b->sgn<0) || a->rate!=b->rate)
	{
		return BI_FALSE;
	}
	if(a->op==FLYBY_STEP_HAMMERHEAD)
	{
		return (a->dist==b->dist ? BI_TRUE : BI_FALSE);
	}
	if(a->op==FLYBY_STEP_LEAF)
	{
		return (a->dist==b->dist && a->size==b->size ? BI_TRUE : BI_FALSE);
	}
	if((a->op==FLYBY_STEP_BARREL || a->op==FLYBY_STEP_BELL) && a->size!=b->size)
	{
		return BI_FALSE;
	}
	return (a->angle==b->angle ? BI_TRUE : BI_FALSE);
}

int MtEqual(const MTLIST *a,const MTLIST *b)
{
	int i,j;
	if(a->n!=b->n)
	{
		return BI_FALSE;
	}
	for(i=0; i<a->n; i++)
	{
		const MTMAN *p=&a->man[i],*q=&b->man[i];
		if(strcmp(p->key,q->key)!=0 || strcmp(p->name,q->name)!=0 || p->nStep!=q->nStep ||
		   p->startHeight!=q->startHeight || p->show!=q->show)
		{
			return BI_FALSE;
		}
		for(j=0; j<p->nStep; j++)
		{
			if(MtSameStep(&p->step[j],&q->step[j])!=BI_TRUE)
			{
				return BI_FALSE;
			}
		}
	}
	return BI_TRUE;
}

/***************************************************************************/

void MtSetName(MTMAN *man,const char *name)
{
	int i,n=0;
	for(i=0; name[i]!=0 && n<MT_NAME_LEN-1; i++)
	{
		char c=name[i];
		if(c=='"' || c=='\\')
		{
			c='\'';
		}
		else if((unsigned char)c<0x20)
		{
			c=' ';
		}
		man->name[n++]=c;
	}
	man->name[n]=0;
}

static int MtKeyUsed(const MTLIST *lst,const char *key)
{
	int i;
	for(i=0; i<lst->n; i++)
	{
		if(strcmp(lst->man[i].key,key)==0)
		{
			return BI_TRUE;
		}
	}
	return BI_FALSE;
}

/* Key from a display name: capitals, digits and _, unique in the list. */
static void MtMakeKey(char *key,int size,const MTLIST *lst,const char *name)
{
	char base[MT_KEY_LEN];
	int i,n=0,k;
	for(i=0; name[i]!=0 && n<MT_KEY_LEN-6; i++)
	{
		unsigned char c=(unsigned char)name[i];
		if(isalnum(c))
		{
			base[n++]=(char)toupper(c);
		}
		else if(n>0 && base[n-1]!='_')
		{
			base[n++]='_';
		}
	}
	while(n>0 && base[n-1]=='_')
	{
		n--;
	}
	base[n]=0;
	if(n==0 || isdigit((unsigned char)base[0]))
	{
		char tmp[MT_KEY_LEN+8];
		snprintf(tmp,sizeof(tmp),"M%s",base);
		BiStrCopy(base,sizeof(base),tmp);
	}
	BiStrCopy(key,size,base);
	for(k=2; MtKeyUsed(lst,key)==BI_TRUE && k<1000; k++)
	{
		char num[MT_KEY_LEN+16];
		snprintf(num,sizeof(num),"%s_%d",base,k);
		BiStrCopy(key,size,num);
	}
}

int MtAdd(MTLIST *lst,int at,const char *name,real startHeight,const FLYBY_STEP *step,int nStep)
{
	int i;
	char key[MT_KEY_LEN];
	if(lst->n>=MT_MAX_MANEUVER)
	{
		return -1;
	}
	if(at<0 || at>lst->n)
	{
		at=lst->n;
	}
	MtMakeKey(key,sizeof(key),lst,name);
	for(i=lst->n; i>at; i--)
	{
		lst->man[i]=lst->man[i-1];
	}
	lst->n++;
	MtCopyMan(&lst->man[at],key,name,startHeight,step,nStep,1);
	return at;
}

void MtDelete(MTLIST *lst,int at)
{
	int i;
	if(at<0 || at>=lst->n)
	{
		return;
	}
	for(i=at; i<lst->n-1; i++)
	{
		lst->man[i]=lst->man[i+1];
	}
	lst->n--;
}

int MtInsertStep(MTMAN *man,int at,const FLYBY_STEP *step)
{
	int i;
	if(man->nStep>=MT_MAX_STEP)
	{
		return -1;
	}
	if(at<0 || at>man->nStep)
	{
		at=man->nStep;
	}
	for(i=man->nStep; i>at; i--)
	{
		man->step[i]=man->step[i-1];
	}
	man->step[at]=*step;
	man->nStep++;
	return at;
}

void MtDeleteStep(MTMAN *man,int at)
{
	int i;
	if(at<0 || at>=man->nStep)
	{
		return;
	}
	for(i=at; i<man->nStep-1; i++)
	{
		man->step[i]=man->step[i+1];
	}
	man->nStep--;
}

void MtSwapSteps(MTMAN *man,int a,int b)
{
	FLYBY_STEP t;
	if(a<0 || b<0 || a>=man->nStep || b>=man->nStep)
	{
		return;
	}
	t=man->step[a];
	man->step[a]=man->step[b];
	man->step[b]=t;
}

/***************************************************************************/

int MtStepFrames(const FLYBY_STEP *step)
{
	/* Fly the step on its own and count the frames. */
	int n=0;
	BIPOSATT obj;
	FLYBY_STEPSTATE st;
	memset(&obj,0,sizeof(obj));
	FlyByStepBegin(&st,step,&obj);
	while(FlyByStepActive(&st,step)==BI_TRUE && n<1000000)
	{
		FlyByStepFrame(&st,step,&obj,FLYBY_FRAME_TIME);
		n++;
	}
	return n;
}

static int MtStepped=0;

void MtSetStepped(int stepped)
{
	MtStepped=(stepped!=0);
}

int MtIsFlown(const char *key,const FLYBY_STEP *step,int nStep)
{
	if(MtStepped || (key!=NULL && MtOriginal(key)!=NULL))
	{
		return BI_FALSE;
	}
	return (FlyByFlownSupported(step,nStep) ? BI_TRUE : BI_FALSE);
}

void MtFlownStepInfo(MTFLOWNINFO *info,const FLYBY_STEP *step,int nStep,real startHeight,int sel)
{
	static FLYBY_FLOWN f;   /* about 1 KB; the editor calls this once per step change */
	BIPOSATT obj;
	int n=0;
	info->frames=0;
	info->vMin=0;
	info->vMax=0;
	info->yMin=0;
	info->yMax=0;
	BiSetPoint(&obj.p,0.0,startHeight,500.0);
	BiSetAngle(&obj.a,0x8000,0,0);
	FlyByFlownBegin(&f,step,nStep,&obj);
	while(FlyByFlownActive(&f) && n<FLYBY_FLOWN_MAX_FRAMES)
	{
		FlyByFlownFrame(&f,&obj,FLYBY_FRAME_TIME);
		n++;
		if(f.cur==sel)
		{
			double v=sqrt(f.v[0]*f.v[0]+f.v[1]*f.v[1]+f.v[2]*f.v[2]);
			if(info->frames==0)
			{
				info->vMin=v;
				info->vMax=v;
				info->yMin=f.p[1];
				info->yMax=f.p[1];
			}
			info->vMin=BiSmaller(info->vMin,v);
			info->vMax=BiLarger(info->vMax,v);
			info->yMin=BiSmaller(info->yMin,f.p[1]);
			info->yMax=BiLarger(info->yMax,f.p[1]);
			info->frames++;
		}
	}
	info->total=n;
}

real MtFlownLift(const FLYBY_STEP *step,int nStep,real startHeight,real *lowest)
{
	static FLYBY_FLOWN f;
	BIPOSATT obj;
	int n=0;
	double lo;
	BiSetPoint(&obj.p,0.0,startHeight,500.0);
	BiSetAngle(&obj.a,0x8000,0,0);
	lo=startHeight;
	FlyByFlownBegin(&f,step,nStep,&obj);
	while(FlyByFlownActive(&f) && n<FLYBY_FLOWN_MAX_FRAMES)
	{
		FlyByFlownFrame(&f,&obj,FLYBY_FRAME_TIME);
		n++;
		lo=BiSmaller(lo,f.p[1]);
	}
	if(lowest!=NULL)
	{
		*lowest=(real)lo;
	}
	return (lo<MT_GROUND_CLEARANCE ? (real)ceil(MT_GROUND_CLEARANCE-lo) : 0.0F);
}

static void MtAngleText(char *buf,int size,long angle)
{
	if((angle*360)%65536==0)
	{
		snprintf(buf,size,"%ld deg",angle*360/65536);
	}
	else
	{
		/* A round number of degrees is rarely a whole number of units (75
		   deg is 13653.33): show the short number when it stands for
		   exactly these units. */
		char round4[32];
		double deg=(double)angle*360.0/65536.0;
		snprintf(round4,sizeof(round4),"%.4g",deg);
		if((long)floor(atof(round4)*65536.0/360.0+0.5)==angle)
		{
			snprintf(buf,size,"%s deg",round4);
		}
		else
		{
			snprintf(buf,size,"%.8g deg",deg);
		}
	}
}

void MtStepText(char *buf,int size,const FLYBY_STEP *step)
{
	char ang[64],rate[64];
	const char *what="?";
	int left=(step->sgn>=0);

	if(step->op==FLYBY_STEP_AHEAD)
	{
		snprintf(buf,size,"Ahead %g m",(double)step->dist);
		return;
	}
	rate[0]=0;
	if(step->rate>0.0F)
	{
		snprintf(rate,sizeof(rate),", %g deg/s",(double)step->rate);
	}
	if(step->op==FLYBY_STEP_HAMMERHEAD)
	{
		snprintf(buf,size,"Hammerhead, pivot %s (slow over %g m%s)",(left ? "left" : "right"),
		    (double)(step->dist>0.0F ? step->dist : FLYBY_DEFAULT_HAMMER_DIST),rate);
		return;
	}
	if(step->op==FLYBY_STEP_CSPIN)
	{
		snprintf(buf,size,"Cobra spin, nose up %.4g deg, nose swings %s%s",(double)step->angle*360.0/65536.0,(left ? "left" : "right"),rate);   /* 20025 units: 110 */
		return;
	}
	if(step->op==FLYBY_STEP_PIROUETTE)
	{
		snprintf(buf,size,"Split-throttle pirouette, climb %.4g deg, %s engine idle%s",(double)step->angle*360.0/65536.0,(left ? "left" : "right"),rate);
		return;
	}
	if(step->op==FLYBY_STEP_BELL)
	{
		snprintf(buf,size,"Kvochur's bell, nose up %.4g deg, slides back %g m%s",(double)step->angle*360.0/65536.0,(double)step->size,rate);
		return;
	}
	if(step->op==FLYBY_STEP_COBRA)
	{
		snprintf(buf,size,"Cobra, nose up %.4g deg%s",(double)step->angle*360.0/65536.0,rate);   /* 21845 units: 120 */
		return;
	}
	if(step->op==FLYBY_STEP_LEAF)
	{
		long n=(long)(step->dist+0.5F);
		snprintf(buf,size,"Falling leaf, %ld swing%s starting %s (%g deg%s)",n,(n==1 ? "" : "s"),(left ? "left" : "right"),
		    (double)(step->size>0.0F ? step->size : FLYBY_DEFAULT_LEAF_SIZE),rate);
		return;
	}
	MtAngleText(ang,sizeof(ang),step->angle);
	switch(step->op)
	{
	case FLYBY_STEP_PITCH:  what=(left ? "Pitch up"  : "Pitch down"); break;
	case FLYBY_STEP_BANK:   what=(left ? "Roll left" : "Roll right"); break;
	case FLYBY_STEP_TURN:   what=(left ? "Turn left" : "Turn right"); break;
	case FLYBY_STEP_YAW:    what=(left ? "Yaw left"  : "Yaw right");  break;
	case FLYBY_STEP_BARREL:
		snprintf(buf,size,"Barrel roll %s %s (size %g deg%s)",(left ? "left" : "right"),ang,
		    (double)(step->size>0.0F ? step->size : FLYBY_DEFAULT_BARREL_SIZE),rate);
		return;
	}
	if(rate[0]!=0)
	{
		snprintf(buf,size,"%s %s (%g deg/s)",what,ang,(double)step->rate);
	}
	else
	{
		snprintf(buf,size,"%s %s",what,ang);
	}
}

/***************************************************************************/
/* Writing */

/* The table line for a step, e.g. PITCH(16384,1) or BARREL_R(65536,-1,30,60). */
static void MtStepCall(char *call,int size,const FLYBY_STEP *s)
{
	static const char *name[12]={"AHEAD","PITCH","BANK","TURN","YAW","BARREL","HAMMERHEAD","LEAF","COBRA","CSPIN","PIROUETTE","BELL"};
	const char *nm=(0<=s->op && s->op<12 ? name[s->op] : "AHEAD");
	int sg=(s->sgn>=0 ? 1 : -1);
	const char *r=(s->rate>0.0F ? "_R" : "");
	char rate[32]="";
	if(s->rate>0.0F)
	{
		snprintf(rate,sizeof(rate),",%.10g",(double)s->rate);
	}
	switch(s->op)
	{
	case FLYBY_STEP_AHEAD:
		snprintf(call,size,"AHEAD(%.10g)",(double)s->dist);
		break;
	case FLYBY_STEP_BARREL:
		snprintf(call,size,"BARREL%s(%ld,%d,%.10g%s)",r,s->angle,sg,
		    (double)(s->size>0.0F ? s->size : FLYBY_DEFAULT_BARREL_SIZE),rate);
		break;
	case FLYBY_STEP_HAMMERHEAD:
		snprintf(call,size,"HAMMERHEAD%s(%.10g,%d%s)",r,
		    (double)(s->dist>0.0F ? s->dist : FLYBY_DEFAULT_HAMMER_DIST),sg,rate);
		break;
	case FLYBY_STEP_COBRA:
		snprintf(call,size,"COBRA%s(%ld%s)",r,s->angle,rate);
		break;
	case FLYBY_STEP_BELL:
		snprintf(call,size,"BELL%s(%ld,%.10g%s)",r,s->angle,(double)s->size,rate);
		break;
	case FLYBY_STEP_LEAF:
		snprintf(call,size,"LEAF%s(%ld,%d,%.10g%s)",r,(long)(s->dist+0.5F),sg,
		    (double)(s->size>0.0F ? s->size : FLYBY_DEFAULT_LEAF_SIZE),rate);
		break;
	default:
		snprintf(call,size,"%s%s(%ld,%d%s)",nm,r,s->angle,sg,rate);
		break;
	}
}

int MtSaveFile(const MTLIST *lst,const char *fn,char *err,int errSize)
{
	int i,j;
	FILE *fp;
	char tmp[BI_PATH_LEN+8];

	for(i=0; i<lst->n; i++)
	{
		if(lst->man[i].nStep<=0)
		{
			snprintf(err,errSize,"\"%s\" has no steps. Add a step or delete it before saving.",lst->man[i].name);
			return BI_ERR;
		}
	}
	if(lst->n<=0)
	{
		snprintf(err,errSize,"The table needs at least one maneuver.");
		return BI_ERR;
	}

	snprintf(tmp,sizeof(tmp),"%s.tmp",fn);
	fp=BiFileOpen(tmp,"w");
	if(fp==NULL)
	{
		snprintf(err,errSize,"Cannot write %s",tmp);
		return BI_ERR;
	}

	fprintf(fp,"/* FLYBY2 maneuver table.\n");
	fprintf(fp,"\n");
	fprintf(fp,"   The screensaver picks one of these at random for every pass.\n");
	fprintf(fp,"   The Flight Path Viewer (pathview.exe) reads this file, lets you edit it,\n");
	fprintf(fp,"   and writes it back when you choose Save. Rebuild the solution afterwards\n");
	fprintf(fp,"   so the screensaver uses the new table.\n");
	fprintf(fp,"\n");
	fprintf(fp,"   MANEUVER(KEY,\"Display name\") ... END_MANEUVER\n");
	fprintf(fp,"   MANEUVER_AT(KEY,\"Display name\",meters) ... END_MANEUVER\n");
	fprintf(fp,"     KEY never changes once made (it is used for settings).\n");
	fprintf(fp,"     MANEUVER starts at the normal 120 m; MANEUVER_AT starts at the\n");
	fprintf(fp,"     height given (the camera stays near the ground and looks up).\n");
	fprintf(fp,"   MANEUVER_H / MANEUVER_AT_H: the same, but hidden (Show unticked): kept\n");
	fprintf(fp,"     and editable, never flown (it can be shown in the screensaver's Settings).\n");
	fprintf(fp,"   The six 1997 maneuvers (STRAIGHT ... TURN360) are fixed: they can be\n");
	fprintf(fp,"     hidden but not changed; Copy one to make a version of your own.\n");
	fprintf(fp,"   Steps, flown in order, 10 m per frame:\n");
	fprintf(fp,"     AHEAD(meters)              straight, no smoke\n");
	fprintf(fp,"     PITCH(units,sign)          sign +1 nose up, -1 nose down; smoke\n");
	fprintf(fp,"     BANK(units,sign)           sign +1 roll left, -1 roll right; vapor only\n");
	fprintf(fp,"     TURN(units,sign)           sign +1 turn left, -1 turn right; smoke\n");
	fprintf(fp,"     YAW(units,sign)            sign +1 nose left, -1 nose right; smoke\n");
	fprintf(fp,"     BARREL(units,sign,size)    barrel roll left (+1) / right (-1);\n");
	fprintf(fp,"                                size = degrees the nose swings out; smoke\n");
	fprintf(fp,"     HAMMERHEAD(meters,sign)    slow down over meters, pivot 180 deg\n");
	fprintf(fp,"                                left (+1) / right (-1), speed up; smoke\n");
	fprintf(fp,"     LEAF(swings,sign,size)     falling leaf from a nose-high climb: stall,\n");
	fprintf(fp,"                                nose swings size degrees left (+1) / right (-1)\n");
	fprintf(fp,"                                first, then each way; ends 60 deg nose down at\n");
	fprintf(fp,"                                full speed; smoke\n");
	fprintf(fp,"     COBRA(angle)               Pugachev's cobra: nose up by angle (60-150 deg,\n");
	fprintf(fp,"                                past 90 the tail leads) while it slides on\n");
	fprintf(fp,"                                along its line, then back; smoke\n");
	fprintf(fp,"     CSPIN(angle,sign)          cobra spin: nose up by angle (60-150 deg), flat\n");
	fprintf(fp,"                                spin 180 about its own up axis (nose swings\n");
	fprintf(fp,"                                left (+1) / right (-1), then down), nose up to\n");
	fprintf(fp,"                                level rolling upright; smoke\n");
	fprintf(fp,"     PIROUETTE(angle,sign)      split-throttle pirouette: pull up to angle\n");
	fprintf(fp,"                                (20-80 deg) and slow down; left (+1) / right\n");
	fprintf(fp,"                                (-1) engine to idle, the nose cartwheels that\n");
	fprintf(fp,"                                way and down; pull out level; smoke\n");
	fprintf(fp,"     BELL(angle,meters)         Kvochur's bell: nose up by angle (70-110 deg),\n");
	fprintf(fp,"                                climb until stopped, slide back meters (0-60)\n");
	fprintf(fp,"                                tail first, nose drops forward; pull out level;\n");
	fprintf(fp,"                                smoke\n");
	fprintf(fp,"   65536 units = 360 degrees. Add _R and a last number to give a step\n");
	fprintf(fp,"   its own rate in degrees per second, e.g. PITCH_R(16384,1,30).\n");
	fprintf(fp,"   Steps without _R keep the 1997 rates; steps with _R and the new\n");
	fprintf(fp,"   kinds end exactly on their angle. */\n");

	for(i=0; i<lst->n; i++)
	{
		const MTMAN *m=&lst->man[i];
		if(m->startHeight==FLYBY_DEFAULT_START_HEIGHT)
		{
			fprintf(fp,"\nMANEUVER%s(%s,\"%s\")\n",(m->show ? "" : "_H"),m->key,m->name);
		}
		else
		{
			fprintf(fp,"\nMANEUVER_AT%s(%s,\"%s\",%.10g)\n",(m->show ? "" : "_H"),m->key,m->name,(double)m->startHeight);
		}
		for(j=0; j<m->nStep; j++)
		{
			const FLYBY_STEP *s=&m->step[j];
			char call[64],txt[96];
			MtStepCall(call,sizeof(call),s);
			if(s->op==FLYBY_STEP_AHEAD)
			{
				fprintf(fp,"\t%s\n",call);
			}
			else
			{
				MtStepText(txt,sizeof(txt),s);
				int len=(int)strlen(call);
				fprintf(fp,"\t%s%*s/* %s */\n",call,(len<18 ? 18-len : 1),"",txt);
			}
		}
		fprintf(fp,"END_MANEUVER\n");
	}

	if(fclose(fp)!=0)
	{
		remove(tmp);
		snprintf(err,errSize,"Cannot finish writing %s",tmp);
		return BI_ERR;
	}

	/* Keep the previous version as .bak, then put the new file in place. */
	{
		char bak[BI_PATH_LEN+8];
		snprintf(bak,sizeof(bak),"%s.bak",fn);
		remove(bak);
		rename(fn,bak);
		if(rename(tmp,fn)!=0)
		{
			rename(bak,fn);
			remove(tmp);
			snprintf(err,errSize,"Cannot replace %s",fn);
			return BI_ERR;
		}
	}
	return BI_OK;
}

/***************************************************************************/
/* Reading (the same small language the table file is written in) */

enum
{
	TK_END,
	TK_IDENT,
	TK_NUMBER,
	TK_STRING,
	TK_PUNCT,
	TK_BAD
};

typedef struct
{
	const char *s;
	int line;
	int type;
	char text[MT_NAME_LEN+16];
	double num;
	int tokLine;
} MTLEX;

static void MtSkipSpace(MTLEX *lx)
{
	for(;;)
	{
		if(*lx->s=='\n')
		{
			lx->line++;
			lx->s++;
		}
		else if(isspace((unsigned char)*lx->s))
		{
			lx->s++;
		}
		else if(lx->s[0]=='/' && lx->s[1]=='*')
		{
			lx->s+=2;
			while(*lx->s!=0 && !(lx->s[0]=='*' && lx->s[1]=='/'))
			{
				if(*lx->s=='\n')
				{
					lx->line++;
				}
				lx->s++;
			}
			if(*lx->s!=0)
			{
				lx->s+=2;
			}
		}
		else if(lx->s[0]=='/' && lx->s[1]=='/')
		{
			while(*lx->s!=0 && *lx->s!='\n')
			{
				lx->s++;
			}
		}
		else
		{
			break;
		}
	}
}

static void MtNext(MTLEX *lx)
{
	int n=0;
	MtSkipSpace(lx);
	lx->tokLine=lx->line;
	lx->text[0]=0;
	if(*lx->s==0)
	{
		lx->type=TK_END;
		return;
	}
	if(isalpha((unsigned char)*lx->s) || *lx->s=='_')
	{
		while((isalnum((unsigned char)*lx->s) || *lx->s=='_'))
		{
			if(n<(int)sizeof(lx->text)-1)
			{
				lx->text[n++]=*lx->s;
			}
			lx->s++;
		}
		lx->text[n]=0;
		lx->type=TK_IDENT;
		return;
	}
	if(isdigit((unsigned char)*lx->s) || *lx->s=='-' || *lx->s=='+' || *lx->s=='.')
	{
		char *end;
		if(lx->s[0]=='0' && (lx->s[1]=='x' || lx->s[1]=='X'))
		{
			lx->num=(double)strtol(lx->s,&end,16);
		}
		else
		{
			lx->num=strtod(lx->s,&end);
		}
		if(end==lx->s)
		{
			lx->type=TK_BAD;
			lx->s++;
			return;
		}
		lx->s=end;
		while(*lx->s=='F' || *lx->s=='f' || *lx->s=='L' || *lx->s=='l')   /* 1000.0F, 65536L */
		{
			lx->s++;
		}
		lx->type=TK_NUMBER;
		return;
	}
	if(*lx->s=='"')
	{
		lx->s++;
		while(*lx->s!=0 && *lx->s!='"' && *lx->s!='\n')
		{
			if(n<MT_NAME_LEN-1)
			{
				lx->text[n++]=*lx->s;
			}
			lx->s++;
		}
		lx->text[n]=0;
		if(*lx->s=='"')
		{
			lx->s++;
			lx->type=TK_STRING;
		}
		else
		{
			lx->type=TK_BAD;
		}
		return;
	}
	lx->text[0]=*lx->s;
	lx->text[1]=0;
	lx->s++;
	lx->type=TK_PUNCT;
}

static int MtExpect(MTLEX *lx,int type,const char *text,char *err,int errSize)
{
	if(lx->type!=type || (text!=NULL && strcmp(lx->text,text)!=0))
	{
		snprintf(err,errSize,"Line %d: expected %s",lx->tokLine,
		    (text!=NULL ? text : (type==TK_NUMBER ? "a number" : (type==TK_STRING ? "a quoted name" : "a name"))));
		return BI_ERR;
	}
	MtNext(lx);
	return BI_OK;
}

static int MtReadNumber(MTLEX *lx,double *v,char *err,int errSize)
{
	if(lx->type!=TK_NUMBER)
	{
		snprintf(err,errSize,"Line %d: expected a number",lx->tokLine);
		return BI_ERR;
	}
	*v=lx->num;
	MtNext(lx);
	return BI_OK;
}

/* One step: NAME(numbers). lx is on NAME. */
static int MtParseStep(MTLEX *lx,FLYBY_STEP *st,char *err,int errSize)
{
	static const struct
	{
		const char *name;
		int op;
		int form;    /* 0 (d)  1 (a,s)  2 (a,s,size)  3 (d,s)  4 (n,s,size)  5 (a)  6 (a,size) */
		int rated;   /* _R form: one more number, the rate */
	} kind[]=
	{
		{"AHEAD"       ,FLYBY_STEP_AHEAD     ,0,0},
		{"PITCH"       ,FLYBY_STEP_PITCH     ,1,0},{"PITCH_R"     ,FLYBY_STEP_PITCH     ,1,1},
		{"BANK"        ,FLYBY_STEP_BANK      ,1,0},{"BANK_R"      ,FLYBY_STEP_BANK      ,1,1},
		{"TURN"        ,FLYBY_STEP_TURN      ,1,0},{"TURN_R"      ,FLYBY_STEP_TURN      ,1,1},
		{"YAW"         ,FLYBY_STEP_YAW       ,1,0},{"YAW_R"       ,FLYBY_STEP_YAW       ,1,1},
		{"BARREL"      ,FLYBY_STEP_BARREL    ,2,0},{"BARREL_R"    ,FLYBY_STEP_BARREL    ,2,1},
		{"HAMMERHEAD"  ,FLYBY_STEP_HAMMERHEAD,3,0},{"HAMMERHEAD_R",FLYBY_STEP_HAMMERHEAD,3,1},
		{"LEAF"        ,FLYBY_STEP_LEAF      ,4,0},{"LEAF_R"      ,FLYBY_STEP_LEAF      ,4,1},
		{"COBRA"       ,FLYBY_STEP_COBRA     ,5,0},{"COBRA_R"     ,FLYBY_STEP_COBRA     ,5,1},
		{"CSPIN"       ,FLYBY_STEP_CSPIN     ,1,0},{"CSPIN_R"     ,FLYBY_STEP_CSPIN     ,1,1},
		{"PIROUETTE"   ,FLYBY_STEP_PIROUETTE ,1,0},{"PIROUETTE_R" ,FLYBY_STEP_PIROUETTE ,1,1},
		{"BELL"        ,FLYBY_STEP_BELL      ,6,0},{"BELL_R"      ,FLYBY_STEP_BELL      ,6,1},
	};
	static const int nArgOfForm[7]={1,2,3,2,3,1,2};
	int k,nKind=(int)(sizeof(kind)/sizeof(kind[0])),line=lx->tokLine,n,want;
	double v[5];
	char nm[MT_NAME_LEN+16];

	for(k=0; k<nKind; k++)
	{
		if(strcmp(lx->text,kind[k].name)==0)
		{
			break;
		}
	}
	if(k>=nKind)
	{
		snprintf(err,errSize,"Line %d: unknown step %s",line,lx->text);
		return BI_ERR;
	}
	BiStrCopy(nm,sizeof(nm),lx->text);
	want=nArgOfForm[kind[k].form]+kind[k].rated;

	MtNext(lx);
	if(MtExpect(lx,TK_PUNCT,"(",err,errSize)!=BI_OK)
	{
		return BI_ERR;
	}
	for(n=0; n<want; n++)
	{
		if(n>0 && MtExpect(lx,TK_PUNCT,",",err,errSize)!=BI_OK)
		{
			return BI_ERR;
		}
		if(MtReadNumber(lx,&v[n],err,errSize)!=BI_OK)
		{
			return BI_ERR;
		}
	}
	if(lx->type!=TK_PUNCT || strcmp(lx->text,")")!=0)
	{
		snprintf(err,errSize,"Line %d: %s takes %d numbers",line,nm,want);
		return BI_ERR;
	}
	MtNext(lx);

	st->op=kind[k].op;
	n=0;
	switch(kind[k].form)
	{
	case 0:
	case 3:
		st->dist=(real)v[n++];
		if(st->op==FLYBY_STEP_AHEAD && !(st->dist>0.0 && st->dist<=MT_MAX_DIST))
		{
			snprintf(err,errSize,"Line %d: AHEAD distance must be more than 0 and at most %.0f m",line,MT_MAX_DIST);
			return BI_ERR;
		}
		if(st->op==FLYBY_STEP_HAMMERHEAD && !(st->dist>=FLYBY_MIN_HAMMER_DIST && st->dist<=FLYBY_MAX_HAMMER_DIST))
		{
			snprintf(err,errSize,"Line %d: HAMMERHEAD distance must be %.0f to %.0f m",line,
			    (double)FLYBY_MIN_HAMMER_DIST,(double)FLYBY_MAX_HAMMER_DIST);
			return BI_ERR;
		}
		break;
	case 4:
		if(!(v[n]>=(double)FLYBY_MIN_LEAF_SWINGS && v[n]<=(double)FLYBY_MAX_LEAF_SWINGS) || v[n]!=floor(v[n]))
		{
			snprintf(err,errSize,"Line %d: LEAF swings must be a whole number, %d to %d",line,
			    FLYBY_MIN_LEAF_SWINGS,FLYBY_MAX_LEAF_SWINGS);
			return BI_ERR;
		}
		st->dist=(real)v[n++];
		break;
	case 5:
		if(!(v[n]>=FLYBY_MIN_COBRA_DEG*65536.0/360.0-0.5 && v[n]<=FLYBY_MAX_COBRA_DEG*65536.0/360.0+0.5) || v[n]!=floor(v[n]))
		{
			snprintf(err,errSize,"Line %d: COBRA angle must be a whole number of units, %.0f to %.0f deg",line,
			    (double)FLYBY_MIN_COBRA_DEG,(double)FLYBY_MAX_COBRA_DEG);
			return BI_ERR;
		}
		st->angle=(long)v[n++];
		st->sgn=1;
		break;
	case 6:
		if(!(v[n]>=FLYBY_MIN_BELL_DEG*65536.0/360.0-0.5 && v[n]<=FLYBY_MAX_BELL_DEG*65536.0/360.0+0.5) || v[n]!=floor(v[n]))
		{
			snprintf(err,errSize,"Line %d: BELL angle must be a whole number of units, %.0f to %.0f deg",line,
			    (double)FLYBY_MIN_BELL_DEG,(double)FLYBY_MAX_BELL_DEG);
			return BI_ERR;
		}
		st->angle=(long)v[n++];
		st->sgn=1;
		if(!(v[n]>=FLYBY_MIN_BELL_SLIDE && v[n]<=FLYBY_MAX_BELL_SLIDE))
		{
			snprintf(err,errSize,"Line %d: BELL slide must be %.0f to %.0f m",line,
			    (double)FLYBY_MIN_BELL_SLIDE,(double)FLYBY_MAX_BELL_SLIDE);
			return BI_ERR;
		}
		st->size=(real)v[n++];
		break;
	default:
		if(!(v[n]>=1.0 && v[n]<=(double)MT_MAX_ANGLE) || v[n]!=floor(v[n]))
		{
			snprintf(err,errSize,"Line %d: angle must be a whole number of units, 1 to %ld",line,MT_MAX_ANGLE);
			return BI_ERR;
		}
		st->angle=(long)v[n++];
		break;
	}
	if(kind[k].form!=0 && kind[k].form!=5 && kind[k].form!=6)   /* COBRA and BELL have no sign */
	{
		if(v[n]!=1.0 && v[n]!=-1.0)
		{
			snprintf(err,errSize,"Line %d: sign must be 1 or -1",line);
			return BI_ERR;
		}
		st->sgn=(long)v[n++];
	}
	if(kind[k].form==2)
	{
		if(!(v[n]>=FLYBY_MIN_BARREL_SIZE && v[n]<=FLYBY_MAX_BARREL_SIZE))
		{
			snprintf(err,errSize,"Line %d: barrel roll size must be %.0f to %.0f deg",line,
			    (double)FLYBY_MIN_BARREL_SIZE,(double)FLYBY_MAX_BARREL_SIZE);
			return BI_ERR;
		}
		st->size=(real)v[n++];
	}
	if(kind[k].op==FLYBY_STEP_CSPIN &&
	   ((double)st->angle<FLYBY_MIN_COBRA_DEG*65536.0/360.0-0.5 || (double)st->angle>FLYBY_MAX_COBRA_DEG*65536.0/360.0+0.5))
	{
		snprintf(err,errSize,"Line %d: CSPIN angle must be %.0f to %.0f deg",line,
		    (double)FLYBY_MIN_COBRA_DEG,(double)FLYBY_MAX_COBRA_DEG);
		return BI_ERR;
	}
	if(kind[k].op==FLYBY_STEP_PIROUETTE &&
	   ((double)st->angle<FLYBY_MIN_PIRO_DEG*65536.0/360.0-0.5 || (double)st->angle>FLYBY_MAX_PIRO_DEG*65536.0/360.0+0.5))
	{
		snprintf(err,errSize,"Line %d: PIROUETTE angle must be %.0f to %.0f deg",line,
		    (double)FLYBY_MIN_PIRO_DEG,(double)FLYBY_MAX_PIRO_DEG);
		return BI_ERR;
	}
	if(kind[k].form==4)
	{
		if(!(v[n]>=FLYBY_MIN_LEAF_SIZE && v[n]<=FLYBY_MAX_LEAF_SIZE))
		{
			snprintf(err,errSize,"Line %d: falling leaf size must be %.0f to %.0f deg",line,
			    (double)FLYBY_MIN_LEAF_SIZE,(double)FLYBY_MAX_LEAF_SIZE);
			return BI_ERR;
		}
		st->size=(real)v[n++];
	}
	if(kind[k].rated)
	{
		if(!(v[n]>=FLYBY_MIN_RATE_DEG && v[n]<=FLYBY_MAX_RATE_DEG))
		{
			snprintf(err,errSize,"Line %d: rate must be %.0f to %.0f deg/s",line,
			    (double)FLYBY_MIN_RATE_DEG,(double)FLYBY_MAX_RATE_DEG);
			return BI_ERR;
		}
		st->rate=(real)v[n++];
	}
	return BI_OK;
}

static int MtParse(MTLIST *lst,const char *src,char *err,int errSize)
{
	MTLEX lx;
	lx.s=src;
	lx.line=1;
	lst->n=0;
	MtNext(&lx);
	while(lx.type!=TK_END)
	{
		MTMAN *m;
		int withHeight;
		if(lx.type!=TK_IDENT || (strcmp(lx.text,"MANEUVER")!=0 && strcmp(lx.text,"MANEUVER_AT")!=0 &&
		                         strcmp(lx.text,"MANEUVER_H")!=0 && strcmp(lx.text,"MANEUVER_AT_H")!=0))
		{
			snprintf(err,errSize,"Line %d: expected MANEUVER, MANEUVER_AT, MANEUVER_H or MANEUVER_AT_H",lx.tokLine);
			return BI_ERR;
		}
		withHeight=(strncmp(lx.text,"MANEUVER_AT",11)==0);
		lst->man[lst->n<MT_MAX_MANEUVER ? lst->n : 0].show=(strcmp(lx.text,"MANEUVER")==0 || strcmp(lx.text,"MANEUVER_AT")==0);
		if(lst->n>=MT_MAX_MANEUVER)
		{
			snprintf(err,errSize,"Line %d: more than %d maneuvers",lx.tokLine,MT_MAX_MANEUVER);
			return BI_ERR;
		}
		m=&lst->man[lst->n];
		MtNext(&lx);
		if(MtExpect(&lx,TK_PUNCT,"(",err,errSize)!=BI_OK)
		{
			return BI_ERR;
		}
		if(lx.type!=TK_IDENT || strlen(lx.text)>=MT_KEY_LEN)
		{
			snprintf(err,errSize,"Line %d: expected the maneuver's KEY",lx.tokLine);
			return BI_ERR;
		}
		BiStrCopy(m->key,sizeof(m->key),lx.text);
		if(MtKeyUsed(lst,m->key)==BI_TRUE)
		{
			snprintf(err,errSize,"Line %d: KEY %s is used twice",lx.tokLine,m->key);
			return BI_ERR;
		}
		MtNext(&lx);
		if(MtExpect(&lx,TK_PUNCT,",",err,errSize)!=BI_OK)
		{
			return BI_ERR;
		}
		if(lx.type!=TK_STRING)
		{
			snprintf(err,errSize,"Line %d: expected a quoted name",lx.tokLine);
			return BI_ERR;
		}
		MtSetName(m,lx.text);
		MtNext(&lx);
		m->startHeight=FLYBY_DEFAULT_START_HEIGHT;
		if(withHeight)
		{
			double h;
			if(MtExpect(&lx,TK_PUNCT,",",err,errSize)!=BI_OK || MtReadNumber(&lx,&h,err,errSize)!=BI_OK)
			{
				return BI_ERR;
			}
			if(!(h>=FLYBY_MIN_START_HEIGHT && h<=FLYBY_MAX_START_HEIGHT))
			{
				snprintf(err,errSize,"Line %d: start height must be %.0f to %.0f m",lx.tokLine,
				    (double)FLYBY_MIN_START_HEIGHT,(double)FLYBY_MAX_START_HEIGHT);
				return BI_ERR;
			}
			m->startHeight=(real)h;
		}
		if(MtExpect(&lx,TK_PUNCT,")",err,errSize)!=BI_OK)
		{
			return BI_ERR;
		}

		m->nStep=0;
		for(;;)
		{
			FLYBY_STEP st;
			if(lx.type==TK_IDENT && strcmp(lx.text,"END_MANEUVER")==0)
			{
				MtNext(&lx);
				break;
			}
			if(lx.type!=TK_IDENT)
			{
				snprintf(err,errSize,"Line %d: expected a step or END_MANEUVER",lx.tokLine);
				return BI_ERR;
			}
			memset(&st,0,sizeof(st));
			if(MtParseStep(&lx,&st,err,errSize)!=BI_OK)
			{
				return BI_ERR;
			}
			if(m->nStep>=MT_MAX_STEP)
			{
				snprintf(err,errSize,"Line %d: more than %d steps in %s",lx.tokLine,MT_MAX_STEP,m->key);
				return BI_ERR;
			}
			m->step[m->nStep++]=st;
		}
		if(m->nStep==0)
		{
			snprintf(err,errSize,"%s has no steps",m->key);
			return BI_ERR;
		}
		lst->n++;
	}
	if(lst->n==0)
	{
		snprintf(err,errSize,"No maneuvers in the file");
		return BI_ERR;
	}
	return BI_OK;
}

int MtParseStepText(const char *text,FLYBY_STEP *st,char *err,int errSize)
{
	MTLEX lx;
	lx.s=text;
	lx.line=1;
	memset(st,0,sizeof(*st));
	MtNext(&lx);
	if(lx.type!=TK_IDENT)
	{
		snprintf(err,errSize,"expected a step such as PITCH(16384,1)");
		return BI_ERR;
	}
	if(MtParseStep(&lx,st,err,errSize)!=BI_OK)
	{
		return BI_ERR;
	}
	if(lx.type!=TK_END)
	{
		snprintf(err,errSize,"unexpected text after the step");
		return BI_ERR;
	}
	return BI_OK;
}

void MtStepMacro(char *call,int size,const FLYBY_STEP *step)
{
	MtStepCall(call,size,step);
}

int MtLoadFile(MTLIST *lst,const char *fn,char *err,int errSize)
{
	FILE *fp;
	long len;
	char *buf;
	int r;

	fp=BiFileOpen(fn,"rb");
	if(fp==NULL)
	{
		snprintf(err,errSize,"Cannot open %s",fn);
		return BI_ERR;
	}
	fseek(fp,0,SEEK_END);
	len=ftell(fp);
	fseek(fp,0,SEEK_SET);
	if(len<0 || len>4*1024*1024)
	{
		fclose(fp);
		snprintf(err,errSize,"%s is not a maneuver table",fn);
		return BI_ERR;
	}
	buf=(char *)malloc(len+1);
	if(buf==NULL)
	{
		fclose(fp);
		snprintf(err,errSize,"Out of memory");
		return BI_ERR;
	}
	len=(long)fread(buf,1,len,fp);
	buf[len]=0;
	fclose(fp);

	r=MtParse(lst,buf,err,errSize);
	free(buf);
	return r;
}
