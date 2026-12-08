#ifndef VIEWINPUT_H_IS_INCLUDED
#define VIEWINPUT_H_IS_INCLUDED

/* FLYBY2 model viewer: mouse handling, shared by the model viewer
   (modelview.c) and the screensaver's Configure aircraft window
   (flyby2_s/configurator.c), so both handle the mouse the same way:
     left drag    orbit around the pivot
     middle drag  pan
     middle click set the pivot on the surface under the cursor
     wheel        zoom
     right click  reset the view */

#include <windows.h>
#include <impulse.h>

#include "viewcore.h"

#define VIEWINPUT_CLICK_TOLERANCE 3   /* Pixels a middle click may move and still be a click. */

typedef struct
{
	int drag;                 /* VIEWINPUT_DRAG_... */
	int middleMoved;
	int lastX,lastY,startX,startY;
} VIEWINPUT;

enum
{
	VIEWINPUT_DRAG_NONE,
	VIEWINPUT_DRAG_ORBIT,
	VIEWINPUT_DRAG_MIDDLE
};

/* Flags returned by ViewInputMessage. */
#define VIEWINPUT_USED     1   /* A mouse message: the caller returns it as handled... */
#define VIEWINPUT_DEFAULT  2   /* ...or lets the default window handler see it too. */
#define VIEWINPUT_REDRAW   4   /* The view changed: draw a frame. */
#define VIEWINPUT_RESET    8   /* Right click: the caller resets the view. */
#define VIEWINPUT_MISS     16  /* Middle click found no surface under the cursor. */

void ViewInputInit(VIEWINPUT *in);

/* Handles WM_LBUTTONDOWN/UP, WM_MBUTTONDOWN/UP, WM_MOUSEMOVE, WM_RBUTTONUP,
   WM_CAPTURECHANGED and WM_MOUSEWHEEL for window w; 0 for anything else.
   getSrf gives the model shown (or NULL), asked only for a middle click. */
int ViewInputMessage(VIEWINPUT *in,VIEWCAMERA *cam,VIEWMODELINFO *info,BISRF *(*getSrf)(void),
                     HWND w,UINT msg,WPARAM wp,LPARAM lp);

/* BI_TRUE while a mouse button is held for a drag. */
int ViewInputDragging(const VIEWINPUT *in);

#endif
