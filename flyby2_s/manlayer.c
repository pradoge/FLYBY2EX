/* Maneuvers in two layers. See manlayer.h. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <impulse.h>
#include <bistr.h>

#include "maneuver.h"
#include "settings.h"
#include "mantable.h"
#include "manlayer.h"

/* An aircraft's list of maneuver keys in the settings (settings.h) must hold
   every maneuver's key, and the two key lengths must be the same. If the
   build stops on one of the next two lines (Visual C++: error C2118,
   "negative subscript"), raise FLYBY_NO_MANEUVERS_LEN, or bring
   FLYBY_MANEUVER_KEY_LEN and MT_KEY_LEN in step. */
typedef char FlyByManeuverKeysFit[FLYBY_NO_MANEUVERS_LEN>MT_MAX_MANEUVER*MT_KEY_LEN ? 1 : -1];
typedef char FlyByManeuverKeyLenSame[FLYBY_MANEUVER_KEY_LEN==MT_KEY_LEN ? 1 : -1];

const FLYBY_MANEUVER *FlyByManeuverShipped(const char *key)
{
	int i;
	for(i=0; i<FlyByNumManeuver; i++)
	{
		if(strcmp(FlyByManeuver[i].key,key)==0)
		{
			return &FlyByManeuver[i];
		}
	}
	return NULL;
}

static int FlyByManSameName(const char *a,const char *b)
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

static char *FlyByManTrim(char *str)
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

/* One line of a section: name and value (note after # removed).
   Returns 0 if the line has no '='. */
static int FlyByManSplit(const char *line,char *name,size_t nameSize,char *value,size_t valueSize)
{
	const char *eq=strchr(line,'=');
	char *hash;
	char buf[2048];
	if(eq==NULL)
	{
		return 0;
	}
	snprintf(buf,sizeof(buf),"%.*s",(int)(eq-line),line);
	BiStrCopy(name,nameSize,FlyByManTrim(buf));
	BiStrCopy(buf,sizeof(buf),eq+1);
	hash=strchr(buf,'#');
	if(hash!=NULL && !FlyByManSameName(name,"Name"))   /* a name may contain # */
	{
		*hash=0;
	}
	BiStrCopy(value,valueSize,FlyByManTrim(buf));
	return 1;
}

static int FlyByManKeyOk(const char *key)
{
	size_t n=strlen(key),i;
	if(n==0 || n>=MT_KEY_LEN)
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
	return !('0'<=key[0] && key[0]<='9');
}

/* Apply one section (all lines of key) to man. Returns 1 if every known
   line was readable, else 0 with why. */
/* fixed: a 1997 maneuver; only Show= applies, other known lines are counted
   in *ignored and left alone. *applied: some line changed man. */
static int FlyByManApply(MTMAN *man,const char *text,const char *key,size_t keyLen,int fixed,int *anySteps,int *applied,int *ignored,char *why,size_t whySize)
{
	const char *p=text;
	int nStep=0;
	*applied=0;
	FLYBY_STEP step[MT_MAX_STEP];
	*anySteps=0;
	while(*p!=0)
	{
		const char *tab=strchr(p,'\t'),*end=strchr(p,'\n');
		if(tab==NULL || end==NULL || tab>end)
		{
			break;
		}
		if((size_t)(tab-p)==keyLen && strncmp(p,key,keyLen)==0)
		{
			char line[2048],name[64],value[2048];
			snprintf(line,sizeof(line),"%.*s",(int)(end-tab-1),tab+1);
			if(FlyByManSplit(line,name,sizeof(name),value,sizeof(value)))
			{
				if(fixed && (FlyByManSameName(name,"Name") || FlyByManSameName(name,"Start") || FlyByManSameName(name,"Step")))
				{
					(*ignored)++;
				}
				else if(FlyByManSameName(name,"Name"))
				{
					if(value[0]==0)
					{
						snprintf(why,whySize,"empty Name=");
						return 0;
					}
					MtSetName(man,value);
					*applied=1;
				}
				else if(FlyByManSameName(name,"Start"))
				{
					char *e;
					double h=strtod(value,&e);
					if(e==value || *e!=0 || !(h>=FLYBY_MIN_START_HEIGHT && h<=FLYBY_MAX_START_HEIGHT))
					{
						snprintf(why,whySize,"Start= must be %.0f to %.0f m",(double)FLYBY_MIN_START_HEIGHT,(double)FLYBY_MAX_START_HEIGHT);
						return 0;
					}
					man->startHeight=(real)h;
					*applied=1;
				}
				else if(FlyByManSameName(name,"Show"))
				{
					if(strcmp(value,"1")==0 || FlyByManSameName(value,"yes") || FlyByManSameName(value,"on") || FlyByManSameName(value,"true"))
					{
						man->show=1;
					}
					else if(strcmp(value,"0")==0 || FlyByManSameName(value,"no") || FlyByManSameName(value,"off") || FlyByManSameName(value,"false"))
					{
						man->show=0;
					}
					else
					{
						snprintf(why,whySize,"Show= must be 1 or 0");
						return 0;
					}
					*applied=1;
				}
				else if(FlyByManSameName(name,"Step"))
				{
					char err[96];
					if(nStep>=MT_MAX_STEP)
					{
						snprintf(why,whySize,"more than %d steps",MT_MAX_STEP);
						return 0;
					}
					if(MtParseStepText(value,&step[nStep],err,sizeof(err))!=BI_OK)
					{
						snprintf(why,whySize,"Step=%.40s: %.40s",value,err);
						return 0;
					}
					nStep++;
					*anySteps=1;
					*applied=1;
				}
			}
		}
		p=end+1;
	}
	if(*anySteps)
	{
		int i;
		man->nStep=nStep;
		for(i=0; i<nStep; i++)
		{
			man->step[i]=step[i];
		}
	}
	return 1;
}

static int FlyByManIndex(const MTLIST *lst,const char *key)
{
	int i;
	for(i=0; i<lst->n; i++)
	{
		if(strcmp(lst->man[i].key,key)==0)
		{
			return i;
		}
	}
	return -1;
}

void FlyByManeuverLayerRead(MTLIST *lst,const FLYBY_SETTINGS *s,FLYBY_MANLAYER_INFO *info)
{
	const char *p;
	int i;
	MtFromCompiled(lst);
	if(info!=NULL)
	{
		memset(info,0,sizeof(*info));
		for(i=0; i<lst->n; i++)
		{
			info->shipped[i]=1;
		}
	}

	/* Each section once, in the order first seen. */
	for(p=s->maneuvers; *p!=0; )
	{
		const char *tab=strchr(p,'\t'),*end=strchr(p,'\n'),*q;
		int seen=0;
		if(tab==NULL || end==NULL || tab>end)
		{
			break;
		}
		for(q=s->maneuvers; q<p; q=strchr(q,'\n')+1)
		{
			if(strncmp(q,p,(size_t)(tab-p)+1)==0)
			{
				seen=1;
				break;
			}
		}
		if(seen==0)
		{
			char key[MT_KEY_LEN+8],why[96];
			int idx,anySteps,ok,applied=0,ignored=0;
			MTMAN man;
			snprintf(key,sizeof(key),"%.*s",(int)(tab-p),p);
			why[0]=0;
			idx=FlyByManIndex(lst,key);
			if(!FlyByManKeyOk(key))
			{
				ok=0;
				snprintf(why,sizeof(why),"not a usable KEY");
			}
			else
			{
				if(idx>=0)
				{
					man=lst->man[idx];
				}
				else
				{
					memset(&man,0,sizeof(man));
					BiStrCopy(man.key,sizeof(man.key),key);
					MtSetName(&man,key);
					man.startHeight=FLYBY_DEFAULT_START_HEIGHT;
					man.show=1;
				}
				ok=FlyByManApply(&man,s->maneuvers,key,strlen(key),(idx>=0 && MtOriginal(key)!=NULL),
				                 &anySteps,&applied,&ignored,why,sizeof(why));
				if(ok && idx<0 && !anySteps)
				{
					ok=0;
					snprintf(why,sizeof(why),"a maneuver of your own needs Step= lines");
				}
				if(ok && idx<0 && lst->n>=MT_MAX_MANEUVER)
				{
					ok=0;
					snprintf(why,sizeof(why),"more than %d maneuvers",MT_MAX_MANEUVER);
				}
			}
			if(ok)
			{
				if(idx>=0)
				{
					lst->man[idx]=man;
					if(info!=NULL && applied)
					{
						info->changed[idx]=1;
					}
				}
				else
				{
					lst->man[lst->n++]=man;
				}
				if(info!=NULL)
				{
					info->fixedLines+=ignored;
				}
			}
			else if(info!=NULL && info->nBad<FLYBY_MANLAYER_MAX_BAD)
			{
				BiStrCopy(info->badKey[info->nBad],sizeof(info->badKey[0]),key);
				BiStrCopy(info->badWhy[info->nBad],sizeof(info->badWhy[0]),why);
				info->nBad++;
			}
		}
		p=end+1;
	}
}

/* ---- writing ---- */

typedef struct
{
	char *buf;
	size_t size,len;
	int overflow;
} FLYBY_MANOUT;

static void FlyByManPut(FLYBY_MANOUT *o,const char *key,const char *line)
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

/* 1 if out already has a line of key. */
static int FlyByManHasKey(const char *out,const char *key)
{
	const char *p=out;
	size_t n=strlen(key);
	while(*p!=0)
	{
		const char *end=strchr(p,'\n');
		if(strncmp(p,key,n)==0 && p[n]=='\t')
		{
			return 1;
		}
		if(end==NULL)
		{
			break;
		}
		p=end+1;
	}
	return 0;
}

/* Copy the lines of key from old that this version doesn't read (all lines
   if all!=0). */
static void FlyByManKeepLines(FLYBY_MANOUT *o,const char *old,const char *key,int all)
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
			char line[2048],name[64],value[2048];
			int known=0;
			snprintf(line,sizeof(line),"%.*s",(int)(end-tab-1),tab+1);
			if(!all && FlyByManSplit(line,name,sizeof(name),value,sizeof(value)))
			{
				if(MtOriginal(key)!=NULL)
				{
					known=FlyByManSameName(name,"Show");   /* 1997: the rest is kept as it is */
				}
				else
				{
					known=(FlyByManSameName(name,"Name") || FlyByManSameName(name,"Start") ||
					       FlyByManSameName(name,"Show") || FlyByManSameName(name,"Step"));
				}
			}
			if(all || !known)
			{
				FlyByManPut(o,key,line);
			}
		}
		p=end+1;
	}
}

static int FlyByManStepsDiffer(const MTMAN *m,const FLYBY_MANEUVER *c)
{
	int j;
	if(m->nStep!=c->nStep)
	{
		return 1;
	}
	for(j=0; j<m->nStep; j++)
	{
		if(MtSameStep(&m->step[j],&c->step[j])!=BI_TRUE)
		{
			return 1;
		}
	}
	return 0;
}

static void FlyByManPutSteps(FLYBY_MANOUT *o,const MTMAN *m)
{
	int j;
	for(j=0; j<m->nStep; j++)
	{
		char call[64],txt[96],line[200];
		MtStepMacro(call,sizeof(call),&m->step[j]);
		MtStepText(txt,sizeof(txt),&m->step[j]);
		snprintf(line,sizeof(line),"Step=%s%*s# %s",call,(int)(strlen(call)<20 ? 20-strlen(call) : 1),"",txt);
		FlyByManPut(o,m->key,line);
	}
}

int FlyByManeuverLayerWrite(FLYBY_SETTINGS *s,const MTLIST *lst)
{
	static char out[FLYBY_SETTINGS_MAX_EXTRA];
	FLYBY_MANLAYER_INFO info;
	FLYBY_MANOUT o;
	static MTLIST check;   /* big: not on the stack */
	int i,k;

	o.buf=out;
	o.size=sizeof(out);
	o.len=0;
	o.overflow=0;
	out[0]=0;

	for(i=0; i<lst->n; i++)
	{
		const MTMAN *m=&lst->man[i];
		const FLYBY_MANEUVER *c=FlyByManeuverShipped(m->key);
		char line[200];
		if(c!=NULL)
		{
			int fixed=(MtOriginal(m->key)!=NULL);   /* 1997: only Show */
			int name=(!fixed && strcmp(m->name,c->name)!=0),start=(!fixed && m->startHeight!=c->startHeight);
			int show=((m->show!=0)!=(c->show!=0)),steps=(!fixed && FlyByManStepsDiffer(m,c));
			if(name)
			{
				snprintf(line,sizeof(line),"Name=%s",m->name);
				FlyByManPut(&o,m->key,line);
			}
			if(start)
			{
				snprintf(line,sizeof(line),"Start=%.10g",(double)m->startHeight);
				FlyByManPut(&o,m->key,line);
			}
			if(show)
			{
				FlyByManPut(&o,m->key,(m->show ? "Show=1" : "Show=0   # hidden: kept, never flown"));
			}
			if(steps)
			{
				FlyByManPutSteps(&o,m);
			}
		}
		else
		{
			snprintf(line,sizeof(line),"Name=%s",m->name);
			FlyByManPut(&o,m->key,line);
			if(m->startHeight!=FLYBY_DEFAULT_START_HEIGHT)
			{
				snprintf(line,sizeof(line),"Start=%.10g",(double)m->startHeight);
				FlyByManPut(&o,m->key,line);
			}
			if(!m->show)
			{
				FlyByManPut(&o,m->key,"Show=0   # hidden: kept, never flown");
			}
			FlyByManPutSteps(&o,m);
		}
		FlyByManKeepLines(&o,s->maneuvers,m->key,0);   /* lines a newer version wrote */
	}

	/* Sections that couldn't be read, kept as they were (unless the
	   maneuver was written above). */
	FlyByManeuverLayerRead(&check,s,&info);
	for(k=0; k<info.nBad; k++)
	{
		if(!FlyByManHasKey(out,info.badKey[k]))
		{
			FlyByManKeepLines(&o,s->maneuvers,info.badKey[k],1);
		}
	}

	if(o.overflow)
	{
		return BI_ERR;
	}
	memcpy(s->maneuvers,out,o.len+1);
	s->maneuversLen=(int)o.len;
	return BI_OK;
}
