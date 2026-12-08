#ifndef EDITOR_H_IS_INCLUDED
#define EDITOR_H_IS_INCLUDED

/* Maneuver editor window of the Flight Path Viewer.
   Holds the table being edited (with undo/redo), shows the step list,
   and saves to flyby2_s/maneuver_table.h.

   Settings mode (the screensaver's "Edit maneuvers...", 12f-2): starts
   from the built-in table with your changes over it; built-in maneuvers
   are hidden rather than deleted, "Restore shipped" puts one back as
   built, and OK / Cancel call done(BI_TRUE / BI_FALSE). The host reads
   the result with EdDocument() and then calls EdClose().

   Scenes (10c-3): in settings mode the window also edits the scenes of two
   or three aircraft (scenelayer.h) behind a Maneuvers / Scenes switch at
   its top. The host hands in the scene list with EdInitializeSettings and
   reads the result with EdSceneDocument(). */

#include <windows.h>
#include <impulse.h>
#include "maneuver.h"
#include "flown.h"
#include "mantable.h"
#include "scenelayer.h"

/* Flags passed to the viewer's notify function. */
#define ED_CHANGED_STEPS    1   /* Steps of the current maneuver changed: fly it again, keep the view */
#define ED_CHANGED_CURRENT  2   /* Another maneuver is current: fly it, fit the view */
#define ED_CHANGED_LIST     4   /* Maneuvers added, deleted or renamed */
#define ED_CHANGED_STATUS   8   /* Saved / unsaved changed */
#define ED_PICKED_STEP     16   /* The user picked a step in the list: show where it ends */
#define ED_PICKED_CURRENT  32   /* The user clicked the maneuver that is current already */
#define ED_PICKED_AIRCRAFT 64   /* Scenes: another aircraft of the scene is being edited */

/* What the window is editing (EdMode). */
#define ED_MODE_MANEUVERS   0
#define ED_MODE_SCENES      1

/* The editor window's client width in pixels (its height follows its
   controls). The host places the viewer and the editor side by side by it. */
#define ED_CLIENT_WIDTH   350

/* tablePath: flyby2_s/maneuver_table.h of the source tree ("" if unknown). */
int  EdInitialize(HWND owner,const char *tablePath,void (*notify)(int flags));

/* note: shown above the status ("" for none); where: the bottom line
   (where OK's changes end up). scenes: the scenes to edit, or NULL for no
   scene editing (no switch); sceneInfo: what FlyBySceneLayerRead said about
   them (may be NULL): a new scene never takes the KEY of a section that
   couldn't be read. */
int  EdInitializeSettings(HWND owner,const MTLIST *start,const FLYBY_SCENELIST *scenes,const FLYBY_SCENELAYER_INFO *sceneInfo,
                          void (*notify)(int flags),void (*done)(int ok),const char *note,const char *where);
void EdFinish(int ok);             /* Settings mode: OK (BI_TRUE) or Cancel (if changed, asks Yes/No/Cancel to save first) */
const MTLIST *EdDocument(void);
const FLYBY_SCENELIST *EdSceneDocument(void);   /* the scenes as edited (none without scene editing) */
void EdClose(void);                /* Destroys the window and frees the undo steps */
HWND EdWindow(void);

int  EdNumManeuver(void);
const MTMAN *EdManeuver(int i);
int  EdCurrentIndex(void);
const MTMAN *EdCurrent(void);
void EdSetCurrent(int i);
int  EdSelectedStep(void);         /* -1: none (scenes: of the aircraft being edited) */

/* Scenes. EdSetCurrent and EdSetCurrentScene also switch the window to the
   maneuvers or the scenes. EdSceneDef: the current scene as the flight
   code takes it; it stays at the same place, and is brought up to date by
   every call and before every notify. */
int  EdHasScenes(void);            /* BI_TRUE: this window edits scenes too */
int  EdMode(void);                 /* ED_MODE_... */
void EdSetMode(int mode);
int  EdNumScene(void);
const FLYBY_SCENEEDIT *EdScene(int i);
int  EdCurrentSceneIndex(void);
void EdSetCurrentScene(int i);
const FLYBY_SCENE_DEF *EdSceneDef(void);
int  EdSceneAircraft(void);        /* the aircraft of the scene being edited (0-2) */
int  EdScenesModified(void);

int  EdModified(void);
int  EdSave(void);                 /* BI_OK if saved */
void EdReload(void);
void EdUndo(void);
void EdRedo(void);

void EdShowWindow(int show);
int  EdWindowVisible(void);
void EdPlaceBeside(HWND main);

/* Called before quitting: offers to save unsaved changes.
   BI_FALSE: the user chose Cancel. */
int  EdOkToQuit(HWND parent);

#endif
