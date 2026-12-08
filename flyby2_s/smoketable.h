#ifndef FLYBY_SMOKETABLE_H_IS_INCLUDED
#define FLYBY_SMOKETABLE_H_IS_INCLUDED
/* The smoke table (Bucket 14a, side-smoke.md): where the smoke and the
   vapor of every model come from. One entry per model version of the
   lineup (lineup.c), found by the aircraft's key and the version.

   smoketable.c is written by a script (b12/sm14/smoketable.py) from the
   models in data.c: the exhaust from the model's own nozzle faces (its
   glow faces, or dark nozzle faces found by color), YS Flight's smoke
   generator where the model has none, the engines one by one where the
   model has a nozzle face or a cluster of faces per engine, the wingtips,
   the tail end, and for every ribbon the place behind which a trail that
   begins there no longer touches the model. Rerun it whenever a model
   changes or an aircraft is added (handbuild-playbook.md).

   Model coordinates in meters: x right, y up, z forward (nose +z). */

#define FLYBY_SMOKE_MAX_RIBBONS 8    /* most ribbons an aircraft draws (a B-52 would have 8 engines) */

/* One ribbon: where its exhaust is and how far back it must begin. */
typedef struct
{
	float x;          /* across the aircraft (0 = on the centerline) */
	float z;          /* the exhaust plane (rearmost point of its nozzles) */
	float w;          /* how wide its exhaust is (outer edge to outer edge) */
	float clear;      /* z behind which a ribbon that begins there, thin, no longer touches the model */
	float clearWide;  /* the same for a ribbon that begins as wide as its exhaust */
} FLYBY_SMOKE_RIBBON;

typedef struct
{
	const char *key;      /* FlyByAircraft[].key */
	int version;          /* 0 or 1: FlyByAircraft[].model[version] */
	float tail;           /* the tail end: the rearmost point of the model */
	float y;              /* height of the ribbons (they lie in one sheet) */
	float tip[3];         /* the right wingtip: half-span, height, rearmost z at the tip */
	float tipClear;       /* z behind which a vapor line that begins there no longer touches the model */
	int nGroup;           /* engine groups (nozzles more than 2.2 m apart are separate groups) */
	int nEngine;          /* engines */
	int estimated;        /* 1: the model has no nozzle faces, the exhaust widths are estimates */
	FLYBY_SMOKE_RIBBON one;                               /* one ribbon on the centerline */
	FLYBY_SMOKE_RIBBON group[FLYBY_SMOKE_MAX_RIBBONS];    /* one per engine group, left to right */
	FLYBY_SMOKE_RIBBON engine[FLYBY_SMOKE_MAX_RIBBONS];   /* one per engine, left to right */
} FLYBY_SMOKE_GEOMETRY;

extern const FLYBY_SMOKE_GEOMETRY FlyBySmokeTable[];
extern const int FlyBySmokeTableSize;

#endif
