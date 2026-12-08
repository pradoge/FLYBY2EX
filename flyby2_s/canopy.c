/* Canopy color per aircraft. See canopy.h. */

#include <string.h>

#include <impulse.h>

#include "lineup.h"
#include "canopy.h"

#define ANYWHERE ((real)-100000.0)

/* Survey 2026-11-26 (b12/canopy: survey.py, render.sh, crops.png). Both
   models of a two-model aircraft use the same canopy color. */
static const FLYBY_CANOPY FlyByCanopyTable[]=
{
	{"A6",      31,    ANYWHERE},
	{"A10",     31,    ANYWHERE},
	{"AV8B",    31,    ANYWHERE},
	{"B1B",     7339,  ANYWHERE},
	{"B2",      31,    ANYWHERE},
	{"ANGELS",  16927, ANYWHERE},   /* light blue; the paint is pure blue 31 */
	{"EA6B",    31,    (real)0.0},  /* six faces of 31 on the fin tip */
	{"F14",     20,    ANYWHERE},
	{"F15",     31,    ANYWHERE},
	{"F16",     31,    ANYWHERE},
	{"F18",     20,    ANYWHERE},
	{"F22",     31,    ANYWHERE},
	{"F86BLUE", 16,    ANYWHERE},   /* the paint is pure blue 31 */
	{"F104",    22,    ANYWHERE},
	{"F105G",   31,    ANYWHERE},
	{"F111",    7339,  ANYWHERE},
	{"F117A",   31,    ANYWHERE},
	{"F11F",    7339,  ANYWHERE},
	{"F4E",     31,    ANYWHERE},
	{"F5",      31,    ANYWHERE},
	{"MRG2000", 31,    ANYWHERE},
	{"MIG21",   31,    ANYWHERE},
	{"MIG23",   20,    ANYWHERE},
	{"MIG29",   31,    (real)0.0},  /* two faces of 31 under the tail */
	{"MIG31",   7339,  ANYWHERE},
	{"F1",      31,    ANYWHERE},
	{"RA5C",    7339,  ANYWHERE},
	{"S3",      31,    ANYWHERE},
	{"SR71",    11477, ANYWHERE},
	{"VIGGEN",  31,    ANYWHERE},
	{"SU24",    18,    ANYWHERE},
	{"SU25",    23,    ANYWHERE},
	{"SU27",    8208,  ANYWHERE},
	{"T2BLUE",  31,    ANYWHERE},
	{"T4BLUE",  11679, ANYWHERE},
	{"T400",    31,    ANYWHERE},
	{"THUNDER", 31,    ANYWHERE},
	{"TU160",   20,    ANYWHERE},
	{"XB70",    7339,  ANYWHERE},
	{"YF23",    31,    ANYWHERE},
};

const FLYBY_CANOPY *FlyByCanopyOf(int aircraft)
{
	int i;
	if(aircraft<0 || FlyByNumAircraft<=aircraft)
	{
		return NULL;
	}
	for(i=0; i<(int)(sizeof(FlyByCanopyTable)/sizeof(FlyByCanopyTable[0])); i++)
	{
		if(strcmp(FlyByCanopyTable[i].key,FlyByAircraft[aircraft].key)==0)
		{
			return &FlyByCanopyTable[i];
		}
	}
	return NULL;
}

/* Same conversion as the SRF loader (imodel.c). */
static void FlyByCanopyColor(BICOLOR *col,int col15)
{
	col->g=(unsigned)(((col15>>10)&31)*255/31);
	col->r=(unsigned)(((col15>> 5)&31)*255/31);
	col->b=(unsigned)(((col15    )&31)*255/31);
}

int FlyByCanopyPaint(BISRF *srf,int aircraft,int col15)
{
	const FLYBY_CANOPY *c=FlyByCanopyOf(aircraft);
	BICOLOR from,to;
	int i,j,n=0;
	if(c==NULL || srf==NULL || col15<0)
	{
		return 0;
	}
	FlyByCanopyColor(&from,c->col15);
	FlyByCanopyColor(&to,col15);
	for(i=0; i<srf->np && n<FLYBY_CANOPY_MAX_FACES; i++)
	{
		BISRFPOLYGON *p=&srf->p[i];
		if(p->col.r==from.r && p->col.g==from.g && p->col.b==from.b && p->nVt>0)
		{
			real z=0;
			for(j=0; j<p->nVt; j++)   /* average of the corners, as in the survey */
			{
				z+=srf->v[p->vt[j]].p.z;
			}
			if(z/(real)p->nVt>c->zMin)
			{
				p->col=to;
				if(p->glowOn==0)
				{
					p->glowCol=to;   /* glowCol mirrors col on faces that never glow */
				}
				n++;
			}
		}
	}
	return n;
}
