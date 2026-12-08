/* Scenes as data, in two layers. See scenelayer.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#include <impulse.h>
#include <bistr.h>

#include "maneuver.h"
#include "flown.h"
#include "settings.h"
#include "mantable.h"
#include "scene.h"
#include "scenelayer.h"

/***************************************************************************/
/* Small things. */

static int FslSameName(const char *a,const char *b)
{
	while(*a!=0 && *b!=0)
	{
		if(toupper((unsigned char)*a)!=toupper((unsigned char)*b))
		{
			return 0;
		}
		a++;
		b++;
	}
	return (*a==0 && *b==0);
}

static char *FslTrim(char *str)
{
	size_t n;
	while(*str==' ' || *str=='\t')
	{
		str++;
	}
	n=strlen(str);
	while(n>0 && (str[n-1]==' ' || str[n-1]=='\t' || str[n-1]=='\r'))
	{
		str[--n]=0;
	}
	return str;
}

/* A line's name: the word, and the aircraft number that ends it (Step2:
   "Step", 2), or -1 if it ends in no digit. */
static void FslWord(const char *name,char *word,size_t wordSize,int *number)
{
	size_t n;
	BiStrCopy(word,wordSize,name);
	n=strlen(word);
	*number=-1;
	if(n>1 && '0'<=word[n-1] && word[n-1]<='9')
	{
		*number=word[n-1]-'0';
		word[n-1]=0;
	}
}

static int FslSceneWord(const char *word)
{
	return (FslSameName(word,"Name") || FslSameName(word,"Show") || FslSameName(word,"Start") ||
	        FslSameName(word,"Distance") || FslSameName(word,"Camera") || FslSameName(word,"EndsWith"));
}

static int FslAircraftWord(const char *word)
{
	return (FslSameName(word,"Aircraft") || FslSameName(word,"Role") || FslSameName(word,"Place") ||
	        FslSameName(word,"Smoke") || FslSameName(word,"Step"));
}

/* One line of a section: name and value (note after # removed; a name or a
   role may contain #). Returns 0 if the line has no '='. */
static int FslSplit(const char *line,char *name,size_t nameSize,char *value,size_t valueSize)
{
	const char *eq=strchr(line,'=');
	char *hash;
	char buf[2048],word[64];
	int number;
	if(eq==NULL)
	{
		return 0;
	}
	snprintf(buf,sizeof(buf),"%.*s",(int)(eq-line),line);
	BiStrCopy(name,nameSize,FslTrim(buf));
	BiStrCopy(buf,sizeof(buf),eq+1);
	FslWord(name,word,sizeof(word),&number);
	hash=strchr(buf,'#');
	if(hash!=NULL && !FslSameName(name,"Name") && !(FslSameName(word,"Role") && number>=0))
	{
		*hash=0;
	}
	BiStrCopy(value,valueSize,FslTrim(buf));
	return 1;
}

/* Capital letters, digits and _; first: not a digit (a scene's KEY). */
static int FslKeyOk(const char *key,int digitFirst)
{
	size_t n=strlen(key),i;
	if(n==0 || n>=FLYBY_SCENELAYER_KEY_LEN)
	{
		return 0;
	}
	for(i=0; i<n; i++)
	{
		int c=(unsigned char)key[i];
		if(!(('A'<=c && c<='Z') || ('0'<=c && c<='9') || c=='_'))
		{
			return 0;
		}
	}
	return (digitFirst || !('0'<=key[0] && key[0]<='9'));
}

/* A name or a role: no control characters, no blanks at its ends, length
   limited (so it reads back from the file as it is). */
static void FslSetText(char *dst,size_t dstSize,const char *src)
{
	size_t n=0;
	while(*src!=0 && ((unsigned char)*src<=' '))
	{
		src++;
	}
	while(*src!=0 && n+1<dstSize)
	{
		dst[n++]=((unsigned char)*src<' ' ? ' ' : *src);
		src++;
	}
	while(n>0 && dst[n-1]==' ')
	{
		n--;
	}
	dst[n]=0;
}

/* The shortest text that reads back as the same number, written out in
   full (150, not 1.5e+02) unless the number is too small for that. */
static void FslNum(char *buf,size_t size,real v)
{
	int digits;
	for(digits=1; digits<=17; digits++)
	{
		snprintf(buf,size,"%.*g",digits,(double)v);
		if(strchr(buf,'e')==NULL && (real)strtod(buf,NULL)==v)
		{
			return;
		}
	}
	snprintf(buf,size,"%.17g",(double)v);
}

/* A number at *p (blanks before and after it skipped). Returns 1 and moves
   *p past it, or 0. */
static int FslReadNum(const char **p,double *v)
{
	char *e;
	const char *q=*p,*d;
	while(*q==' ' || *q=='\t')
	{
		q++;
	}
	d=q;
	if(*d=='-' || *d=='+')
	{
		d++;
	}
	if(!(('0'<=*d && *d<='9') || *d=='.') || (d[0]=='0' && (d[1]=='x' || d[1]=='X')))   /* no "inf", "nan", "0x10" */
	{
		return 0;
	}
	*v=strtod(q,&e);
	if(e==q || !(*v>=-1.0e9 && *v<=1.0e9))
	{
		return 0;
	}
	while(*e==' ' || *e=='\t')
	{
		e++;
	}
	*p=e;
	return 1;
}

/* A whole line of numbers, a,b,c: how many were read, or -1 if the text is
   not that (max numbers at most). */
static int FslReadList(const char *text,double v[],int max)
{
	const char *p=text;
	int n=0;
	for(;;)
	{
		if(n>=max || !FslReadNum(&p,&v[n]))
		{
			return -1;
		}
		n++;
		if(*p==0)
		{
			return n;
		}
		if(*p!=',')
		{
			return -1;
		}
		p++;
	}
}

static int FslWhole(double v)
{
	return (v==floor(v));
}

/* What the lineup says about an aircraft of a scene: "F-14 Tomcat, Wings
   swept". */
static void FslAircraftNote(char *note,size_t size,const char *key,int version)
{
	int i;
	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		if(strcmp(FlyByAircraft[i].key,key)==0)
		{
			const FLYBY_AIRCRAFT *air=&FlyByAircraft[i];
			if(version<0 || version>=FLYBY_MODELS_PER_AIRCRAFT || air->model[version]==NULL)
			{
				snprintf(note,size,"%.60s (it has no version %d: its version 1 flies)",air->name,version+1);
			}
			else if(air->version[version]!=NULL)
			{
				snprintf(note,size,"%.60s, %.60s",air->name,air->version[version]);
			}
			else
			{
				snprintf(note,size,"%.60s",air->name);
			}
			return;
		}
	}
	snprintf(note,size,"not in this version's lineup");
}

/***************************************************************************/
/* The camera choice. */

static const real FslCamMin[FLYBY_SCENE_NUM_CAMERA]={50.0F,150.0F,250.0F};
static const real FslCamMax[FLYBY_SCENE_NUM_CAMERA]={199.0F,300.0F,400.0F};
static const char * const FslCamWord[FLYBY_SCENE_NUM_CAMERA]={"1997","middle","back"};

void FlyBySceneCameraRange(int camera,real *camMin,real *camMax)
{
	if(camera<0 || camera>=FLYBY_SCENE_NUM_CAMERA)
	{
		camera=FLYBY_SCENE_CAMERA_1997;
	}
	*camMin=FslCamMin[camera];
	*camMax=FslCamMax[camera];
}

int FlyBySceneCameraOf(real camMin,real camMax)
{
	int i,best=0;
	real bestOff=0.0F;
	for(i=0; i<FLYBY_SCENE_NUM_CAMERA; i++)
	{
		real off=(real)(fabs((double)(camMin-FslCamMin[i]))+fabs((double)(camMax-FslCamMax[i])));
		if(i==0 || off<bestOff)
		{
			best=i;
			bestOff=off;
		}
	}
	return best;
}

const char *FlyBySceneCameraWord(int camera)
{
	return ((camera>=0 && camera<FLYBY_SCENE_NUM_CAMERA) ? FslCamWord[camera] : FslCamWord[0]);
}

/***************************************************************************/
/* Built-in scenes and editable ones. */

void FlyBySceneEditFromDef(FLYBY_SCENEEDIT *sc,const FLYBY_SCENE_DEF *def)
{
	int a,i;
	memset(sc,0,sizeof(*sc));
	BiStrCopy(sc->key,sizeof(sc->key),def->key);
	FslSetText(sc->name,sizeof(sc->name),def->name);
	sc->show=(def->show!=0);
	sc->startHeight=def->startHeight;
	sc->startDist=def->startDist;
	sc->camera=FlyBySceneCameraOf(def->camMin,def->camMax);
	sc->nAircraft=(def->nAircraft<FLYBY_SCENE_MAX_AIRCRAFT ? def->nAircraft : FLYBY_SCENE_MAX_AIRCRAFT);
	sc->endOn=((def->endOn>=0 && def->endOn<sc->nAircraft) ? def->endOn : 0);
	for(a=0; a<sc->nAircraft; a++)
	{
		const FLYBY_SCENE_PART *from=&def->aircraft[a];
		FLYBY_SCENEEDIT_PART *to=&sc->aircraft[a];
		FslSetText(to->name,sizeof(to->name),from->name);
		BiStrCopy(to->aircraft,sizeof(to->aircraft),from->aircraft);
		to->version=from->version;
		to->back=from->back;
		to->right=from->right;
		to->up=from->up;
		to->heading=from->heading;
		to->smokeAlways=(from->smokeAlways!=0);
		to->nStep=(from->nStep<FLYBY_SCENE_MAX_STEPS ? from->nStep : FLYBY_SCENE_MAX_STEPS);
		for(i=0; i<to->nStep; i++)
		{
			to->step[i]=from->step[i];
		}
	}
}

void FlyBySceneListFromTable(FLYBY_SCENELIST *lst)
{
	int i;
	lst->n=0;
	for(i=0; i<FlyByNumScene && i<FLYBY_SCENELAYER_MAX_SCENE; i++)
	{
		FlyBySceneEditFromDef(&lst->scene[lst->n++],&FlyBySceneTable[i]);
	}
}

void FlyBySceneEditToDef(FLYBY_SCENE_DEF *def,const FLYBY_SCENEEDIT *sc)
{
	int a;
	memset(def,0,sizeof(*def));
	def->key=sc->key;
	def->name=sc->name;
	def->show=sc->show;
	def->startHeight=sc->startHeight;
	def->startDist=sc->startDist;
	FlyBySceneCameraRange(sc->camera,&def->camMin,&def->camMax);
	def->endOn=sc->endOn;
	def->nAircraft=sc->nAircraft;
	for(a=0; a<sc->nAircraft && a<FLYBY_SCENE_MAX_AIRCRAFT; a++)
	{
		const FLYBY_SCENEEDIT_PART *from=&sc->aircraft[a];
		FLYBY_SCENE_PART *to=&def->aircraft[a];
		to->name=from->name;
		to->aircraft=from->aircraft;
		to->version=from->version;
		to->back=from->back;
		to->right=from->right;
		to->up=from->up;
		to->heading=from->heading;
		to->smokeAlways=from->smokeAlways;
		to->nStep=from->nStep;
		to->step=from->step;
	}
}

int FlyBySceneSameStep(const FLYBY_SCENE_STEP *a,const FLYBY_SCENE_STEP *b)
{
	if(a->kind!=b->kind)
	{
		return BI_FALSE;
	}
	switch(a->kind)
	{
	case FLYBY_SCENE_NATIVE:
		return MtSameStep(&a->step,&b->step);
	case FLYBY_SCENE_SPEED:
		return (a->a==b->a ? BI_TRUE : BI_FALSE);
	case FLYBY_SCENE_FOLLOW:
		return ((a->target==b->target && a->a==b->a && a->b==b->b && a->seconds==b->seconds) ? BI_TRUE : BI_FALSE);
	case FLYBY_SCENE_FORM:
		return ((a->target==b->target && a->a==b->a && a->b==b->b && a->c==b->c && a->seconds==b->seconds) ? BI_TRUE : BI_FALSE);
	}
	return BI_FALSE;
}

static int FslSamePart(const FLYBY_SCENEEDIT_PART *a,const FLYBY_SCENEEDIT_PART *b,int placed)
{
	int i;
	if(strcmp(a->name,b->name)!=0 || strcmp(a->aircraft,b->aircraft)!=0 || a->version!=b->version ||
	   (a->smokeAlways!=0)!=(b->smokeAlways!=0) || a->nStep!=b->nStep)
	{
		return 0;
	}
	if(placed && (a->back!=b->back || a->right!=b->right || a->up!=b->up || a->heading!=b->heading))
	{
		return 0;
	}
	for(i=0; i<a->nStep; i++)
	{
		if(FlyBySceneSameStep(&a->step[i],&b->step[i])!=BI_TRUE)
		{
			return 0;
		}
	}
	return 1;
}

int FlyBySceneEditSame(const FLYBY_SCENEEDIT *a,const FLYBY_SCENEEDIT *b)
{
	int i;
	if(strcmp(a->key,b->key)!=0 || strcmp(a->name,b->name)!=0 || (a->show!=0)!=(b->show!=0) ||
	   a->startHeight!=b->startHeight || a->startDist!=b->startDist || a->camera!=b->camera ||
	   a->endOn!=b->endOn || a->nAircraft!=b->nAircraft)
	{
		return BI_FALSE;
	}
	for(i=0; i<a->nAircraft && i<FLYBY_SCENE_MAX_AIRCRAFT; i++)
	{
		if(!FslSamePart(&a->aircraft[i],&b->aircraft[i],i>0))
		{
			return BI_FALSE;
		}
	}
	return BI_TRUE;
}

/***************************************************************************/
/* One step as text. */

static void FslSceneStep(FLYBY_SCENE_STEP *st,int kind)
{
	memset(st,0,sizeof(*st));
	st->kind=kind;
	st->step.op=FLYBY_STEP_AHEAD;
	st->step.sgn=1;
	st->target=-1;
}

void FlyBySceneStepCall(char *call,int size,const FLYBY_SCENE_STEP *step)
{
	char a[32],b[32],c[32],sec[32];
	FslNum(a,sizeof(a),step->a);
	FslNum(b,sizeof(b),step->b);
	FslNum(c,sizeof(c),step->c);
	FslNum(sec,sizeof(sec),step->seconds);
	switch(step->kind)
	{
	case FLYBY_SCENE_SPEED:
		snprintf(call,(size_t)size,"SPEED(%s)",a);
		break;
	case FLYBY_SCENE_FOLLOW:
		snprintf(call,(size_t)size,"FOLLOW(%d,%s,%s,%s)",step->target+1,a,b,sec);
		break;
	case FLYBY_SCENE_FORM:
		snprintf(call,(size_t)size,"FORM(%d,%s,%s,%s,%s)",step->target+1,a,b,c,sec);
		break;
	default:
		MtStepMacro(call,size,&step->step);
		break;
	}
}

/* "8 m above", "8 m below" or the word for none. */
static void FslOffset(char *buf,size_t size,real v,const char *plus,const char *minus,const char *none)
{
	char num[32];
	if(v==0.0F)
	{
		BiStrCopy(buf,size,none);
		return;
	}
	FslNum(num,sizeof(num),(v>0.0F ? v : -v));
	snprintf(buf,size,"%s m %s",num,(v>0.0F ? plus : minus));
}

static void FslHowLong(char *buf,size_t size,real seconds)
{
	char num[32];
	if(seconds>0.0F)
	{
		FslNum(num,sizeof(num),seconds);
		snprintf(buf,size,"for %s s",num);
	}
	else
	{
		BiStrCopy(buf,size,"to the end of the scene");
	}
}

void FlyBySceneStepText(char *buf,int size,const FLYBY_SCENE_STEP *step)
{
	char a[48],b[48],c[48],t[48];
	switch(step->kind)
	{
	case FLYBY_SCENE_SPEED:
		FslNum(a,sizeof(a),step->a);
		snprintf(buf,(size_t)size,"Hold %s m/s from here on",a);
		break;
	case FLYBY_SCENE_FOLLOW:
		FslNum(a,sizeof(a),step->a);
		FslOffset(b,sizeof(b),step->b,"above","below","level");
		FslHowLong(t,sizeof(t),step->seconds);
		snprintf(buf,(size_t)size,"Follow aircraft %d: %s m behind, %s, %s",step->target+1,a,b,t);
		break;
	case FLYBY_SCENE_FORM:
		FslOffset(a,sizeof(a),step->a,"back","ahead","abreast");
		FslOffset(b,sizeof(b),step->b,"right","left","in line");
		FslOffset(c,sizeof(c),step->c,"above","below","level");
		FslHowLong(t,sizeof(t),step->seconds);
		snprintf(buf,(size_t)size,"Formation on aircraft %d: %s, %s, %s, %s",step->target+1,a,b,c,t);
		break;
	default:
		MtStepText(buf,size,&step->step);
		break;
	}
}

/* The values of a SPEED, FOLLOW or FORM step: BI_OK, or BI_ERR with why. */
static int FslStepRange(const FLYBY_SCENE_STEP *st,char *why,int whySize)
{
	switch(st->kind)
	{
	case FLYBY_SCENE_SPEED:
		if(!(st->a>=FLYBY_SCENE_MIN_SPEED && st->a<=FLYBY_SCENE_MAX_SPEED))
		{
			snprintf(why,(size_t)whySize,"SPEED must be %.0f to %.0f m/s",(double)FLYBY_SCENE_MIN_SPEED,(double)FLYBY_SCENE_MAX_SPEED);
			return BI_ERR;
		}
		break;
	case FLYBY_SCENE_FOLLOW:
		if(!(st->a>=0.0F && st->a<=FLYBY_SCENE_MAX_BEHIND))
		{
			snprintf(why,(size_t)whySize,"FOLLOW: 0 to %.0f m behind",(double)FLYBY_SCENE_MAX_BEHIND);
			return BI_ERR;
		}
		if(!(st->b>=-FLYBY_SCENE_MAX_OFFSET && st->b<=FLYBY_SCENE_MAX_OFFSET))
		{
			snprintf(why,(size_t)whySize,"FOLLOW: at most %.0f m above or below",(double)FLYBY_SCENE_MAX_OFFSET);
			return BI_ERR;
		}
		break;
	case FLYBY_SCENE_FORM:
		if(!(st->a>=-FLYBY_SCENE_MAX_OFFSET && st->a<=FLYBY_SCENE_MAX_OFFSET) ||
		   !(st->b>=-FLYBY_SCENE_MAX_OFFSET && st->b<=FLYBY_SCENE_MAX_OFFSET) ||
		   !(st->c>=-FLYBY_SCENE_MAX_OFFSET && st->c<=FLYBY_SCENE_MAX_OFFSET))
		{
			snprintf(why,(size_t)whySize,"FORM: at most %.0f m each way",(double)FLYBY_SCENE_MAX_OFFSET);
			return BI_ERR;
		}
		break;
	default:
		return BI_OK;
	}
	if(st->kind!=FLYBY_SCENE_SPEED)
	{
		if(st->target<0 || st->target>=FLYBY_SCENE_MAX_AIRCRAFT)
		{
			snprintf(why,(size_t)whySize,"%s: the aircraft is 1 to %d",(st->kind==FLYBY_SCENE_FOLLOW ? "FOLLOW" : "FORM"),FLYBY_SCENE_MAX_AIRCRAFT);
			return BI_ERR;
		}
		if(!(st->seconds>=0.0F && st->seconds<=FLYBY_SCENE_MAX_SECONDS))
		{
			snprintf(why,(size_t)whySize,"%s: 0 to %.0f seconds",(st->kind==FLYBY_SCENE_FOLLOW ? "FOLLOW" : "FORM"),(double)FLYBY_SCENE_MAX_SECONDS);
			return BI_ERR;
		}
	}
	return BI_OK;
}

int FlyBySceneParseStep(const char *text,FLYBY_SCENE_STEP *step,char *err,int errSize)
{
	static const struct
	{
		const char *name;
		int kind,nArg;
	} kind[]=
	{
		{"SPEED",FLYBY_SCENE_SPEED,1},
		{"FOLLOW",FLYBY_SCENE_FOLLOW,4},
		{"FORM",FLYBY_SCENE_FORM,5}
	};
	char up[160],*p,*open;
	size_t i,n;
	int k;

	FslSceneStep(step,FLYBY_SCENE_NATIVE);
	if(strlen(text)>=sizeof(up))
	{
		snprintf(err,(size_t)errSize,"the step is too long");
		return BI_ERR;
	}
	BiStrCopy(up,sizeof(up),text);
	for(i=0; up[i]!=0; i++)
	{
		up[i]=(char)toupper((unsigned char)up[i]);
	}
	p=FslTrim(up);

	open=strchr(p,'(');
	n=(open!=NULL ? (size_t)(open-p) : strlen(p));
	while(n>0 && (p[n-1]==' ' || p[n-1]=='\t'))
	{
		n--;
	}
	for(k=0; k<3; k++)
	{
		if(strlen(kind[k].name)==n && strncmp(p,kind[k].name,n)==0)
		{
			break;
		}
	}
	if(k>=3)
	{
		/* A step as in a single maneuver. */
		char why[128];
		why[0]=0;
		if(MtParseStepText(p,&step->step,why,(int)sizeof(why))!=BI_OK)
		{
			const char *w=why;
			if(strncmp(w,"Line 1: ",8)==0)
			{
				w+=8;
			}
			snprintf(err,(size_t)errSize,"%s",w);
			FslSceneStep(step,FLYBY_SCENE_NATIVE);
			return BI_ERR;
		}
		return BI_OK;
	}

	{
		double v[5];
		char *close;
		int got=-1;
		if(open!=NULL)
		{
			close=strrchr(open,')');
			if(close!=NULL && close[1]==0)
			{
				*close=0;
				got=FslReadList(open+1,v,5);
			}
		}
		if(got!=kind[k].nArg)
		{
			snprintf(err,(size_t)errSize,"%s takes %d number%s",kind[k].name,kind[k].nArg,(kind[k].nArg==1 ? "" : "s"));
			return BI_ERR;
		}
		FslSceneStep(step,kind[k].kind);
		switch(kind[k].kind)
		{
		case FLYBY_SCENE_SPEED:
			step->a=(real)v[0];
			break;
		case FLYBY_SCENE_FOLLOW:
			step->a=(real)v[1];
			step->b=(real)v[2];
			step->seconds=(real)v[3];
			break;
		default:
			step->a=(real)v[1];
			step->b=(real)v[2];
			step->c=(real)v[3];
			step->seconds=(real)v[4];
			break;
		}
		if(kind[k].kind!=FLYBY_SCENE_SPEED)
		{
			if(!FslWhole(v[0]) || v[0]<1.0 || v[0]>(double)FLYBY_SCENE_MAX_AIRCRAFT)
			{
				snprintf(err,(size_t)errSize,"%s: the aircraft is 1 to %d",kind[k].name,FLYBY_SCENE_MAX_AIRCRAFT);
				FslSceneStep(step,FLYBY_SCENE_NATIVE);
				return BI_ERR;
			}
			step->target=(int)v[0]-1;
		}
		if(FslStepRange(step,err,errSize)!=BI_OK)
		{
			FslSceneStep(step,FLYBY_SCENE_NATIVE);
			return BI_ERR;
		}
	}
	return BI_OK;
}

/***************************************************************************/
/* Is the scene sound? */

int FlyBySceneEditCheck(const FLYBY_SCENEEDIT *sc,char *why,int whySize)
{
	int a,i;
	size_t size=(size_t)whySize;

	if(!FslKeyOk(sc->key,0))
	{
		snprintf(why,size,"not a usable KEY");
		return BI_ERR;
	}
	if(sc->name[0]==0)
	{
		snprintf(why,size,"empty Name=");
		return BI_ERR;
	}
	if(!(sc->startHeight>=FLYBY_MIN_START_HEIGHT && sc->startHeight<=FLYBY_MAX_START_HEIGHT))
	{
		snprintf(why,size,"Start= must be %.0f to %.0f m",(double)FLYBY_MIN_START_HEIGHT,(double)FLYBY_MAX_START_HEIGHT);
		return BI_ERR;
	}
	if(!(sc->startDist>=FLYBY_SCENE_MIN_DIST && sc->startDist<=FLYBY_SCENE_MAX_DIST))
	{
		snprintf(why,size,"Distance= must be %.0f to %.0f m",(double)FLYBY_SCENE_MIN_DIST,(double)FLYBY_SCENE_MAX_DIST);
		return BI_ERR;
	}
	if(sc->camera<0 || sc->camera>=FLYBY_SCENE_NUM_CAMERA)
	{
		snprintf(why,size,"Camera= must be 1997, middle or back");
		return BI_ERR;
	}
	if(sc->nAircraft<2 || sc->nAircraft>FLYBY_SCENE_MAX_AIRCRAFT)
	{
		snprintf(why,size,"a scene needs two or three aircraft (Aircraft1=, Aircraft2=)");
		return BI_ERR;
	}
	if(sc->endOn<0 || sc->endOn>=sc->nAircraft)
	{
		snprintf(why,size,"EndsWith= must be one of the scene's aircraft (1 to %d)",sc->nAircraft);
		return BI_ERR;
	}
	for(a=0; a<sc->nAircraft; a++)
	{
		const FLYBY_SCENEEDIT_PART *part=&sc->aircraft[a];
		if(!FslKeyOk(part->aircraft,1))
		{
			snprintf(why,size,"Aircraft%d= needs a key of the lineup, such as F14",a+1);
			return BI_ERR;
		}
		if(part->version<0 || part->version>=FLYBY_MODELS_PER_AIRCRAFT)
		{
			snprintf(why,size,"Aircraft%d=: the version is 1 to %d",a+1,FLYBY_MODELS_PER_AIRCRAFT);
			return BI_ERR;
		}
		if(a>0 && (!(part->back>=-FLYBY_SCENE_MAX_PLACE && part->back<=FLYBY_SCENE_MAX_PLACE) ||
		           !(part->right>=-FLYBY_SCENE_MAX_PLACE && part->right<=FLYBY_SCENE_MAX_PLACE) ||
		           !(part->up>=-FLYBY_SCENE_MAX_PLACE && part->up<=FLYBY_SCENE_MAX_PLACE)))
		{
			snprintf(why,size,"Place%d=: at most %.0f m each way",a+1,(double)FLYBY_SCENE_MAX_PLACE);
			return BI_ERR;
		}
		if(a>0 && (part->heading<-0x10000L || part->heading>0x10000L))
		{
			snprintf(why,size,"Place%d=: the heading is -65536 to 65536",a+1);
			return BI_ERR;
		}
		if(part->nStep<1)
		{
			snprintf(why,size,"aircraft %d needs Step%d= lines",a+1,a+1);
			return BI_ERR;
		}
		if(part->nStep>FLYBY_SCENE_MAX_STEPS)
		{
			snprintf(why,size,"aircraft %d: more than %d steps",a+1,FLYBY_SCENE_MAX_STEPS);
			return BI_ERR;
		}
		for(i=0; i<part->nStep; i++)
		{
			const FLYBY_SCENE_STEP *st=&part->step[i];
			char err[96];
			err[0]=0;
			if(st->kind==FLYBY_SCENE_NATIVE)
			{
				/* Sound if the maneuver table's own reader takes it. */
				char call[96];
				FLYBY_STEP back;
				MtStepMacro(call,(int)sizeof(call),&st->step);
				if(MtParseStepText(call,&back,err,(int)sizeof(err))!=BI_OK)
				{
					snprintf(why,size,"Step%d=%.30s: %.40s",a+1,call,(strncmp(err,"Line 1: ",8)==0 ? err+8 : err));
					return BI_ERR;
				}
			}
			else if(st->kind==FLYBY_SCENE_SPEED || st->kind==FLYBY_SCENE_FOLLOW || st->kind==FLYBY_SCENE_FORM)
			{
				if(FslStepRange(st,err,(int)sizeof(err))!=BI_OK)
				{
					snprintf(why,size,"Step%d=: %.60s",a+1,err);
					return BI_ERR;
				}
				if(st->kind!=FLYBY_SCENE_SPEED && st->target>=sc->nAircraft)
				{
					snprintf(why,size,"Step%d=: the scene has no aircraft %d",a+1,st->target+1);
					return BI_ERR;
				}
				if(st->kind!=FLYBY_SCENE_SPEED && st->target==a)
				{
					snprintf(why,size,"Step%d=: aircraft %d can't follow itself",a+1,a+1);
					return BI_ERR;
				}
			}
			else
			{
				snprintf(why,size,"aircraft %d: an unknown kind of step",a+1);
				return BI_ERR;
			}
		}
	}
	return BI_OK;
}

/***************************************************************************/
/* Reading the sections. */

static int FslYesNo(const char *value,int *on)
{
	if(strcmp(value,"1")==0 || FslSameName(value,"yes") || FslSameName(value,"on") || FslSameName(value,"true"))
	{
		*on=1;
		return 1;
	}
	if(strcmp(value,"0")==0 || FslSameName(value,"no") || FslSameName(value,"off") || FslSameName(value,"false"))
	{
		*on=0;
		return 1;
	}
	return 0;
}

/* Apply one section (all lines of key) to sc: a copy of the built-in scene
   (nBuilt = the aircraft it has), or an empty scene (nBuilt = 0). Returns 1
   if the scene that comes out is sound, else 0 with why. *applied: some
   line was read. */
static int FslApply(FLYBY_SCENEEDIT *sc,int nBuilt,const char *text,const char *key,size_t keyLen,int *applied,char *why,size_t whySize)
{
	static FLYBY_SCENE_STEP step[FLYBY_SCENE_MAX_AIRCRAFT][FLYBY_SCENE_MAX_STEPS];   /* not on the stack */
	int have[FLYBY_SCENE_MAX_AIRCRAFT],gone[FLYBY_SCENE_MAX_AIRCRAFT],placed[FLYBY_SCENE_MAX_AIRCRAFT];
	int touched[FLYBY_SCENE_MAX_AIRCRAFT],nNew[FLYBY_SCENE_MAX_AIRCRAFT];
	const char *p=text;
	int a,i,n;

	*applied=0;
	for(a=0; a<FLYBY_SCENE_MAX_AIRCRAFT; a++)
	{
		have[a]=0;
		gone[a]=0;
		placed[a]=0;
		touched[a]=0;
		nNew[a]=0;
		if(a>=nBuilt)
		{
			memset(&sc->aircraft[a],0,sizeof(sc->aircraft[a]));
		}
	}

	while(*p!=0)
	{
		const char *tab=strchr(p,'\t'),*end=strchr(p,'\n');
		if(tab==NULL || end==NULL || tab>end)
		{
			break;
		}
		if((size_t)(tab-p)==keyLen && strncmp(p,key,keyLen)==0)
		{
			char line[2048],name[64],value[2048],word[64];
			int number;
			snprintf(line,sizeof(line),"%.*s",(int)(end-tab-1),tab+1);
			if(FslSplit(line,name,sizeof(name),value,sizeof(value)))
			{
				double v[4];
				FslWord(name,word,sizeof(word),&number);
				if(FslSceneWord(name))
				{
					*applied=1;
					if(FslSameName(name,"Name"))
					{
						if(value[0]==0)
						{
							snprintf(why,whySize,"empty Name=");
							return 0;
						}
						FslSetText(sc->name,sizeof(sc->name),value);
					}
					else if(FslSameName(name,"Show"))
					{
						if(!FslYesNo(value,&sc->show))
						{
							snprintf(why,whySize,"Show= must be 1 or 0");
							return 0;
						}
					}
					else if(FslSameName(name,"Start"))
					{
						if(FslReadList(value,v,1)!=1 || !(v[0]>=(double)FLYBY_MIN_START_HEIGHT && v[0]<=(double)FLYBY_MAX_START_HEIGHT))
						{
							snprintf(why,whySize,"Start= must be %.0f to %.0f m",(double)FLYBY_MIN_START_HEIGHT,(double)FLYBY_MAX_START_HEIGHT);
							return 0;
						}
						sc->startHeight=(real)v[0];
					}
					else if(FslSameName(name,"Distance"))
					{
						if(FslReadList(value,v,1)!=1 || !(v[0]>=(double)FLYBY_SCENE_MIN_DIST && v[0]<=(double)FLYBY_SCENE_MAX_DIST))
						{
							snprintf(why,whySize,"Distance= must be %.0f to %.0f m",(double)FLYBY_SCENE_MIN_DIST,(double)FLYBY_SCENE_MAX_DIST);
							return 0;
						}
						sc->startDist=(real)v[0];
					}
					else if(FslSameName(name,"Camera"))
					{
						for(i=0; i<FLYBY_SCENE_NUM_CAMERA; i++)
						{
							if(FslSameName(value,FslCamWord[i]))
							{
								break;
							}
						}
						if(i>=FLYBY_SCENE_NUM_CAMERA)
						{
							snprintf(why,whySize,"Camera= must be 1997, middle or back");
							return 0;
						}
						sc->camera=i;
					}
					else
					{
						if(FslReadList(value,v,1)!=1 || !FslWhole(v[0]) || v[0]<1.0 || v[0]>(double)FLYBY_SCENE_MAX_AIRCRAFT)
						{
							snprintf(why,whySize,"EndsWith= must be an aircraft, 1 to %d",FLYBY_SCENE_MAX_AIRCRAFT);
							return 0;
						}
						sc->endOn=(int)v[0]-1;
					}
				}
				else if(FslAircraftWord(name))
				{
					snprintf(why,whySize,"%.20s= needs the aircraft's number, as in %.20s1=",name,name);
					return 0;
				}
				else if(number>=0 && FslAircraftWord(word))
				{
					FLYBY_SCENEEDIT_PART *part;
					if(number<1 || number>FLYBY_SCENE_MAX_AIRCRAFT)
					{
						snprintf(why,whySize,"%.20s=: the aircraft are numbered 1 to %d",name,FLYBY_SCENE_MAX_AIRCRAFT);
						return 0;
					}
					a=number-1;
					part=&sc->aircraft[a];
					*applied=1;
					touched[a]=1;
					if(FslSameName(word,"Aircraft"))
					{
						char *comma=strchr(value,','),*k;
						int version=0;
						if(FslSameName(value,"none"))
						{
							gone[a]=1;
							have[a]=0;
						}
						else
						{
							if(comma!=NULL)
							{
								*comma=0;
								if(FslReadList(comma+1,v,1)!=1 || !FslWhole(v[0]) || v[0]<1.0 || v[0]>(double)FLYBY_MODELS_PER_AIRCRAFT)
								{
									snprintf(why,whySize,"Aircraft%d=: the version is 1 to %d",number,FLYBY_MODELS_PER_AIRCRAFT);
									return 0;
								}
								version=(int)v[0]-1;
							}
							k=FslTrim(value);
							for(i=0; k[i]!=0; i++)
							{
								k[i]=(char)toupper((unsigned char)k[i]);
							}
							if(!FslKeyOk(k,1))
							{
								snprintf(why,whySize,"Aircraft%d= needs a key of the lineup, such as F14",number);
								return 0;
							}
							BiStrCopy(part->aircraft,sizeof(part->aircraft),k);
							part->version=version;
							gone[a]=0;
							have[a]=1;
						}
					}
					else if(FslSameName(word,"Role"))
					{
						FslSetText(part->name,sizeof(part->name),value);
					}
					else if(FslSameName(word,"Place"))
					{
						if(a==0)
						{
							snprintf(why,whySize,"Place1=: aircraft 1 is where the others are placed from");
							return 0;
						}
						n=FslReadList(value,v,4);
						if(n==3)
						{
							v[3]=0.0;
						}
						if(n<3 || !FslWhole(v[3]))
						{
							snprintf(why,whySize,"Place%d= takes back,right,above and may add a heading",number);
							return 0;
						}
						for(i=0; i<3; i++)
						{
							if(!(v[i]>=-(double)FLYBY_SCENE_MAX_PLACE && v[i]<=(double)FLYBY_SCENE_MAX_PLACE))
							{
								snprintf(why,whySize,"Place%d=: at most %.0f m each way",number,(double)FLYBY_SCENE_MAX_PLACE);
								return 0;
							}
						}
						if(!(v[3]>=-65536.0 && v[3]<=65536.0))
						{
							snprintf(why,whySize,"Place%d=: the heading is -65536 to 65536",number);
							return 0;
						}
						part->back=(real)v[0];
						part->right=(real)v[1];
						part->up=(real)v[2];
						part->heading=(long)v[3];
						placed[a]=1;
					}
					else if(FslSameName(word,"Smoke"))
					{
						if(FslSameName(value,"always"))
						{
							part->smokeAlways=1;
						}
						else if(FslSameName(value,"1997"))
						{
							part->smokeAlways=0;
						}
						else
						{
							snprintf(why,whySize,"Smoke%d= must be 1997 or always",number);
							return 0;
						}
					}
					else
					{
						char err[96];
						if(nNew[a]>=FLYBY_SCENE_MAX_STEPS)
						{
							snprintf(why,whySize,"aircraft %d: more than %d steps",number,FLYBY_SCENE_MAX_STEPS);
							return 0;
						}
						err[0]=0;
						if(FlyBySceneParseStep(value,&step[a][nNew[a]],err,(int)sizeof(err))!=BI_OK)
						{
							snprintf(why,whySize,"Step%d=%.30s: %.44s",number,value,err);
							return 0;
						}
						nNew[a]++;
					}
				}
			}
		}
		p=end+1;
	}

	/* The aircraft the scene has now: 1, 2, 3 without gaps. (A new aircraft
	   without steps is turned down by FlyBySceneEditCheck below.) */
	n=0;
	for(a=0; a<FLYBY_SCENE_MAX_AIRCRAFT; a++)
	{
		int was=(a<nBuilt);
		if((was || have[a]) && !gone[a])
		{
			if(a!=n)
			{
				snprintf(why,whySize,"aircraft %d is missing: only the last aircraft can be taken out",n+1);
				return 0;
			}
			if(!was && a>0 && !placed[a])
			{
				snprintf(why,whySize,"aircraft %d needs a Place%d= line",a+1,a+1);
				return 0;
			}
			if(nNew[a]>0)
			{
				sc->aircraft[a].nStep=nNew[a];
				for(i=0; i<nNew[a]; i++)
				{
					sc->aircraft[a].step[i]=step[a][i];
				}
			}
			n++;
		}
		else
		{
			if(touched[a] && !gone[a])
			{
				snprintf(why,whySize,"aircraft %d needs an Aircraft%d= line",a+1,a+1);
				return 0;
			}
			memset(&sc->aircraft[a],0,sizeof(sc->aircraft[a]));
		}
	}
	sc->nAircraft=n;
	return (FlyBySceneEditCheck(sc,why,(int)whySize)==BI_OK);
}

static int FslIndex(const FLYBY_SCENELIST *lst,const char *key)
{
	int i;
	for(i=0; i<lst->n; i++)
	{
		if(strcmp(lst->scene[i].key,key)==0)
		{
			return i;
		}
	}
	return -1;
}

void FlyBySceneLayerRead(FLYBY_SCENELIST *lst,const FLYBY_SETTINGS *s,FLYBY_SCENELAYER_INFO *info)
{
	static FLYBY_SCENEEDIT sc;   /* not on the stack */
	const char *p;
	int i;

	FlyBySceneListFromTable(lst);
	if(info!=NULL)
	{
		memset(info,0,sizeof(*info));
		for(i=0; i<lst->n; i++)
		{
			info->shipped[i]=1;
		}
	}

	/* Each section once, in the order first seen. */
	for(p=s->sceneText; *p!=0; )
	{
		const char *tab=strchr(p,'\t'),*end=strchr(p,'\n'),*q;
		int seen=0;
		if(tab==NULL || end==NULL || tab>end)
		{
			break;
		}
		for(q=s->sceneText; q<p; q=strchr(q,'\n')+1)
		{
			if(strncmp(q,p,(size_t)(tab-p)+1)==0)
			{
				seen=1;
				break;
			}
		}
		if(seen==0)
		{
			char key[FLYBY_SCENELAYER_KEY_LEN+8],why[96];
			int idx,ok,applied=0;
			snprintf(key,sizeof(key),"%.*s",(int)(tab-p),p);
			why[0]=0;
			idx=FslIndex(lst,key);
			if(!FslKeyOk(key,0))
			{
				ok=0;
				snprintf(why,sizeof(why),"not a usable KEY");
			}
			else
			{
				if(idx>=0)
				{
					sc=lst->scene[idx];
				}
				else
				{
					memset(&sc,0,sizeof(sc));
					BiStrCopy(sc.key,sizeof(sc.key),key);
					BiStrCopy(sc.name,sizeof(sc.name),key);
					sc.show=1;
					sc.startHeight=FLYBY_SCENE_DEFAULT_START;
					sc.startDist=FLYBY_SCENE_DEFAULT_DIST;
					sc.camera=FLYBY_SCENE_CAMERA_1997;
				}
				ok=FslApply(&sc,(idx>=0 ? sc.nAircraft : 0),s->sceneText,key,strlen(key),&applied,why,sizeof(why));
				if(ok && idx<0 && lst->n>=FLYBY_SCENELAYER_MAX_SCENE)
				{
					ok=0;
					snprintf(why,sizeof(why),"more than %d scenes",FLYBY_SCENELAYER_MAX_SCENE);
				}
			}
			if(ok)
			{
				if(idx>=0)
				{
					lst->scene[idx]=sc;
					if(info!=NULL && applied)
					{
						info->changed[idx]=1;
					}
				}
				else
				{
					lst->scene[lst->n++]=sc;
				}
			}
			else if(info!=NULL && info->nBad<FLYBY_SCENELAYER_MAX_BAD)
			{
				BiStrCopy(info->badKey[info->nBad],sizeof(info->badKey[0]),key);
				BiStrCopy(info->badWhy[info->nBad],sizeof(info->badWhy[0]),why);
				info->nBad++;
			}
		}
		p=end+1;
	}
}

/***************************************************************************/
/* Writing the sections. */

typedef struct
{
	char *buf;
	size_t size,len;
	int overflow;
} FSL_OUT;

static void FslPut(FSL_OUT *o,const char *key,const char *line)
{
	size_t need=strlen(key)+strlen(line)+2;
	if(o->overflow || o->len+need+1>o->size)
	{
		o->overflow=1;
		return;
	}
	snprintf(o->buf+o->len,o->size-o->len,"%s\t%s\n",key,line);
	o->len+=need;
}

/* A line and its note, the notes in a column. */
static void FslPutNoted(FSL_OUT *o,const char *key,const char *text,const char *note)
{
	char line[480];
	size_t n=strlen(text);
	snprintf(line,sizeof(line),"%s%*s# %s",text,(int)(n<26 ? 26-n : 1),"",note);
	FslPut(o,key,line);
}

/* Copy the lines of key from old that this version doesn't read (all lines
   if all!=0). */
static void FslKeepLines(FSL_OUT *o,const char *old,const char *key,int all)
{
	const char *p=old;
	size_t n=strlen(key);
	while(*p!=0)
	{
		const char *tab=strchr(p,'\t'),*end=strchr(p,'\n');
		if(tab==NULL || end==NULL || tab>end)
		{
			break;
		}
		if((size_t)(tab-p)==n && strncmp(p,key,n)==0)
		{
			char line[2048],name[64],value[2048],word[64];
			int known=0,number;
			snprintf(line,sizeof(line),"%.*s",(int)(end-tab-1),tab+1);
			if(!all && FslSplit(line,name,sizeof(name),value,sizeof(value)))
			{
				FslWord(name,word,sizeof(word),&number);
				known=(FslSceneWord(name) || FslAircraftWord(name) || (number>=0 && FslAircraftWord(word)));
			}
			if(all || !known)
			{
				FslPut(o,key,line);
			}
		}
		p=end+1;
	}
}

static void FslPutShow(FSL_OUT *o,const char *key,int show)
{
	if(show)
	{
		FslPutNoted(o,key,"Show=1","shown: the screensaver flies it");
	}
	else
	{
		FslPutNoted(o,key,"Show=0","hidden: kept, never flown");
	}
}

static void FslPutStart(FSL_OUT *o,const FLYBY_SCENEEDIT *sc)
{
	char num[32],text[64];
	FslNum(num,sizeof(num),sc->startHeight);
	snprintf(text,sizeof(text),"Start=%s",num);
	FslPutNoted(o,sc->key,text,"start height, m");
}

static void FslPutDistance(FSL_OUT *o,const FLYBY_SCENEEDIT *sc)
{
	char num[32],text[64];
	FslNum(num,sizeof(num),sc->startDist);
	snprintf(text,sizeof(text),"Distance=%s",num);
	FslPutNoted(o,sc->key,text,"aircraft 1 starts this far from the field center, m");
}

static void FslPutCamera(FSL_OUT *o,const FLYBY_SCENEEDIT *sc)
{
	char text[64],note[120];
	real camMin,camMax;
	FlyBySceneCameraRange(sc->camera,&camMin,&camMax);
	snprintf(text,sizeof(text),"Camera=%s",FlyBySceneCameraWord(sc->camera));
	snprintf(note,sizeof(note),"the camera stands %.0f-%.0f m from the field center (1997, middle or back)",(double)camMin,(double)camMax);
	FslPutNoted(o,sc->key,text,note);
}

static void FslPutEndsWith(FSL_OUT *o,const FLYBY_SCENEEDIT *sc)
{
	char text[64],note[120];
	snprintf(text,sizeof(text),"EndsWith=%d",sc->endOn+1);
	snprintf(note,sizeof(note),"the scene ends when aircraft %d has flown its steps",sc->endOn+1);
	FslPutNoted(o,sc->key,text,note);
}

static void FslPutAircraft(FSL_OUT *o,const char *key,int a,const FLYBY_SCENEEDIT_PART *part)
{
	char text[96],note[160];
	if(part->version!=0)
	{
		snprintf(text,sizeof(text),"Aircraft%d=%s,%d",a+1,part->aircraft,part->version+1);
	}
	else
	{
		snprintf(text,sizeof(text),"Aircraft%d=%s",a+1,part->aircraft);
	}
	FslAircraftNote(note,sizeof(note),part->aircraft,part->version);
	FslPutNoted(o,key,text,note);
}

static void FslPutRole(FSL_OUT *o,const char *key,int a,const FLYBY_SCENEEDIT_PART *part)
{
	char text[96];
	snprintf(text,sizeof(text),"Role%d=%s",a+1,part->name);   /* no note: a role may contain # */
	FslPut(o,key,text);
}

static void FslPutPlace(FSL_OUT *o,const char *key,int a,const FLYBY_SCENEEDIT_PART *part)
{
	char b[32],r[32],u[32],text[160],note[240],tb[48],tr[48],tu[48],th[64];
	FslNum(b,sizeof(b),part->back);
	FslNum(r,sizeof(r),part->right);
	FslNum(u,sizeof(u),part->up);
	FslOffset(tb,sizeof(tb),part->back,"behind","ahead","abreast");
	FslOffset(tr,sizeof(tr),part->right,"right","left","in line");
	FslOffset(tu,sizeof(tu),part->up,"above","below","level");
	if(part->heading!=0)
	{
		double deg=(double)(part->heading<0 ? -part->heading : part->heading)*360.0/65536.0;
		snprintf(text,sizeof(text),"Place%d=%s,%s,%s,%ld",a+1,b,r,u,part->heading);
		snprintf(th,sizeof(th),", heading %.4g deg to the %s",deg,(part->heading>0 ? "left" : "right"));
	}
	else
	{
		snprintf(text,sizeof(text),"Place%d=%s,%s,%s",a+1,b,r,u);
		th[0]=0;
	}
	snprintf(note,sizeof(note),"from aircraft 1: %s, %s, %s%s",tb,tr,tu,th);
	FslPutNoted(o,key,text,note);
}

static void FslPutSmoke(FSL_OUT *o,const char *key,int a,const FLYBY_SCENEEDIT_PART *part)
{
	char text[32];
	snprintf(text,sizeof(text),"Smoke%d=%s",a+1,(part->smokeAlways ? "always" : "1997"));
	FslPutNoted(o,key,text,(part->smokeAlways ? "smoke on the whole time" : "smoke as in 1997"));
}

static void FslPutSteps(FSL_OUT *o,const char *key,int a,const FLYBY_SCENEEDIT_PART *part)
{
	int j;
	for(j=0; j<part->nStep; j++)
	{
		char call[96],txt[160],text[128];
		FlyBySceneStepCall(call,(int)sizeof(call),&part->step[j]);
		FlyBySceneStepText(txt,(int)sizeof(txt),&part->step[j]);
		snprintf(text,sizeof(text),"Step%d=%s",a+1,call);
		FslPutNoted(o,key,text,txt);
	}
}

static int FslStepsDiffer(const FLYBY_SCENEEDIT_PART *a,const FLYBY_SCENEEDIT_PART *b)
{
	int j;
	if(a->nStep!=b->nStep)
	{
		return 1;
	}
	for(j=0; j<a->nStep; j++)
	{
		if(FlyBySceneSameStep(&a->step[j],&b->step[j])!=BI_TRUE)
		{
			return 1;
		}
	}
	return 0;
}

/* One aircraft, whole. */
static void FslPutPart(FSL_OUT *o,const char *key,int a,const FLYBY_SCENEEDIT_PART *part)
{
	FslPutAircraft(o,key,a,part);
	if(part->name[0]!=0)
	{
		FslPutRole(o,key,a,part);
	}
	if(a>0)
	{
		FslPutPlace(o,key,a,part);
	}
	if(part->smokeAlways)
	{
		FslPutSmoke(o,key,a,part);
	}
	FslPutSteps(o,key,a,part);
}

static int FslWasBad(const FLYBY_SCENELAYER_INFO *info,const char *key)
{
	int k;
	for(k=0; k<info->nBad; k++)
	{
		if(strcmp(info->badKey[k],key)==0)
		{
			return 1;
		}
	}
	return 0;
}

int FlyBySceneLayerWrite(FLYBY_SETTINGS *s,const FLYBY_SCENELIST *lst)
{
	static char out[FLYBY_SETTINGS_MAX_EXTRA];
	static FLYBY_SCENELIST check;   /* big: not on the stack */
	static FLYBY_SCENEEDIT base;
	FLYBY_SCENELAYER_INFO info;
	FSL_OUT o;
	int i,k,a;

	for(i=0; i<lst->n; i++)
	{
		char why[96];
		if(FlyBySceneEditCheck(&lst->scene[i],why,(int)sizeof(why))!=BI_OK)
		{
			return BI_ERR;
		}
	}

	o.buf=out;
	o.size=sizeof(out);
	o.len=0;
	o.overflow=0;
	out[0]=0;

	FlyBySceneLayerRead(&check,s,&info);   /* which of the old sections couldn't be read */

	for(i=0; i<lst->n; i++)
	{
		const FLYBY_SCENEEDIT *sc=&lst->scene[i];
		const FLYBY_SCENE_DEF *def=FlyBySceneFind(sc->key);
		size_t before=o.len;
		char line[200];
		if(def!=NULL)
		{
			/* A built-in scene: what differs. */
			FlyBySceneEditFromDef(&base,def);
			if(strcmp(sc->name,base.name)!=0)
			{
				snprintf(line,sizeof(line),"Name=%s",sc->name);
				FslPut(&o,sc->key,line);
			}
			if((sc->show!=0)!=(base.show!=0))
			{
				FslPutShow(&o,sc->key,sc->show);
			}
			if(sc->startHeight!=base.startHeight)
			{
				FslPutStart(&o,sc);
			}
			if(sc->startDist!=base.startDist)
			{
				FslPutDistance(&o,sc);
			}
			if(sc->camera!=base.camera)
			{
				FslPutCamera(&o,sc);
			}
			if(sc->endOn!=base.endOn)
			{
				FslPutEndsWith(&o,sc);
			}
			for(a=0; a<FLYBY_SCENE_MAX_AIRCRAFT; a++)
			{
				const FLYBY_SCENEEDIT_PART *part=&sc->aircraft[a],*was=&base.aircraft[a];
				if(a>=sc->nAircraft)
				{
					if(a<base.nAircraft)
					{
						snprintf(line,sizeof(line),"Aircraft%d=none",a+1);
						FslPutNoted(&o,sc->key,line,"taken out of the scene");
					}
				}
				else if(a>=base.nAircraft)
				{
					FslPutPart(&o,sc->key,a,part);
				}
				else
				{
					if(strcmp(part->aircraft,was->aircraft)!=0 || part->version!=was->version)
					{
						FslPutAircraft(&o,sc->key,a,part);
					}
					if(strcmp(part->name,was->name)!=0)
					{
						FslPutRole(&o,sc->key,a,part);
					}
					if(a>0 && (part->back!=was->back || part->right!=was->right || part->up!=was->up || part->heading!=was->heading))
					{
						FslPutPlace(&o,sc->key,a,part);
					}
					if((part->smokeAlways!=0)!=(was->smokeAlways!=0))
					{
						FslPutSmoke(&o,sc->key,a,part);
					}
					if(FslStepsDiffer(part,was))
					{
						FslPutSteps(&o,sc->key,a,part);
					}
				}
			}
		}
		else
		{
			/* Your own scene: whole. */
			snprintf(line,sizeof(line),"Name=%s",sc->name);
			FslPut(&o,sc->key,line);
			if(!sc->show)
			{
				FslPutShow(&o,sc->key,0);
			}
			FslPutStart(&o,sc);
			FslPutDistance(&o,sc);
			FslPutCamera(&o,sc);
			FslPutEndsWith(&o,sc);
			for(a=0; a<sc->nAircraft; a++)
			{
				FslPutPart(&o,sc->key,a,&sc->aircraft[a]);
			}
		}
		/* A built-in scene as built whose section couldn't be read: the
		   section stays as it was. Else: the lines a newer version wrote. */
		FslKeepLines(&o,s->sceneText,sc->key,(o.len==before && FslWasBad(&info,sc->key)));
	}

	/* Sections that couldn't be read, of scenes that are not in the list:
	   kept as they were. */
	for(k=0; k<info.nBad; k++)
	{
		if(FslIndex(lst,info.badKey[k])<0)
		{
			FslKeepLines(&o,s->sceneText,info.badKey[k],1);
		}
	}

	if(o.overflow)
	{
		return BI_ERR;
	}
	memcpy(s->sceneText,out,o.len+1);
	s->sceneTextLen=(int)o.len;
	return BI_OK;
}

/***************************************************************************/
/* Editing (10c-3). */

void FlyBySceneSetText(char *dst,int size,const char *src)
{
	if(size>0)
	{
		FslSetText(dst,(size_t)size,src);
	}
}

void FlyBySceneStepDefault(FLYBY_SCENE_STEP *step,int kind,int target)
{
	FslSceneStep(step,kind);
	switch(kind)
	{
	case FLYBY_SCENE_SPEED:
		step->a=90.0F;
		break;
	case FLYBY_SCENE_FOLLOW:
		step->target=target;
		step->a=120.0F;    /* m behind */
		step->b=8.0F;      /* m above: an overshoot passes over the other aircraft */
		break;
	case FLYBY_SCENE_FORM:
		step->target=target;
		step->a=30.0F;     /* m back */
		step->b=40.0F;     /* m to the right */
		break;
	default:
		step->kind=FLYBY_SCENE_NATIVE;
		step->step.dist=300.0F;
		break;
	}
}

static void FslNativeStep(FLYBY_SCENE_STEP *st,int op,real dist,long angle,int sgn)
{
	FslSceneStep(st,FLYBY_SCENE_NATIVE);
	st->step.op=op;
	st->step.dist=dist;
	st->step.angle=angle;
	st->step.sgn=sgn;
}

/* Is this KEY free for a new scene? */
static int FslKeyFree(const FLYBY_SCENELIST *lst,const FLYBY_SCENELAYER_INFO *avoid,const char *key)
{
	int k;
	if(FslIndex(lst,key)>=0 || FlyBySceneFind(key)!=NULL)
	{
		return 0;
	}
	if(avoid!=NULL)
	{
		for(k=0; k<avoid->nBad && k<FLYBY_SCENELAYER_MAX_BAD; k++)
		{
			if(strcmp(avoid->badKey[k],key)==0)
			{
				return 0;
			}
		}
	}
	return 1;
}

/* A KEY from a name: capitals, digits and _, not a digit first, free. */
static void FslMakeKey(char *key,size_t size,const FLYBY_SCENELIST *lst,const FLYBY_SCENELAYER_INFO *avoid,const char *name)
{
	char base[FLYBY_SCENELAYER_KEY_LEN];
	int i,n=0,k;
	if(!('A'<=toupper((unsigned char)name[0]) && toupper((unsigned char)name[0])<='Z'))
	{
		base[n++]='S';   /* "2 on 1" -> S2_ON_1 */
	}
	for(i=0; name[i]!=0 && n<FLYBY_SCENELAYER_KEY_LEN-6; i++)
	{
		int c=toupper((unsigned char)name[i]);
		if(('A'<=c && c<='Z') || ('0'<=c && c<='9'))
		{
			base[n++]=(char)c;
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
	if(n==0)
	{
		BiStrCopy(base,sizeof(base),"SCENE");
	}
	BiStrCopy(key,size,base);
	for(k=2; !FslKeyFree(lst,avoid,key) && k<1000; k++)
	{
		char num[FLYBY_SCENELAYER_KEY_LEN+16];
		snprintf(num,sizeof(num),"%s_%d",base,k);
		BiStrCopy(key,size,num);
	}
}

/* The lineup key a starter scene uses: want if the lineup has it, else
   the lineup's aircraft number other. */
static const char *FslLineupKey(const char *want,int other)
{
	int i;
	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		if(strcmp(FlyByAircraft[i].key,want)==0)
		{
			return want;
		}
	}
	return (FlyByNumAircraft>0 ? FlyByAircraft[other<FlyByNumAircraft ? other : 0].key : want);
}

int FlyBySceneListAdd(FLYBY_SCENELIST *lst,const FLYBY_SCENEEDIT *like,const FLYBY_SCENELAYER_INFO *avoid)
{
	FLYBY_SCENEEDIT *sc;
	char name[FLYBY_SCENELAYER_NAME_LEN+16];
	if(lst->n>=FLYBY_SCENELAYER_MAX_SCENE)
	{
		return -1;
	}
	sc=&lst->scene[lst->n];
	if(like!=NULL)
	{
		if(like!=sc)
		{
			memcpy(sc,like,sizeof(*sc));
		}
		snprintf(name,sizeof(name),"Copy of %s",like->name);
	}
	else
	{
		FLYBY_SCENEEDIT_PART *lead,*wing;
		memset(sc,0,sizeof(*sc));
		BiStrCopy(name,sizeof(name),"New scene");
		sc->startHeight=FLYBY_SCENE_DEFAULT_START;
		sc->startDist=FLYBY_SCENE_DEFAULT_DIST;
		sc->camera=FLYBY_SCENE_CAMERA_1997;
		sc->endOn=0;
		sc->nAircraft=2;

		/* The first flies half a circle beside the field ... */
		lead=&sc->aircraft[0];
		BiStrCopy(lead->name,sizeof(lead->name),"Defender");
		BiStrCopy(lead->aircraft,sizeof(lead->aircraft),FslLineupKey("F14",0));
		lead->nStep=5;
		FslNativeStep(&lead->step[0],FLYBY_STEP_AHEAD,400.0F,0,1);
		FslNativeStep(&lead->step[1],FLYBY_STEP_BANK,0.0F,13653,1);    /* 75 deg left */
		FslNativeStep(&lead->step[2],FLYBY_STEP_TURN,0.0F,32768,1);    /* 180 deg left */
		FslNativeStep(&lead->step[3],FLYBY_STEP_BANK,0.0F,13653,-1);
		FslNativeStep(&lead->step[4],FLYBY_STEP_AHEAD,400.0F,0,1);

		/* ... and the second follows it. */
		wing=&sc->aircraft[1];
		BiStrCopy(wing->name,sizeof(wing->name),"Attacker");
		BiStrCopy(wing->aircraft,sizeof(wing->aircraft),FslLineupKey("SU27",1));
		wing->back=200.0F;
		wing->up=8.0F;
		wing->nStep=1;
		FlyBySceneStepDefault(&wing->step[0],FLYBY_SCENE_FOLLOW,0);
	}
	FslSetText(sc->name,sizeof(sc->name),name);
	sc->show=1;
	FslMakeKey(sc->key,sizeof(sc->key),lst,avoid,sc->name);
	return lst->n++;
}

void FlyBySceneListDelete(FLYBY_SCENELIST *lst,int i)
{
	if(i<0 || i>=lst->n)
	{
		return;
	}
	for(; i<lst->n-1; i++)
	{
		lst->scene[i]=lst->scene[i+1];
	}
	lst->n--;
}

int FlyBySceneAddAircraft(FLYBY_SCENEEDIT *sc)
{
	FLYBY_SCENEEDIT_PART *neo;
	const FLYBY_SCENEEDIT_PART *last;
	int a=sc->nAircraft;
	if(a<1 || a>=FLYBY_SCENE_MAX_AIRCRAFT)
	{
		return -1;
	}
	last=&sc->aircraft[a-1];
	neo=&sc->aircraft[a];
	memset(neo,0,sizeof(*neo));
	BiStrCopy(neo->aircraft,sizeof(neo->aircraft),last->aircraft);
	neo->version=last->version;
	neo->back=BiSmaller(last->back+150.0F,FLYBY_SCENE_MAX_PLACE);
	neo->right=last->right;
	neo->up=BiSmaller(last->up+8.0F,FLYBY_SCENE_MAX_PLACE);
	neo->heading=last->heading;
	neo->nStep=1;
	FlyBySceneStepDefault(&neo->step[0],FLYBY_SCENE_FOLLOW,a-1);
	sc->nAircraft=a+1;
	return a;
}

int FlyBySceneStepsOn(const FLYBY_SCENEEDIT *sc,int a)
{
	int b,i,n=0;
	for(b=0; b<sc->nAircraft && b<FLYBY_SCENE_MAX_AIRCRAFT; b++)
	{
		const FLYBY_SCENEEDIT_PART *part=&sc->aircraft[b];
		for(i=0; b!=a && i<part->nStep; i++)
		{
			if((part->step[i].kind==FLYBY_SCENE_FOLLOW || part->step[i].kind==FLYBY_SCENE_FORM) && part->step[i].target==a)
			{
				n++;
			}
		}
	}
	return n;
}

int FlyBySceneRemoveAircraft(FLYBY_SCENEEDIT *sc,int a)
{
	int b,i;
	if(sc->nAircraft!=FLYBY_SCENE_MAX_AIRCRAFT || a<1 || a>=sc->nAircraft)
	{
		return BI_ERR;
	}
	for(b=a; b<sc->nAircraft-1; b++)
	{
		sc->aircraft[b]=sc->aircraft[b+1];
	}
	sc->nAircraft--;
	memset(&sc->aircraft[sc->nAircraft],0,sizeof(sc->aircraft[0]));
	if(sc->endOn==a)
	{
		sc->endOn=0;
	}
	else if(sc->endOn>a)
	{
		sc->endOn--;
	}
	for(b=0; b<sc->nAircraft; b++)
	{
		FLYBY_SCENEEDIT_PART *part=&sc->aircraft[b];
		int n=0;
		for(i=0; i<part->nStep; i++)
		{
			FLYBY_SCENE_STEP st=part->step[i];
			if(st.kind==FLYBY_SCENE_FOLLOW || st.kind==FLYBY_SCENE_FORM)
			{
				if(st.target==a)
				{
					continue;       /* it followed the aircraft that is gone */
				}
				if(st.target>a)
				{
					st.target--;
				}
				if(st.target==b)
				{
					continue;       /* can't happen in a sound scene: never follow itself */
				}
			}
			part->step[n++]=st;
		}
		part->nStep=n;
		if(n==0)
		{
			FslNativeStep(&part->step[0],FLYBY_STEP_AHEAD,1000.0F,0,1);
			part->nStep=1;
		}
	}
	return BI_OK;
}
