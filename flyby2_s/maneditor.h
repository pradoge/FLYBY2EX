#ifndef FLYBY_MANEDITOR_H_IS_INCLUDED
#define FLYBY_MANEDITOR_H_IS_INCLUDED

/* Edit maneuvers window (Bucket 12f-2), opened from the Settings dialog.

   The Flight Path Viewer's window and Maneuver editor (pathview/pvwin.c and
   pathview/editor.c, the same code pathview.exe runs), drawn by the
   screensaver's own software renderer. The editor starts from the built-in
   maneuvers with your [Maneuver.KEY] sections over them (manlayer.h).
   Built-in maneuvers can be changed or hidden but not deleted; your own can
   be deleted. OK writes the differences into s->maneuvers; nothing is saved
   here (the Settings dialog's OK saves them), Cancel drops them. Only in the
   software-rendered screensaver: the OpenGL build defines
   FLYBY_NO_CONFIGURATOR and hides the button. */

#include <windows.h>

#include "settings.h"

/* Registers the window classes. Call once (RegisterDialogClasses does). */
BOOL FlyByManeuverEditorRegister(HINSTANCE inst);

/* Opens the windows (modal). Returns 1 if OK was pressed (s->maneuvers
   rewritten), 0 for Cancel. */
int FlyByEditManeuvers(HWND owner,FLYBY_SETTINGS *s);

#endif
