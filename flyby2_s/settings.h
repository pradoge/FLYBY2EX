#ifndef FLYBY_SETTINGS_H_IS_INCLUDED
#define FLYBY_SETTINGS_H_IS_INCLUDED

/* FLYBY2 settings file (Bucket 12b, settings-package.md).

   All settings live in one readable text file:
       Documents\FLYBY2\FLYBY2 Settings.txt
   with a mirror copy in %LOCALAPPDATA%\FLYBY2 (OneDrive never touches it).

   - Sections [File], [Options], [Aircraft], [Aircraft.KEY] (one aircraft's own
     values from Configure aircraft: glow flicker and GlowColor=, Canopy=r,g,b,
     Versions=1,2 (which models fly), NoManeuvers=KEY,... (maneuvers it never
     flies), Smoke=, SmokeFrom=, SmokeGap=, VaporGap=, SmokeWidth= (its smoke
     and vapor, 14); only for aircraft changed there), [Maneuver.KEY] (your maneuvers
     and changes to the built-in ones, 12f: Name=, Start=, Show=, Step=...;
     see manlayer.h), [Scene.KEY] (scenes of two or three aircraft, 10c:
     your own and changes to the built-in ones; see scenelayer.h), [Debug];
     one NAME=VALUE per line;
     # starts a note. Unknown lines are kept and written back unchanged, so a
     newer build's settings survive an older build's save. Missing entries use
     the defaults (every aircraft ticked, Steady timing on, glow flicker on).
   - The running screensaver (/s, /p) never opens a cloud-only copy and never
     writes; it reads the newer of the two copies. Settings (/c) may download
     the Documents copy and writes both copies (each with a .bak).
   - Before the file exists, the old registry values are read. The first time
     Settings opens, they are moved into the file and then removed.

   settingsfmt.c: the text format (plain C). settings.c: files, folders,
   OneDrive, registry migration, Export/Import, timing log (Windows). */

#include <stddef.h>   /* wchar_t */
#include "lineup.h"

#define FLYBY_SETTINGS_VERSION     1
#define FLYBY_SETTINGS_MAX_TEXT    (1024*1024)  /* biggest file read */
#define FLYBY_SETTINGS_MAX_EXTRA   65536        /* unknown lines kept */
#define FLYBY_SETTINGS_STAMP_LEN   24

/* One aircraft's own exhaust glow flicker ([Aircraft.KEY] section, Bucket
   12c configurator). -1 in a field = use the default (glow.h). */
typedef struct
{
	int flicker;                  /* Flicker=1/0 */
	int blink;                    /* Blink=1..6: frames on, then the same off */
	int swing10;                  /* Swing=0..15 in tenths (Swing=2.5 -> 25) */
	int steps;                    /* MinSteps=1..8 */
	int color;                    /* GlowColor=Red/Orange/LightOrange/DeepOrange/Salmon
	                                 (12e): one of the FLYBY_GLOW_ codes (glowcolors.h) */
} FLYBY_GLOW_TUNE;

#define FLYBY_GLOW_TUNE_MAX_BLINK    6
#define FLYBY_GLOW_TUNE_MAX_SWING10  150
#define FLYBY_GLOW_TUNE_MAX_STEPS    8

/* [Aircraft.KEY] NoManeuvers=KEY,KEY,...: maneuver keys (maneuver_table.h)
   that aircraft never flies. AddManeuvers=KEY,... (9d): built-in maneuvers
   its category leaves out by default (lineup.c) that it flies anyway.
   Kept as text so a key the current table doesn't have is not lost.
   A list holds every maneuver's key: more than 128 maneuvers x 32
   characters (manlayer.c checks it against mantable.h when it is compiled).
   FLYBY_SETTINGS_LINE_LEN: the longest line of the file that is read and
   written whole, such a list with its note. */
#define FLYBY_NO_MANEUVERS_LEN       4160
#define FLYBY_MANEUVER_KEY_LEN       32
#define FLYBY_SETTINGS_LINE_LEN      (FLYBY_NO_MANEUVERS_LEN+256)

/* One aircraft's smoke and vapor ([Aircraft.KEY], Bucket 14; smoke.h).
   -1 in a field = the default. Both versions of a two-model aircraft share
   them (the smoke table has the places per version). */
typedef struct
{
	int layout;                   /* Smoke=Engines|Groups|One|1997: FLYBY_SMOKE_LAYOUT_..., default Engines */
	int from;                     /* SmokeFrom=Tail|Exhaust: FLYBY_SMOKE_FROM_..., default Tail */
	int gap10;                    /* SmokeGap= meters behind the tail end or the exhaust, in tenths, default 5 m */
	int vaporGap10;               /* VaporGap= meters behind the wingtips, in tenths, default 5 m */
	int width;                    /* SmokeWidth=Thin|Engines|EnginesMax10: FLYBY_SMOKE_WIDTH_..., default Thin */
} FLYBY_SMOKE_TUNE;

#define FLYBY_SMOKE_LAYOUT_ENGINES      0   /* a ribbon for every engine */
#define FLYBY_SMOKE_LAYOUT_GROUPS       1   /* a ribbon for every engine group */
#define FLYBY_SMOKE_LAYOUT_ONE          2   /* one ribbon on the centerline */
#define FLYBY_SMOKE_LAYOUT_1997         3   /* the 1997 smoke, as it was */
#define FLYBY_SMOKE_FROM_TAIL           0   /* SmokeGap is measured from the tail end */
#define FLYBY_SMOKE_FROM_EXHAUST        1   /* ... from the exhaust (never inside the model) */
#define FLYBY_SMOKE_WIDTH_THIN          0   /* begins 0.6 m wide, 10 m at most (as 1997) */
#define FLYBY_SMOKE_WIDTH_ENGINES       1   /* begins as wide as its exhaust, then up to 10 m wider */
#define FLYBY_SMOKE_WIDTH_ENGINES_MAX10 2   /* begins as wide as its exhaust, 10 m at most */
#define FLYBY_SMOKE_DEFAULT_GAP10       50
#define FLYBY_SMOKE_DEFAULT_VAPOR_GAP10 50
#define FLYBY_SMOKE_MAX_GAP10           500 /* SmokeGap and VaporGap: 0 to 50 m */

typedef struct
{
	int valid;                    /* the text had [File] Version= */
	int version;                  /* Version= of the file (0 if none) */
	char saved[FLYBY_SETTINGS_STAMP_LEN];  /* Saved= UTC "YYYY-MM-DDTHH:MM:SSZ", "" if none */

	int steadyTiming;             /* [Options] SteadyTiming, default 1 */
	int glowFlicker;              /* [Options] GlowFlicker, default 1 */
	int wideView;                 /* [Options] WideView, default 1: screens wider than 4:3 keep the 4:3 view
	                                 and show more at the sides; 0 = the original 1997 lens (camera.h) */
	int aircraft[FLYBY_MAX_AIRCRAFT];  /* [Aircraft] KEY=1/0 by lineup index, default 1 */
	int timingLog;                /* [Debug] TimingLog, default 0 */
	int steppedManeuvers;         /* [Debug] SteppedManeuvers, default 0: 1 = the new maneuvers fly the
	                                 stepped motion of Bucket 9 instead of the flight model (13) */
	int scenes;                   /* [Debug] Scenes, default 0: while a scene is shown ([Scene.KEY] Show,
	                                 scenelayer.h) one pass in five is a scene. 1-100 = that percent of the
	                                 passes fly a scene: the shown ones, or all of them if none is shown (testing) */
	int testScene;                /* [Debug] TestScene, default 0: 2 or 3 = every pass flies that many of
	                                 the aircraft in trail (scene test, Bucket 10a) */
	FLYBY_GLOW_TUNE glowTune[FLYBY_MAX_AIRCRAFT];  /* [Aircraft.KEY], default all -1 */
	int versions[FLYBY_MAX_AIRCRAFT];  /* [Aircraft.KEY] Versions=: bit j = model j
	                                      flies; 0 = all (the default) */
	int canopy[FLYBY_MAX_AIRCRAFT];    /* [Aircraft.KEY] Canopy=r,g,b (0-255, 12e):
	                                      15-bit color code; -1 = as built */
	char noManeuvers[FLYBY_MAX_AIRCRAFT][FLYBY_NO_MANEUVERS_LEN];  /* [Aircraft.KEY]
	                                      NoManeuvers=, "" = none left out (default) */
	char addManeuvers[FLYBY_MAX_AIRCRAFT][FLYBY_NO_MANEUVERS_LEN]; /* [Aircraft.KEY]
	                                      AddManeuvers= (9d), "" = category default */
	FLYBY_SMOKE_TUNE smokeTune[FLYBY_MAX_AIRCRAFT];  /* [Aircraft.KEY] Smoke= ... (14), default all -1 */

	/* Unknown lines, kept for writing back: "Section\tline\n" each. */
	char maneuvers[FLYBY_SETTINGS_MAX_EXTRA];  /* [Maneuver.KEY] sections (12f), as
	                                      "KEY<tab>line<newline>" in file order;
	                                      read and written by manlayer.c */
	int maneuversLen;
	char sceneText[FLYBY_SETTINGS_MAX_EXTRA];  /* [Scene.KEY] sections (10c), kept the
	                                      same way; read and written by scenelayer.c */
	int sceneTextLen;
	char extra[FLYBY_SETTINGS_MAX_EXTRA];
	int extraLen;
	int nUnknown;                 /* lines not understood (kept in extra, except
	                                 unreadable values of known settings, dropped) */
	int nKnown;                   /* known settings read */
} FLYBY_SETTINGS;


/* ---- settingsfmt.c (plain C) ---- */

void FlyBySettingsDefaults(FLYBY_SETTINGS *s);

/* Defaults, then whatever the text sets. Line endings CRLF or LF.
   Returns s->valid. */
int FlyBySettingsParse(FLYBY_SETTINGS *s,const char *text,int len);

/* Writes the file text (CRLF line endings) into buf. Returns its length,
   or -1 if buf is too small. */
int FlyBySettingsFormat(const FLYBY_SETTINGS *s,char *buf,int bufSize);

/* 1 if any field of the aircraft's glow tune is set. */
int FlyBySettingsGlowTuned(const FLYBY_SETTINGS *s,int aircraft);

/* 1 if any field of the aircraft's smoke tune is set (Bucket 14). */
int FlyBySettingsSmokeTuned(const FLYBY_SETTINGS *s,int aircraft);

/* A smoke tune with every field -1 (the defaults); and one with every -1
   replaced by its default value. */
void FlyBySettingsSmokeTuneDefaults(FLYBY_SMOKE_TUNE *t);
void FlyBySettingsSmokeTuneResolve(FLYBY_SMOKE_TUNE *t);

/* 1 if the aircraft has any value of its own ([Aircraft.KEY]: glow,
   Versions, NoManeuvers, AddManeuvers, Canopy, smoke). */
int FlyBySettingsAircraftChanged(const FLYBY_SETTINGS *s,int aircraft);

/* "Light orange" etc. for a FLYBY_GLOW_ code, or NULL. */
const char *FlyBySettingsGlowColorName(int col15);

/* 1 if model j (0 or 1) of the aircraft flies (Versions). */
int FlyBySettingsVersionFlies(const FLYBY_SETTINGS *s,int aircraft,int j);

/* 1 if the aircraft doesn't fly the maneuver: it is in its NoManeuvers
   list, or its category leaves it out (lineup.c) and it is not in its
   AddManeuvers list. */
int FlyBySettingsManeuverOff(const FLYBY_SETTINGS *s,int aircraft,const char *key);

/* Make the aircraft not fly (off=1) or fly (off=0) the maneuver: updates
   NoManeuvers / AddManeuvers so only differences from the category
   default are stored. */
void FlyBySettingsSetManeuverOff(FLYBY_SETTINGS *s,int aircraft,const char *key,int off);

/* <0, 0, >0 like strcmp, on the Saved= stamps ("" is the oldest). */
int FlyBySettingsCompareSaved(const FLYBY_SETTINGS *a,const FLYBY_SETTINGS *b);


/* ---- settings.c (Windows) ---- */

/* Where the settings in use came from. */
enum
{
	FLYBY_SETTINGS_FROM_DEFAULTS,   /* no file, no registry values */
	FLYBY_SETTINGS_FROM_REGISTRY,   /* no file yet; the old registry values */
	FLYBY_SETTINGS_FROM_DOCUMENTS,
	FLYBY_SETTINGS_FROM_MIRROR,
	FLYBY_SETTINGS_FROM_DOCUMENTS_BAK,
	FLYBY_SETTINGS_FROM_MIRROR_BAK
};

typedef struct
{
	int source;                     /* FLYBY_SETTINGS_FROM_... */
	int documentsCloudOnly;         /* the Documents copy was online-only and not opened */
	int nConflicts;                 /* OneDrive conflict copies beside the Documents file */
	wchar_t conflict[260];          /* the first one's file name */
	wchar_t documentsFile[520];     /* full path of the Documents file ("" if Documents not found) */
	wchar_t mirrorFile[520];
} FLYBY_SETTINGS_INFO;

/* The settings, read once per process (screensaver rules: no cloud download,
   no writing). Used by the screensaver and the model viewer. */
const FLYBY_SETTINGS *FlyBySettingsGet(void);

/* Read the settings now. allowDownload: the Documents copy may be opened even
   if it is online-only (Settings dialog only). info may be NULL. */
void FlyBySettingsLoad(FLYBY_SETTINGS *s,int allowDownload,FLYBY_SETTINGS_INFO *info);

/* Save to Documents and the mirror (Settings dialog only). Sets s->saved.
   Returns a bit set: 1 = Documents copy written and read back OK,
   2 = mirror copy written and read back OK. */
#define FLYBY_SETTINGS_SAVED_DOCUMENTS 1
#define FLYBY_SETTINGS_SAVED_MIRROR    2
int FlyBySettingsSave(FLYBY_SETTINGS *s);

/* Export to / import from a file the user picks. Import replaces all settings
   (anything the file doesn't mention goes to its default). Import returns 1 if
   the file is a FLYBY2 settings file, 0 if not (s unchanged). */
int FlyBySettingsExport(const FLYBY_SETTINGS *s,const wchar_t *path);
int FlyBySettingsImport(FLYBY_SETTINGS *s,const wchar_t *path);

/* Old registry values (HKCU\Software\FLYBY2). Read returns 1 if any was found.
   Delete removes only FLYBY2's own values (and the keys, once empty). */
int FlyBySettingsReadRegistry(FLYBY_SETTINGS *s);
void FlyBySettingsDeleteRegistry(void);

/* Startup timing log ([Debug] TimingLog=1): appends one line per run to
   %LOCALAPPDATA%\FLYBY2\timing.txt. Mark the points in order; the line is
   written at FLYBY_TIMING_FIRST_FRAME. Does nothing when TimingLog is 0. */
enum
{
	FLYBY_TIMING_INIT,          /* ScSvInitialize starts */
	FLYBY_TIMING_SETTINGS_START,/* settings read starts (FlyBySettingsGet) */
	FLYBY_TIMING_SETTINGS,      /* settings read */
	FLYBY_TIMING_MODELS,        /* models loaded */
	FLYBY_TIMING_FIRST_FRAME,   /* first frame on screen */
	FLYBY_TIMING_NUM
};
void FlyByTimingMark(int point);


/* ---- the settings the screensaver code asks for (from FlyBySettingsGet) ---- */
void FlyByLoadSelection(int sel[FLYBY_MAX_AIRCRAFT]);
int FlyByLoadSteadyTiming(void);
int FlyByLoadGlowFlicker(void);
int FlyByLoadWideView(void);
int FlyByLoadTestScene(void);
int FlyByLoadScenes(void);

#endif
