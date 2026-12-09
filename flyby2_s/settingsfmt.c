/* FLYBY2 settings file: the text format (plain C, no Windows calls).
   See settings.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <bistr.h>

#include "lineup.h"
#include "settings.h"
#include "glowcolors.h"

void FlyBySettingsDefaults(FLYBY_SETTINGS *s)
{
	int i;
	s->valid=0;
	s->version=0;
	s->saved[0]=0;
	s->steadyTiming=1;
	s->glowFlicker=1;
	s->wideView=1;
	for(i=0; i<FLYBY_MAX_AIRCRAFT; i++)
	{
		s->aircraft[i]=1;
	}
	s->timingLog=0;
	s->steppedManeuvers=0;
	s->testScene=0;
	s->scenes=0;
	for(i=0; i<FLYBY_MAX_AIRCRAFT; i++)
	{
		s->glowTune[i].flicker=-1;
		s->glowTune[i].blink=-1;
		s->glowTune[i].swing10=-1;
		s->glowTune[i].steps=-1;
		s->glowTune[i].color=-1;
		s->canopy[i]=-1;
		s->versions[i]=0;
		s->noManeuvers[i][0]=0;
		s->addManeuvers[i][0]=0;
		FlyBySettingsSmokeTuneDefaults(&s->smokeTune[i]);
	}
	s->maneuvers[0]=0;
	s->maneuversLen=0;
	s->sceneText[0]=0;
	s->sceneTextLen=0;
	s->extra[0]=0;
	s->extraLen=0;
	s->nUnknown=0;
	s->nKnown=0;
}

/* ---- reading ---- */

static int FlyBySettingsSameName(const char *a,const char *b)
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

/* 1/0 from "1", "0", "yes", "no", "on", "off", "true", "false".
   Returns 0 if the value is none of those (*v unchanged). */
static int FlyBySettingsBool(const char *str,int *v)
{
	static const char * const yes[]={"1","yes","on","true"};
	static const char * const no[]={"0","no","off","false"};
	int i;
	for(i=0; i<4; i++)
	{
		if(FlyBySettingsSameName(str,yes[i]))
		{
			*v=1;
			return 1;
		}
		if(FlyBySettingsSameName(str,no[i]))
		{
			*v=0;
			return 1;
		}
	}
	return 0;
}

/* A whole number (digits only). Returns 0 if str isn't one. */
static int FlyBySettingsInt(const char *str,int *v)
{
	long x=0;
	const char *p=str;
	if(*p==0)
	{
		return 0;
	}
	for(; *p!=0; p++)
	{
		if(*p<'0' || '9'<*p || x>100000000L)
		{
			return 0;
		}
		x=x*10+(*p-'0');
	}
	*v=(int)x;
	return 1;
}

/* "YYYY-MM-DDTHH:MM:SSZ" */
static int FlyBySettingsIsStamp(const char *str)
{
	static const char form[]="0000-00-00T00:00:00Z";
	int i;
	for(i=0; form[i]!=0; i++)
	{
		if(form[i]=='0' ? (str[i]<'0' || '9'<str[i]) : str[i]!=form[i])
		{
			return 0;
		}
	}
	return str[i]==0;
}

static void FlyBySettingsKeep(FLYBY_SETTINGS *s,const char *section,const char *line)
{
	size_t need=strlen(section)+strlen(line)+2;
	s->nUnknown++;
	if((size_t)s->extraLen+need<sizeof(s->extra))
	{
		snprintf(s->extra+s->extraLen,sizeof(s->extra)-(size_t)s->extraLen,"%s\t%s\n",section,line);
		s->extraLen+=(int)need;
	}
}

/* A number with at most one decimal ("2", "2.5"), in tenths. */
static int FlyBySettingsTenths(const char *str,int *v)
{
	char whole[16];
	const char *dot=strchr(str,'.');
	int w,d=0;
	if(dot==NULL)
	{
		if(!FlyBySettingsInt(str,&w) || w>100000)
		{
			return 0;
		}
		*v=w*10;
		return 1;
	}
	if((size_t)(dot-str)>=sizeof(whole) || dot==str || dot[1]<'0' || '9'<dot[1] || dot[2]!=0)
	{
		return 0;
	}
	memcpy(whole,str,(size_t)(dot-str));
	whole[dot-str]=0;
	if(!FlyBySettingsInt(whole,&w) || w>100000)
	{
		return 0;
	}
	d=dot[1]-'0';
	*v=w*10+d;
	return 1;
}

/* The aircraft of an [Aircraft.KEY] section name, or -1. */
static int FlyBySettingsTuneSection(const char *section)
{
	int i;
	if(strlen(section)<10 || section[8]!='.')
	{
		return -1;
	}
	{
		char head[9];
		memcpy(head,section,8);
		head[8]=0;
		if(!FlyBySettingsSameName(head,"Aircraft"))
		{
			return -1;
		}
	}
	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		if(FlyBySettingsSameName(section+9,FlyByAircraft[i].key))
		{
			return i;
		}
	}
	return -1;
}

/* Versions=1,2 -> bit mask of the aircraft's models; all of them = 0. */
static int FlyBySettingsVersions(int a,const char *str,int *v)
{
	int mask=0,all=0,j;
	const char *p=str;
	for(j=0; j<FLYBY_MODELS_PER_AIRCRAFT; j++)
	{
		if(FlyByAircraft[a].model[j]!=NULL)
		{
			all|=(1<<j);
		}
	}
	while(*p!=0)
	{
		int n;
		while(*p==' ' || *p=='\t' || *p==',')
		{
			p++;
		}
		if(*p==0)
		{
			break;
		}
		if(*p<'1' || '9'<*p || (p[1]>='0' && p[1]<='9'))
		{
			return 2;
		}
		n=*p-'1';
		if(n>=FLYBY_MODELS_PER_AIRCRAFT || (all&(1<<n))==0)
		{
			return 2;
		}
		mask|=(1<<n);
		p++;
		if(*p!=0 && *p!=',' && *p!=' ' && *p!='\t')
		{
			return 2;
		}
	}
	if(mask==0)
	{
		return 2;   /* at least one version flies */
	}
	*v=(mask==all ? 0 : mask);
	return 1;
}

/* NoManeuvers=KEY,KEY: checked (letters, digits, _), upper-cased, no
   repeats, written back as KEY,KEY. */
static int FlyBySettingsKeyList(const char *str,char *out,size_t outSize)
{
	const char *p=str;
	out[0]=0;
	while(*p!=0)
	{
		char key[FLYBY_MANEUVER_KEY_LEN];
		size_t n=0;
		while(*p==' ' || *p=='\t' || *p==',')
		{
			p++;
		}
		if(*p==0)
		{
			break;
		}
		while(*p!=0 && *p!=',' && *p!=' ' && *p!='\t')
		{
			int c=toupper((unsigned char)*p);
			if(!(('A'<=c && c<='Z') || ('0'<=c && c<='9') || c=='_') || n+1>=sizeof(key))
			{
				return 2;
			}
			key[n++]=(char)c;
			p++;
		}
		key[n]=0;
		{
			/* skip a repeat */
			const char *q=out;
			int seen=0;
			while(*q!=0)
			{
				const char *e=strchr(q,',');
				size_t len=(e!=NULL ? (size_t)(e-q) : strlen(q));
				if(len==n && strncmp(q,key,n)==0)
				{
					seen=1;
				}
				q+=len+(e!=NULL ? 1 : 0);
			}
			if(seen==0)
			{
				if(strlen(out)+n+2>outSize)
				{
					return 2;
				}
				if(out[0]!=0)
				{
					BiStrAppend(out,outSize,",");
				}
				BiStrAppend(out,outSize,key);
			}
		}
	}
	return 1;
}

/* GlowColor= names (12e). */
static const struct
{
	const char *name,*name2;
	int col15;
} FlyBySettingsGlowNames[]=
{
	{"Red","Red",FLYBY_GLOW_RED},
	{"Orange","Orange",FLYBY_GLOW_ORANGE},
	{"LightOrange","Light orange",FLYBY_GLOW_LIGHTORANGE},
	{"DeepOrange","Deep orange",FLYBY_GLOW_DEEPORANGE},
	{"Salmon","Salmon",FLYBY_GLOW_SALMON},
};
#define FLYBY_SETTINGS_NUM_GLOW_NAMES ((int)(sizeof(FlyBySettingsGlowNames)/sizeof(FlyBySettingsGlowNames[0])))

const char *FlyBySettingsGlowColorName(int col15)
{
	int i;
	for(i=0; i<FLYBY_SETTINGS_NUM_GLOW_NAMES; i++)
	{
		if(FlyBySettingsGlowNames[i].col15==col15)
		{
			return FlyBySettingsGlowNames[i].name2;
		}
	}
	return NULL;
}

/* Canopy=r,g,b (0-255 each) -> 15-bit code (5 bits a channel, rounded). */
static int FlyBySettingsRgb(const char *str,int *col15)
{
	int c[3],k=0,v;
	const char *p=str;
	char num[8];
	while(k<3)
	{
		size_t n=0;
		while(*p==' ' || *p=='\t')
		{
			p++;
		}
		while('0'<=*p && *p<='9' && n+1<sizeof(num))
		{
			num[n++]=*p++;
		}
		num[n]=0;
		if(n==0 || !FlyBySettingsInt(num,&v) || v>255)
		{
			return 0;
		}
		c[k++]=(v*31+127)/255;
		while(*p==' ' || *p=='\t')
		{
			p++;
		}
		if(k<3)
		{
			if(*p!=',')
			{
				return 0;
			}
			p++;
		}
	}
	if(*p!=0)
	{
		return 0;
	}
	*col15=(c[1]<<10)|(c[0]<<5)|c[2];
	return 1;
}

/* Smoke= / SmokeFrom= / SmokeWidth= names (Bucket 14), in the order of their
   FLYBY_SMOKE_ codes (settings.h). */
static const char * const FlyBySettingsSmokeLayoutNames[]={"Engines","Groups","One","1997"};
static const char * const FlyBySettingsSmokeFromNames[]={"Tail","Exhaust"};
static const char * const FlyBySettingsSmokeWidthNames[]={"Thin","Engines","EnginesMax10"};
#define FLYBY_SETTINGS_NAMES(a) ((int)(sizeof(a)/sizeof((a)[0])))

/* One of the names -> its code. 1 ok, 2 not one of them. */
static int FlyBySettingsPick(const char *value,const char * const *names,int n,int *v)
{
	int k;
	for(k=0; k<n; k++)
	{
		if(FlyBySettingsSameName(value,names[k]))
		{
			*v=k;
			return 1;
		}
	}
	return 2;
}

/* An int setting with a range: 1 ok, 2 known but unreadable or out of range. */
static int FlyBySettingsRange(int ok,int x,int lo,int hi,int *v)
{
	if(!ok || x<lo || hi<x)
	{
		return 2;
	}
	*v=x;
	return 1;
}

/* One NAME=VALUE in a known section. Returns 1 if it was understood,
   2 if the name is a known setting but the value isn't readable (dropped:
   the default, or a readable line for it, wins), 0 if the name is unknown. */
static int FlyBySettingsSet(FLYBY_SETTINGS *s,const char *section,const char *name,const char *value)
{
	int i,v;
	if(FlyBySettingsSameName(section,"File"))
	{
		if(FlyBySettingsSameName(name,"Version"))
		{
			if(!FlyBySettingsInt(value,&v))
			{
				return 2;
			}
			s->version=v;
			s->valid=1;
			return 1;
		}
		if(FlyBySettingsSameName(name,"Saved"))
		{
			if(!FlyBySettingsIsStamp(value))
			{
				return 2;
			}
			BiStrCopy(s->saved,sizeof(s->saved),value);
			return 1;
		}
	}
	else if(FlyBySettingsSameName(section,"Options"))
	{
		if(FlyBySettingsSameName(name,"SteadyTiming"))
		{
			return (FlyBySettingsBool(value,&s->steadyTiming) ? 1 : 2);
		}
		if(FlyBySettingsSameName(name,"GlowFlicker"))
		{
			return (FlyBySettingsBool(value,&s->glowFlicker) ? 1 : 2);
		}
		if(FlyBySettingsSameName(name,"WideView"))
		{
			return (FlyBySettingsBool(value,&s->wideView) ? 1 : 2);
		}
	}
	else if(FlyBySettingsSameName(section,"Aircraft"))
	{
		for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
		{
			if(FlyBySettingsSameName(name,FlyByAircraft[i].key))
			{
				return (FlyBySettingsBool(value,&s->aircraft[i]) ? 1 : 2);
			}
		}
	}
	else if(FlyBySettingsSameName(section,"Debug"))
	{
		if(FlyBySettingsSameName(name,"TimingLog"))
		{
			return (FlyBySettingsBool(value,&s->timingLog) ? 1 : 2);
		}
		if(FlyBySettingsSameName(name,"SteppedManeuvers"))
		{
			return (FlyBySettingsBool(value,&s->steppedManeuvers) ? 1 : 2);
		}
		if(FlyBySettingsSameName(name,"Scenes"))
		{
			int n;
			if(FlyBySettingsInt(value,&n) && n>=0 && n<=100)
			{
				s->scenes=n;
				return 1;
			}
			return 2;
		}
		if(FlyBySettingsSameName(name,"TestScene"))
		{
			int n;
			if(FlyBySettingsInt(value,&n) && (n==0 || n==2 || n==3))
			{
				s->testScene=n;
				return 1;
			}
			return 2;
		}
	}
	else if((i=FlyBySettingsTuneSection(section))>=0)
	{
		FLYBY_GLOW_TUNE *t=&s->glowTune[i];
		if(FlyBySettingsSameName(name,"Flicker"))
		{
			return (FlyBySettingsBool(value,&t->flicker) ? 1 : 2);
		}
		if(FlyBySettingsSameName(name,"Blink"))
		{
			int ok=FlyBySettingsInt(value,&v);
			return FlyBySettingsRange(ok,v,1,FLYBY_GLOW_TUNE_MAX_BLINK,&t->blink);
		}
		if(FlyBySettingsSameName(name,"Swing"))
		{
			int ok=FlyBySettingsTenths(value,&v);
			return FlyBySettingsRange(ok,v,0,FLYBY_GLOW_TUNE_MAX_SWING10,&t->swing10);
		}
		if(FlyBySettingsSameName(name,"MinSteps"))
		{
			int ok=FlyBySettingsInt(value,&v);
			return FlyBySettingsRange(ok,v,1,FLYBY_GLOW_TUNE_MAX_STEPS,&t->steps);
		}
		if(FlyBySettingsSameName(name,"GlowColor"))
		{
			int k;
			if(FlyByAircraft[i].glow==FLYBY_GLOW_NONE)
			{
				return 2;   /* no exhaust glow */
			}
			for(k=0; k<FLYBY_SETTINGS_NUM_GLOW_NAMES; k++)
			{
				if(FlyBySettingsSameName(value,FlyBySettingsGlowNames[k].name) ||
				   FlyBySettingsSameName(value,FlyBySettingsGlowNames[k].name2))
				{
					t->color=(FlyBySettingsGlowNames[k].col15==FlyByAircraft[i].glow ? -1 : FlyBySettingsGlowNames[k].col15);
					return 1;
				}
			}
			return 2;
		}
		if(FlyBySettingsSameName(name,"Canopy"))
		{
			if(!FlyBySettingsRgb(value,&v))
			{
				return 2;
			}
			s->canopy[i]=v;
			return 1;
		}
		if(FlyBySettingsSameName(name,"Versions"))
		{
			if(FlyByAircraft[i].model[1]==NULL)
			{
				return 2;   /* one model: nothing to choose */
			}
			if(FlyBySettingsVersions(i,value,&v)!=1)
			{
				return 2;
			}
			s->versions[i]=v;
			return 1;
		}
		if(FlyBySettingsSameName(name,"NoManeuvers"))
		{
			char list[FLYBY_NO_MANEUVERS_LEN];
			if(FlyBySettingsKeyList(value,list,sizeof(list))!=1)
			{
				return 2;
			}
			BiStrCopy(s->noManeuvers[i],sizeof(s->noManeuvers[i]),list);
			return 1;
		}
		if(FlyBySettingsSameName(name,"AddManeuvers"))
		{
			char list[FLYBY_NO_MANEUVERS_LEN];
			if(FlyBySettingsKeyList(value,list,sizeof(list))!=1)
			{
				return 2;
			}
			BiStrCopy(s->addManeuvers[i],sizeof(s->addManeuvers[i]),list);
			return 1;
		}
		/* Smoke and vapor (Bucket 14, smoke.h) */
		if(FlyBySettingsSameName(name,"Smoke"))
		{
			return FlyBySettingsPick(value,FlyBySettingsSmokeLayoutNames,FLYBY_SETTINGS_NAMES(FlyBySettingsSmokeLayoutNames),&s->smokeTune[i].layout);
		}
		if(FlyBySettingsSameName(name,"SmokeFrom"))
		{
			return FlyBySettingsPick(value,FlyBySettingsSmokeFromNames,FLYBY_SETTINGS_NAMES(FlyBySettingsSmokeFromNames),&s->smokeTune[i].from);
		}
		if(FlyBySettingsSameName(name,"SmokeWidth"))
		{
			return FlyBySettingsPick(value,FlyBySettingsSmokeWidthNames,FLYBY_SETTINGS_NAMES(FlyBySettingsSmokeWidthNames),&s->smokeTune[i].width);
		}
		if(FlyBySettingsSameName(name,"SmokeGap"))
		{
			int ok=FlyBySettingsTenths(value,&v);
			return FlyBySettingsRange(ok,v,0,FLYBY_SMOKE_MAX_GAP10,&s->smokeTune[i].gap10);
		}
		if(FlyBySettingsSameName(name,"VaporGap"))
		{
			int ok=FlyBySettingsTenths(value,&v);
			return FlyBySettingsRange(ok,v,0,FLYBY_SMOKE_MAX_GAP10,&s->smokeTune[i].vaporGap10);
		}
	}
	return 0;
}

/* The KEY of a [Maneuver.KEY] section name, or NULL. */
static const char *FlyBySettingsManeuverSection(const char *section)
{
	char head[10];
	if(strlen(section)<10 || section[8]!='.')
	{
		return NULL;
	}
	memcpy(head,section,8);
	head[8]=0;
	return (FlyBySettingsSameName(head,"Maneuver") ? section+9 : NULL);
}

/* The KEY of a [Scene.KEY] section name, or NULL. */
static const char *FlyBySettingsSceneSection(const char *section)
{
	char head[7];
	if(strlen(section)<7 || section[5]!='.')
	{
		return NULL;
	}
	memcpy(head,section,5);
	head[5]=0;
	return (FlyBySettingsSameName(head,"Scene") ? section+6 : NULL);
}

static char *FlyBySettingsTrim(char *str)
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

int FlyBySettingsParse(FLYBY_SETTINGS *s,const char *text,int len)
{
	char line[FLYBY_SETTINGS_LINE_LEN],section[64];   /* a long NoManeuvers= list fits */
	int pos=0;

	FlyBySettingsDefaults(s);
	section[0]=0;

	/* A UTF-8 byte order mark (Notepad may add one). */
	if(len>=3 && (unsigned char)text[0]==0xEF && (unsigned char)text[1]==0xBB && (unsigned char)text[2]==0xBF)
	{
		pos=3;
	}

	while(pos<len)
	{
		int n=0;
		char *p,*eq,*hash,*name,*value;

		while(pos<len && text[pos]!='\n')
		{
			if(n<(int)sizeof(line)-1)
			{
				line[n++]=text[pos];
			}
			pos++;
		}
		pos++;   /* the '\n' */
		line[n]=0;

		p=FlyBySettingsTrim(line);
		if(*p==0 || *p=='#' || *p==';')
		{
			continue;
		}
		if(*p=='[')
		{
			char *close=strchr(p,']');
			if(close!=NULL)
			{
				static const char * const known[]={"File","Options","Aircraft","Debug"};
				int k;
				*close=0;
				BiStrCopy(section,sizeof(section),FlyBySettingsTrim(p+1));
				for(k=0; k<4; k++)   /* [options] is [Options] */
				{
					if(FlyBySettingsSameName(section,known[k]))
					{
						BiStrCopy(section,sizeof(section),known[k]);
					}
				}
				k=FlyBySettingsTuneSection(section);   /* [aircraft.f16] is [Aircraft.F16] */
				if(k>=0)
				{
					snprintf(section,sizeof(section),"Aircraft.%s",FlyByAircraft[k].key);
				}
				if(FlyBySettingsManeuverSection(section)!=NULL)   /* [maneuver.loop] is [Maneuver.LOOP] */
				{
					char key[FLYBY_MANEUVER_KEY_LEN];
					BiStrCopy(key,sizeof(key),FlyBySettingsManeuverSection(section));
					for(k=0; key[k]!=0; k++)
					{
						key[k]=(char)toupper((unsigned char)key[k]);
					}
					snprintf(section,sizeof(section),"Maneuver.%s",key);
				}
				if(FlyBySettingsSceneSection(section)!=NULL)   /* [scene.chase] is [Scene.CHASE] */
				{
					char key[FLYBY_MANEUVER_KEY_LEN];
					BiStrCopy(key,sizeof(key),FlyBySettingsSceneSection(section));
					for(k=0; key[k]!=0; k++)
					{
						key[k]=(char)toupper((unsigned char)key[k]);
					}
					snprintf(section,sizeof(section),"Scene.%s",key);
				}
				continue;
			}
		}

		if(FlyBySettingsManeuverSection(section)!=NULL)
		{
			/* Maneuver lines are kept as written; manlayer.c reads them. */
			const char *key=FlyBySettingsManeuverSection(section);
			size_t need=strlen(key)+strlen(p)+2;
			if((size_t)s->maneuversLen+need<sizeof(s->maneuvers))
			{
				snprintf(s->maneuvers+s->maneuversLen,sizeof(s->maneuvers)-(size_t)s->maneuversLen,"%s\t%s\n",key,p);
				s->maneuversLen+=(int)need;
			}
			s->nKnown++;
			continue;
		}
		if(FlyBySettingsSceneSection(section)!=NULL)
		{
			/* Scene lines are kept as written; scenelayer.c reads them. */
			const char *key=FlyBySettingsSceneSection(section);
			size_t need=strlen(key)+strlen(p)+2;
			if((size_t)s->sceneTextLen+need<sizeof(s->sceneText))
			{
				snprintf(s->sceneText+s->sceneTextLen,sizeof(s->sceneText)-(size_t)s->sceneTextLen,"%s\t%s\n",key,p);
				s->sceneTextLen+=(int)need;
			}
			s->nKnown++;
			continue;
		}

		eq=strchr(p,'=');
		if(eq!=NULL)
		{
			char nameBuf[256],valueBuf[FLYBY_SETTINGS_LINE_LEN];
			*eq=0;
			BiStrCopy(nameBuf,sizeof(nameBuf),p);
			BiStrCopy(valueBuf,sizeof(valueBuf),eq+1);
			*eq='=';
			hash=strchr(valueBuf,'#');   /* a note after the value */
			if(hash!=NULL)
			{
				*hash=0;
			}
			name=FlyBySettingsTrim(nameBuf);
			value=FlyBySettingsTrim(valueBuf);
			switch(FlyBySettingsSet(s,section,name,value))
			{
			case 1:
				s->nKnown++;
				continue;
			case 2:
				s->nUnknown++;   /* known setting, unreadable value: dropped */
				continue;
			default:
				break;
			}
		}
		FlyBySettingsKeep(s,section,p);
	}
	return s->valid;
}

int FlyBySettingsGlowTuned(const FLYBY_SETTINGS *s,int aircraft)
{
	const FLYBY_GLOW_TUNE *t;
	if(aircraft<0 || FLYBY_MAX_AIRCRAFT<=aircraft)
	{
		return 0;
	}
	t=&s->glowTune[aircraft];
	return (t->flicker>=0 || t->blink>=0 || t->swing10>=0 || t->steps>=0 || t->color>=0);
}

void FlyBySettingsSmokeTuneDefaults(FLYBY_SMOKE_TUNE *t)
{
	t->layout=-1;
	t->from=-1;
	t->gap10=-1;
	t->vaporGap10=-1;
	t->width=-1;
}

void FlyBySettingsSmokeTuneResolve(FLYBY_SMOKE_TUNE *t)
{
	if(t->layout<0 || t->layout>FLYBY_SMOKE_LAYOUT_1997)
	{
		t->layout=FLYBY_SMOKE_LAYOUT_ENGINES;
	}
	if(t->from<0 || t->from>FLYBY_SMOKE_FROM_EXHAUST)
	{
		t->from=FLYBY_SMOKE_FROM_TAIL;
	}
	if(t->gap10<0 || t->gap10>FLYBY_SMOKE_MAX_GAP10)
	{
		t->gap10=FLYBY_SMOKE_DEFAULT_GAP10;
	}
	if(t->vaporGap10<0 || t->vaporGap10>FLYBY_SMOKE_MAX_GAP10)
	{
		t->vaporGap10=FLYBY_SMOKE_DEFAULT_VAPOR_GAP10;
	}
	if(t->width<0 || t->width>FLYBY_SMOKE_WIDTH_ENGINES_MAX10)
	{
		t->width=FLYBY_SMOKE_WIDTH_THIN;
	}
}

int FlyBySettingsSmokeTuned(const FLYBY_SETTINGS *s,int aircraft)
{
	const FLYBY_SMOKE_TUNE *t;
	if(aircraft<0 || FLYBY_MAX_AIRCRAFT<=aircraft)
	{
		return 0;
	}
	t=&s->smokeTune[aircraft];
	return (t->layout>=0 || t->from>=0 || t->gap10>=0 || t->vaporGap10>=0 || t->width>=0);
}

int FlyBySettingsAircraftChanged(const FLYBY_SETTINGS *s,int aircraft)
{
	if(aircraft<0 || FLYBY_MAX_AIRCRAFT<=aircraft)
	{
		return 0;
	}
	return (FlyBySettingsGlowTuned(s,aircraft) || s->canopy[aircraft]>=0 || s->versions[aircraft]!=0 ||
	        s->noManeuvers[aircraft][0]!=0 || s->addManeuvers[aircraft][0]!=0 || FlyBySettingsSmokeTuned(s,aircraft));
}

int FlyBySettingsVersionFlies(const FLYBY_SETTINGS *s,int aircraft,int j)
{
	if(aircraft<0 || FLYBY_MAX_AIRCRAFT<=aircraft || j<0 || FLYBY_MODELS_PER_AIRCRAFT<=j)
	{
		return 0;
	}
	return (s->versions[aircraft]==0 || (s->versions[aircraft]&(1<<j))!=0);
}

/* 1 if key is in the comma list. */
static int FlyBySettingsListHas(const char *q,const char *key)
{
	size_t n=strlen(key);
	if(n==0)
	{
		return 0;
	}
	while(*q!=0)
	{
		const char *e=strchr(q,',');
		size_t len=(e!=NULL ? (size_t)(e-q) : strlen(q));
		if(len==n && strncmp(q,key,n)==0)
		{
			return 1;
		}
		q+=len+(e!=NULL ? 1 : 0);
	}
	return 0;
}

static int FlyBySettingsCategoryOff(int aircraft,const char *key)
{
	return (aircraft<FlyByNumAircraft && FlyByCategoryManeuverOff(FlyByAircraft[aircraft].category,key));
}

int FlyBySettingsManeuverOff(const FLYBY_SETTINGS *s,int aircraft,const char *key)
{
	if(aircraft<0 || FLYBY_MAX_AIRCRAFT<=aircraft || key[0]==0)
	{
		return 0;
	}
	if(FlyBySettingsListHas(s->noManeuvers[aircraft],key))
	{
		return 1;
	}
	return (FlyBySettingsCategoryOff(aircraft,key) && !FlyBySettingsListHas(s->addManeuvers[aircraft],key));
}

/* Put key in (on=1) or take it out of (on=0) the comma list. */
static void FlyBySettingsListSet(char *list,size_t listSize,const char *key,int on)
{
	char out[FLYBY_NO_MANEUVERS_LEN];
	const char *q;
	size_t n=strlen(key);
	if(n==0 || (FlyBySettingsListHas(list,key)!=0)==(on!=0))
	{
		return;
	}
	out[0]=0;
	q=list;
	while(*q!=0)   /* copy every key but this one */
	{
		const char *e=strchr(q,',');
		size_t len=(e!=NULL ? (size_t)(e-q) : strlen(q));
		if(!(len==n && strncmp(q,key,n)==0) && strlen(out)+len+2<sizeof(out))
		{
			char one[FLYBY_NO_MANEUVERS_LEN];
			memcpy(one,q,len);   /* len < sizeof(out) == sizeof(one), checked above */
			one[len]=0;
			if(out[0]!=0)
			{
				BiStrAppend(out,sizeof(out),",");
			}
			BiStrAppend(out,sizeof(out),one);
		}
		q+=len+(e!=NULL ? 1 : 0);
	}
	if(on!=0 && strlen(out)+n+2<sizeof(out))
	{
		if(out[0]!=0)
		{
			BiStrAppend(out,sizeof(out),",");
		}
		BiStrAppend(out,sizeof(out),key);
	}
	BiStrCopy(list,listSize,out);
}

void FlyBySettingsSetManeuverOff(FLYBY_SETTINGS *s,int aircraft,const char *key,int off)
{
	int def;
	if(aircraft<0 || FLYBY_MAX_AIRCRAFT<=aircraft || key[0]==0)
	{
		return;
	}
	def=FlyBySettingsCategoryOff(aircraft,key);   /* left out unless ticked */
	if(off!=0)
	{
		FlyBySettingsListSet(s->addManeuvers[aircraft],sizeof(s->addManeuvers[aircraft]),key,0);
		FlyBySettingsListSet(s->noManeuvers[aircraft],sizeof(s->noManeuvers[aircraft]),key,!def);
	}
	else
	{
		FlyBySettingsListSet(s->noManeuvers[aircraft],sizeof(s->noManeuvers[aircraft]),key,0);
		FlyBySettingsListSet(s->addManeuvers[aircraft],sizeof(s->addManeuvers[aircraft]),key,def);
	}
}

int FlyBySettingsCompareSaved(const FLYBY_SETTINGS *a,const FLYBY_SETTINGS *b)
{
	return strcmp(a->saved,b->saved);
}

/* ---- writing ---- */

typedef struct
{
	char *buf;
	int size,len,overflow;
} FLYBY_SETTINGS_OUT;

static void FlyBySettingsPut(FLYBY_SETTINGS_OUT *o,const char *str)
{
	size_t n=strlen(str);
	if(o->overflow!=0 || (size_t)o->len+n+1>(size_t)o->size)
	{
		o->overflow=1;
		return;
	}
	memcpy(o->buf+o->len,str,n+1);
	o->len+=(int)n;
}

static void FlyBySettingsPutLine(FLYBY_SETTINGS_OUT *o,const char *str)
{
	FlyBySettingsPut(o,str);
	FlyBySettingsPut(o,"\r\n");
}

static void FlyBySettingsPutValue(FLYBY_SETTINGS_OUT *o,const char *name,int value,const char *note)
{
	char line[256];
	int pad=14-(int)strlen(name);
	if(pad<1)
	{
		pad=1;
	}
	if(note!=NULL && note[0]!=0)
	{
		snprintf(line,sizeof(line),"%s=%d%*s# %s",name,value,pad,"",note);
	}
	else
	{
		snprintf(line,sizeof(line),"%s=%d",name,value);
	}
	FlyBySettingsPutLine(o,line);
}

/* The unknown lines kept from the section (exact name match). */
static void FlyBySettingsPutExtra(FLYBY_SETTINGS_OUT *o,const FLYBY_SETTINGS *s,const char *section)
{
	const char *p=s->extra;
	while(*p!=0)
	{
		const char *tab=strchr(p,'\t'),*end=strchr(p,'\n');
		if(tab==NULL || end==NULL || tab>end)
		{
			break;
		}
		if((size_t)(tab-p)==strlen(section) && strncmp(p,section,(size_t)(tab-p))==0)
		{
			char line[FLYBY_SETTINGS_LINE_LEN];
			size_t n=(size_t)(end-tab-1);
			if(n>=sizeof(line))
			{
				n=sizeof(line)-1;
			}
			memcpy(line,tab+1,n);
			line[n]=0;
			FlyBySettingsPutLine(o,line);
		}
		p=end+1;
	}
}

/* 1 if lines were kept from the section (exact name match). */
static int FlyBySettingsHasExtra(const FLYBY_SETTINGS *s,const char *section)
{
	const char *p=s->extra;
	size_t n=strlen(section);
	while(*p!=0)
	{
		const char *end=strchr(p,'\n');
		if(end==NULL)
		{
			break;
		}
		if(strncmp(p,section,n)==0 && p[n]=='\t')
		{
			return 1;
		}
		p=end+1;
	}
	return 0;
}

static int FlyBySettingsKnownSection(const char *section,size_t n)
{
	static const char * const known[]={"","File","Options","Aircraft","Debug"};
	char name[64];
	int i;
	for(i=0; i<5; i++)
	{
		if(strlen(known[i])==n && strncmp(known[i],section,n)==0)
		{
			return 1;
		}
	}
	if(n<sizeof(name))   /* [Aircraft.KEY] of a known aircraft (stored as Aircraft.<table key>) */
	{
		memcpy(name,section,n);
		name[n]=0;
		i=FlyBySettingsTuneSection(name);
		if(i>=0 && strcmp(name+9,FlyByAircraft[i].key)==0 && strncmp(name,"Aircraft.",9)==0)
		{
			return 1;
		}
	}
	return 0;
}

/* Sections kept as "KEY<tab>line<newline>" ([Maneuver.KEY], [Scene.KEY]):
   each section once, in the order first seen, its lines as they were. */
static void FlyBySettingsPutKeyed(FLYBY_SETTINGS_OUT *o,const char *text,const char *head)
{
	char line[FLYBY_SETTINGS_LINE_LEN];
	const char *p=text;
	while(*p!=0)
	{
		const char *tab=strchr(p,'\t'),*end=strchr(p,'\n'),*q;
		int seen=0;
		if(tab==NULL || end==NULL || tab>end)
		{
			break;
		}
		for(q=text; q<p; q=strchr(q,'\n')+1)
		{
			if(strncmp(q,p,(size_t)(tab-p)+1)==0)
			{
				seen=1;
				break;
			}
		}
		if(seen==0)
		{
			const char *r;
			snprintf(line,sizeof(line),"[%s.%.*s]",head,(int)(tab-p),p);
			FlyBySettingsPutLine(o,line);
			for(r=p; *r!=0; r=strchr(r,'\n')+1)
			{
				const char *t2=strchr(r,'\t'),*e2=strchr(r,'\n');
				if(t2==NULL || e2==NULL)
				{
					break;
				}
				if(t2-r==tab-p && strncmp(r,p,(size_t)(tab-p))==0)
				{
					snprintf(line,sizeof(line),"%.*s",(int)(e2-t2-1),t2+1);
					FlyBySettingsPutLine(o,line);
				}
			}
			FlyBySettingsPutLine(o,"");
		}
		p=end+1;
	}
}

int FlyBySettingsFormat(const FLYBY_SETTINGS *s,char *buf,int bufSize)
{
	FLYBY_SETTINGS_OUT o;
	char line[FLYBY_SETTINGS_LINE_LEN];
	int i;
	const char *p;

	o.buf=buf;
	o.size=bufSize;
	o.len=0;
	o.overflow=0;
	if(bufSize>0)
	{
		buf[0]=0;
	}

	FlyBySettingsPutLine(&o,"# FLYBY2 screensaver settings");
	FlyBySettingsPutLine(&o,"# Written by the screensaver's Settings button. You can also edit it in Notepad:");
	FlyBySettingsPutLine(&o,"# one setting per line, NAME=VALUE (1 = on, 0 = off). Lines starting with # are notes.");
	FlyBySettingsPutLine(&o,"# Anything missing uses its default; anything this version doesn't know is kept.");
	FlyBySettingsPutExtra(&o,s,"");
	FlyBySettingsPutLine(&o,"");

	FlyBySettingsPutLine(&o,"[File]");
	snprintf(line,sizeof(line),"Version=%d",FLYBY_SETTINGS_VERSION);
	FlyBySettingsPutLine(&o,line);
	if(s->saved[0]!=0)
	{
		snprintf(line,sizeof(line),"Saved=%s",s->saved);
		FlyBySettingsPutLine(&o,line);
	}
	FlyBySettingsPutExtra(&o,s,"File");
	FlyBySettingsPutLine(&o,"");

	FlyBySettingsPutLine(&o,"[Options]");
	FlyBySettingsPutValue(&o,"SteadyTiming",s->steadyTiming!=0,"Steady frame timing (0 = the original 1997 timing)");
	FlyBySettingsPutValue(&o,"GlowFlicker",s->glowFlicker!=0,"Exhaust glow flicker (0 = the original 1997 glow)");
	FlyBySettingsPutValue(&o,"WideView",s->wideView!=0,"Wide screens keep the 4:3 view, more at the sides (0 = the original 1997 lens)");
	FlyBySettingsPutExtra(&o,s,"Options");
	FlyBySettingsPutLine(&o,"");

	FlyBySettingsPutLine(&o,"[Aircraft]");
	FlyBySettingsPutLine(&o,"# 1 = flies, 0 = left out");
	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		FlyBySettingsPutValue(&o,FlyByAircraft[i].key,s->aircraft[i]!=0,FlyByAircraft[i].name);
	}
	FlyBySettingsPutExtra(&o,s,"Aircraft");
	FlyBySettingsPutLine(&o,"");

	/* One aircraft's own glow flicker (Configure aircraft); only the
	   values changed from the defaults are written. */
	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		char section[64];
		const FLYBY_GLOW_TUNE *t=&s->glowTune[i];
		snprintf(section,sizeof(section),"Aircraft.%s",FlyByAircraft[i].key);
		if(!FlyBySettingsAircraftChanged(s,i) && !FlyBySettingsHasExtra(s,section))
		{
			continue;
		}
		snprintf(line,sizeof(line),"[%s]",section);
		FlyBySettingsPutLine(&o,line);
		snprintf(line,sizeof(line),"# %s (Configure aircraft); a missing line uses the default",FlyByAircraft[i].name);
		FlyBySettingsPutLine(&o,line);
		if(s->versions[i]!=0 && FlyByAircraft[i].model[1]!=NULL)
		{
			char value[16],note[160];
			int j;
			value[0]=0;
			note[0]=0;
			for(j=0; j<FLYBY_MODELS_PER_AIRCRAFT; j++)
			{
				char one[64];
				if((s->versions[i]&(1<<j))!=0)
				{
					snprintf(one,sizeof(one),"%s%d",(value[0]!=0 ? "," : ""),j+1);
					BiStrAppend(value,sizeof(value),one);
				}
				snprintf(one,sizeof(one),"%s%d = %s",(j>0 ? ", " : ""),j+1,
				         (FlyByAircraft[i].version[j]!=NULL ? FlyByAircraft[i].version[j] : "model"));
				BiStrAppend(note,sizeof(note),one);
			}
			snprintf(line,sizeof(line),"Versions=%s%*s# which versions fly: %s",value,(int)(strlen(value)<6 ? 7-strlen(value) : 1),"",note);
			FlyBySettingsPutLine(&o,line);
		}
		if(s->noManeuvers[i][0]!=0)
		{
			snprintf(line,sizeof(line),"NoManeuvers=%s   # maneuvers it never flies (keys from maneuver_table.h)",s->noManeuvers[i]);
			FlyBySettingsPutLine(&o,line);
		}
		if(s->addManeuvers[i][0]!=0)
		{
			snprintf(line,sizeof(line),"AddManeuvers=%s   # flies these too, though its category leaves them out",s->addManeuvers[i]);
			FlyBySettingsPutLine(&o,line);
		}
		if(s->canopy[i]>=0)
		{
			int c=s->canopy[i];
			snprintf(line,sizeof(line),"Canopy=%d,%d,%d   # canopy color, red,green,blue (0-255)",
			         ((c>>5)&31)*255/31,((c>>10)&31)*255/31,(c&31)*255/31);
			FlyBySettingsPutLine(&o,line);
		}
		if(t->color>=0 && FlyBySettingsGlowColorName(t->color)!=NULL)
		{
			snprintf(line,sizeof(line),"GlowColor=%s   # Red, Orange, Light orange, Deep orange or Salmon",FlyBySettingsGlowColorName(t->color));
			FlyBySettingsPutLine(&o,line);
		}
		if(t->flicker>=0)
		{
			FlyBySettingsPutValue(&o,"Flicker",t->flicker!=0,"1 = flickers, 0 = steady glow");
		}
		if(t->blink>=0)
		{
			FlyBySettingsPutValue(&o,"Blink",t->blink,"frames on, then the same off (1-6)");
		}
		if(t->swing10>=0)
		{
			char value[16];
			snprintf(value,sizeof(value),"%d.%d",t->swing10/10,t->swing10%10);
			snprintf(line,sizeof(line),"Swing=%s%*s# how much hotter the flicker gets (0-15)",value,(int)(strlen(value)<9 ? 10-strlen(value) : 1),"");
			FlyBySettingsPutLine(&o,line);
		}
		if(t->steps>=0)
		{
			FlyBySettingsPutValue(&o,"MinSteps",t->steps,"at least this many color steps hotter (1-8)");
		}
		{
			/* Smoke and vapor (Bucket 14) */
			const FLYBY_SMOKE_TUNE *k=&s->smokeTune[i];
			char value[16];
			if(0<=k->layout && k->layout<FLYBY_SETTINGS_NAMES(FlyBySettingsSmokeLayoutNames))
			{
				snprintf(line,sizeof(line),"Smoke=%s   # ribbons: Engines (one per engine), Groups (one per engine group), One, or 1997",FlyBySettingsSmokeLayoutNames[k->layout]);
				FlyBySettingsPutLine(&o,line);
			}
			if(0<=k->from && k->from<FLYBY_SETTINGS_NAMES(FlyBySettingsSmokeFromNames))
			{
				snprintf(line,sizeof(line),"SmokeFrom=%s   # SmokeGap is measured from the Tail end or the Exhaust",FlyBySettingsSmokeFromNames[k->from]);
				FlyBySettingsPutLine(&o,line);
			}
			if(k->gap10>=0)
			{
				snprintf(value,sizeof(value),"%d.%d",k->gap10/10,k->gap10%10);
				snprintf(line,sizeof(line),"SmokeGap=%s   # meters behind it where the smoke begins (0-50)",value);
				FlyBySettingsPutLine(&o,line);
			}
			if(k->vaporGap10>=0)
			{
				snprintf(value,sizeof(value),"%d.%d",k->vaporGap10/10,k->vaporGap10%10);
				snprintf(line,sizeof(line),"VaporGap=%s   # meters behind the wingtips where the vapor begins (0-50)",value);
				FlyBySettingsPutLine(&o,line);
			}
			if(0<=k->width && k->width<FLYBY_SETTINGS_NAMES(FlyBySettingsSmokeWidthNames))
			{
				snprintf(line,sizeof(line),"SmokeWidth=%s   # Thin, Engines (as wide as the exhaust, then 10 m wider) or EnginesMax10",FlyBySettingsSmokeWidthNames[k->width]);
				FlyBySettingsPutLine(&o,line);
			}
		}
		FlyBySettingsPutExtra(&o,s,section);
		FlyBySettingsPutLine(&o,"");
	}

	/* Maneuvers (12f) and scenes (10c): sections in the order first seen. */
	FlyBySettingsPutKeyed(&o,s->maneuvers,"Maneuver");
	FlyBySettingsPutKeyed(&o,s->sceneText,"Scene");

	FlyBySettingsPutLine(&o,"[Debug]");
	FlyBySettingsPutValue(&o,"TimingLog",s->timingLog!=0,"1 = record startup times in %LOCALAPPDATA%\\FLYBY2\\timing.txt");
	FlyBySettingsPutValue(&o,"SteppedManeuvers",s->steppedManeuvers!=0,"1 = new maneuvers use the old stepped motion instead of the flight model");
	FlyBySettingsPutValue(&o,"TestScene",s->testScene,"2 or 3 = every pass flies that many of the aircraft in trail (scene test)");
	FlyBySettingsPutValue(&o,"Scenes",s->scenes,"1-100 = that percent of the passes fly a scene, for testing (0 = one pass in five while a scene is shown)");
	FlyBySettingsPutExtra(&o,s,"Debug");

	/* Sections this version doesn't know, in the order first seen. */
	p=s->extra;
	while(*p!=0)
	{
		const char *tab=strchr(p,'\t'),*end=strchr(p,'\n'),*q;
		int seen=0;
		if(tab==NULL || end==NULL || tab>end)
		{
			break;
		}
		for(q=s->extra; q<p; q=strchr(q,'\n')+1)
		{
			if(strncmp(q,p,(size_t)(tab-p)+1)==0)
			{
				seen=1;
				break;
			}
		}
		if(seen==0 && FlyBySettingsKnownSection(p,(size_t)(tab-p))==0)
		{
			char section[64];
			size_t n=(size_t)(tab-p);
			if(n>=sizeof(section))
			{
				n=sizeof(section)-1;
			}
			memcpy(section,p,n);
			section[n]=0;
			FlyBySettingsPutLine(&o,"");
			snprintf(line,sizeof(line),"[%s]",section);
			FlyBySettingsPutLine(&o,line);
			FlyBySettingsPutExtra(&o,s,section);
		}
		p=end+1;
	}

	return (o.overflow!=0 ? -1 : o.len);
}
