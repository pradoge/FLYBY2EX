#ifndef FLYBY_MANLAYER_H_IS_INCLUDED
#define FLYBY_MANLAYER_H_IS_INCLUDED

/* Maneuvers in two layers (Bucket 12f).

   Layer 1: the built-in ("shipped") table compiled in from maneuver_table.h.
   Layer 2: the settings file's [Maneuver.KEY] sections, which hold only
   what differs from it:

     [Maneuver.LOOP]           a built-in maneuver hidden:
     Show=0
     [Maneuver.CLIMB]          a built-in maneuver changed: its whole
     Name=Steep climb          definition (any line left out keeps the
     Start=120                 built-in value; Step= lines replace all
     Step=AHEAD(450)           steps)
     Step=PITCH(16384,1)
     Step=AHEAD(500)
     [Maneuver.MY_LOOP]        your own maneuver (a KEY the table doesn't
     Name=My loop              have): added after the built-in ones, in
     Step=...                  file order; it needs at least one Step=

   The six 1997 maneuvers (STRAIGHT, ROLL, LOOP, CLIMB, EIGHT, TURN360) are
   fixed: only Show= applies to them. Other lines in their sections are kept
   in the file but not used (fixedLines counts them).

   Name=text, Start=meters (10-5000), Show=1/0, Step= one step written as in
   maneuver_table.h (e.g. PITCH_R(16384,1,30)). A section that can't be read
   is ignored (that maneuver stays as built) and kept in the file as it is;
   lines this version doesn't know are kept too.

   A newer build's new built-in maneuvers always appear; your changes stay. */

#include "settings.h"
#include "mantable.h"

#define FLYBY_MANLAYER_MAX_BAD 16

typedef struct
{
	int shipped[MT_MAX_MANEUVER];     /* 1: maneuver i is a built-in one */
	int changed[MT_MAX_MANEUVER];     /* 1: built-in, changed or hidden by the settings file */
	int nBad;                         /* sections that couldn't be read (ignored) */
	int fixedLines;                   /* Name=/Start=/Step= lines on a 1997 maneuver: kept, not used */
	char badKey[FLYBY_MANLAYER_MAX_BAD][MT_KEY_LEN];
	char badWhy[FLYBY_MANLAYER_MAX_BAD][96];
} FLYBY_MANLAYER_INFO;

/* The built-in table with the settings' maneuver sections applied.
   info may be NULL. */
void FlyByManeuverLayerRead(MTLIST *lst,const FLYBY_SETTINGS *s,FLYBY_MANLAYER_INFO *info);

/* Write s->maneuvers from lst: only what differs from the built-in table,
   plus the sections that couldn't be read and unknown lines, as they were.
   Returns BI_OK, or BI_ERR if it didn't fit (s unchanged). */
int FlyByManeuverLayerWrite(FLYBY_SETTINGS *s,const MTLIST *lst);

/* The built-in maneuver with this key, or NULL. */
const FLYBY_MANEUVER *FlyByManeuverShipped(const char *key);

#endif
