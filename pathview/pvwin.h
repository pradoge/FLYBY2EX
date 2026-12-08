#ifndef PVWIN_H_IS_INCLUDED
#define PVWIN_H_IS_INCLUDED

/* Flight path viewer window: the 3D view, its menus, mouse, keys and
   playback. Shared by pathview.exe (PW_PATHVIEW) and the screensaver's
   "Edit maneuvers..." window (PW_SETTINGS, flyby2_s/maneditor.c).

   The host owns the windows and the renderer's device:
     PwBuildMenu       the menu bar for the frame window
     PwInitialize      after the device is open, before the editor
     PwLoadScenes      the settings: which aircraft are ticked, the lens, and
                       (pathview) the scenes to look at from the Maneuver menu
     EdInitialize...   the maneuver editor (editor.h), notify = PwOnEditorNotify;
                       with a scene list it edits the scenes too, and the
                       Maneuver menu lists the editor's scenes
     PwStart           fly the Loop on the F-16, fit the view
     PwWindowFunc      mouse, keys and menu commands (BI_OK: handled)
     PwIdle            plays and draws; BI_TRUE while playing (poll again soon) */

#include <windows.h>
#include "settings.h"

#define PW_PATHVIEW  0
#define PW_SETTINGS  1

HMENU PwBuildMenu(int mode);
int   PwInitialize(int mode,HWND frame);   /* frame: the window with the menu bar and title */
void  PwLoadYours(void);                   /* pathview: your maneuvers from the screensaver's settings */
void  PwLoadScenes(const FLYBY_SETTINGS *set);   /* after PwInitialize, before PwStart; set has to stay */
void  PwStart(void);
int   PwWindowFunc(HWND w,UINT msg,WPARAM wp,LPARAM lp);
void  PwOnEditorNotify(int flags);
void  PwRedraw(void);
int   PwIdle(void);

#endif
