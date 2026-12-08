/* FLYBY2 Flight Path Viewer

   Shows the screensaver's maneuvers in 3D over the 1997 airfield, drawn by
   the same Blue Impulse renderer and flown by the same flight code
   (flyby2_s/maneuver.c) as the screensaver.

   Mouse
     Left drag            rotate around the center of rotation
     Wheel                zoom in / out
     Middle drag          pan
     Middle click         make the path point under the cursor the center
     Right click          reset the view

   Keys
     Space                play / pause (1x = the 1997 frame pace)
     Left / Right         one frame back / forward
     Home / End           first / last frame
     - / +                playback speed 1/4x, 1x, 4x
     PgUp / PgDn          previous / next maneuver
     1-6                  front / rear / right / left / top / bottom
     V                    screensaver camera (what the screensaver shows)
     O                    perspective <-> orthographic
     R                    reset the view (3/4 view of the whole path)
     Z                    depth test on/off
     B G L S C            buildings, 100 m grid, height lines, smoke, camera marker
     A                    ghost aircraft: every 2 s / every 1 s / off
     X                    aircraft size: x6 / x12 / true / x3
     M / Shift+M          next / previous aircraft
     D                    random start, like the screensaver
     [ / ]                start direction -15 / +15 degrees
     H or F1              show / hide help
     Esc                  quit

   Maneuver editor (its own window; E shows / hides it)
     Pick a maneuver and a step, change the type and amount; the path
     updates as you type. Ctrl+S saves flyby2_s/maneuver_table.h (the
     table the screensaver is built with), Ctrl+Z / Ctrl+Y undo / redo.

   The maneuvers come from flyby2_s/maneuver_table.h and the
   aircraft from FlyByAircraft[] (flyby2_s/lineup.c).

   The view, menus, mouse and keys are in pvwin.c, shared with the
   screensaver's "Edit maneuvers..." window; this file opens pathview's
   own window and runs it. */

#include <windows.h>

#include <impulse.h>

#include "editor.h"
#include "pvwin.h"
#include <bistr.h>

/* From the Blue Impulse Win32 layer (impulse/src/win32dib/iwinapi.c). */
extern HWND BiWnd;
extern HMENU BiMenu;
void BiWinSetExtraWindowFunc(int (*func)(HWND,UINT,WPARAM,LPARAM));
void BiWinNoQuitConfirm(void);
void BiSetWindowName(char str[]);
int BiWinRegisterDialog(HWND dlg);

#define BIWORKSIZE 0x100000L   /* see flyby2_s.c: must hold the biggest model */
/* The table file in the source tree (the build passes the tree's path). */
#ifdef FLYBY2_SOURCE_DIR
#define PV_TABLE_PATH FLYBY2_SOURCE_DIR "/flyby2_s/maneuver_table.h"
#else
#define PV_TABLE_PATH ""
#endif

static char BiWork[BIWORKSIZE];
static char BiWork2[BIWORKSIZE];
static char BiWork3[BIWORKSIZE];

int main(int ac,char *av[])
{
	(void)ac;
	(void)av;

	BiMemoryInitialize();
	BiCalcInitialize();
	BiGraphInitialize(BiWork,BIWORKSIZE);
	BiGraphSetBuffer2(BiWork2,BIWORKSIZE);
	BiGraphSetBuffer3(BiWork3,BIWORKSIZE);
	BiDeviceInitialize();

	BiMenu=PwBuildMenu(PW_PATHVIEW);
	BiSetWindowName("FLYBY2 Flight Path Viewer");
	BiOpenWindow(1200,800);
	BiWinNoQuitConfirm();
	BiWinSetExtraWindowFunc(PwWindowFunc);

	/* BiOpenWindow sizes its draw buffer to the outer window; re-send the
	   real client size (see modelview.c). */
	{
		RECT rc;
		GetClientRect(BiWnd,&rc);
		SendMessage(BiWnd,WM_SIZE,SIZE_RESTORED,MAKELPARAM(rc.right-rc.left,rc.bottom-rc.top));
	}

	BiSetShadMode(BI_ON);
	if(PwInitialize(PW_PATHVIEW,BiWnd)!=BI_OK)
	{
		return 1;
	}

	{
		char path[BI_PATH_LEN];
		int i;
		BiStrCopy(path,sizeof(path),PV_TABLE_PATH);
		for(i=0; path[i]!=0; i++)
		{
			if(path[i]=='/')
			{
				path[i]='\\';
			}
		}
		PwLoadYours();   /* before the editor fills the Maneuver menu */
		EdInitialize(BiWnd,path,PwOnEditorNotify);
		BiWinRegisterDialog(EdWindow());   /* Tab between the editor's controls */
		EdShowWindow(BI_TRUE);
	}
	PwLoadScenes(FlyBySettingsGet());   /* the scenes of the screensaver's settings, for the Maneuver menu */
	PwStart();

	for(;;)
	{
		BiUpdateDevice();   /* Dispatches window messages to PwWindowFunc. */
		if(PwIdle()==BI_TRUE)
		{
			Sleep(1);
		}
		else
		{
			MsgWaitForMultipleObjects(0,NULL,FALSE,50,QS_ALLINPUT);
		}
	}
	return 0;
}
