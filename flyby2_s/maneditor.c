/* Edit maneuvers window. See maneditor.h. */

#ifndef FLYBY_NO_CONFIGURATOR

#include <windows.h>
#include <stdio.h>
#include <string.h>

#include <impulse.h>
#include <bistr.h>

#include "settings.h"
#include "mantable.h"
#include "manlayer.h"
#include "editor.h"      /* and with it the scenes (scenelayer.h) */
#include "pvwin.h"
#include "configurator.h"
#include "maneditor.h"

/* The screensaver device's own (impulse/src/winscsv/iwinscsv.c, not in
   impulse.h): draw into window w, sized to it. */
void BiOpenWindowForScreenSaver(HWND w);

#define ME_FRAME_CLASS  "FlyByManeuverFrame"
#define ME_VIEW_CLASS   "FlyByPathView"
#define ME_OPEN_WID     1200   /* Opens at pathview's size (smaller on small screens), not saved */
#define ME_OPEN_HEI     860
#define ME_GAP          4      /* Between the viewer and the editor beside it */

static HWND MeFrame=NULL,MeView=NULL;
static int MeDeviceOpen=0;
static int MeDone=0;           /* 1: OK or Cancel pressed, -1: the program is quitting */
static int MeResult=0;
static FLYBY_SETTINGS *MeSet=NULL;
static MTLIST MeStart;         /* What the editor starts from */
static FLYBY_SCENELIST MeScenes;   /* ... and the scenes (10c-3) */

/* ---- windows ---- */

static void MeOpenDevice(void)
{
	RECT rc;
	if(MeView==NULL)
	{
		return;
	}
	GetClientRect(MeView,&rc);
	if(rc.right<=rc.left || rc.bottom<=rc.top)
	{
		return;   /* minimized */
	}
	if(MeDeviceOpen!=0)
	{
		BiCloseWindow();
	}
	BiOpenWindowForScreenSaver(MeView);
	MeDeviceOpen=1;
	PwRedraw();
}

static LRESULT CALLBACK MeViewProc(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
	switch(msg)
	{
	case WM_SIZE:
		if(MeDeviceOpen!=0)
		{
			MeOpenDevice();   /* the draw buffer follows the window size */
		}
		return 0;
	case WM_PAINT:
		{
			PAINTSTRUCT ps;
			BeginPaint(w,&ps);
			EndPaint(w,&ps);
			PwRedraw();
		}
		return 0;
	case WM_ERASEBKGND:
		return 1;
	case WM_GETDLGCODE:
		return DLGC_WANTALLKEYS;
	}
	if(PwWindowFunc(w,msg,wp,lp)==BI_OK)
	{
		return 0;
	}
	return DefWindowProcA(w,msg,wp,lp);
}

static LRESULT CALLBACK MeFrameProc(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
	switch(msg)
	{
	case WM_SIZE:
		if(MeView!=NULL)
		{
			MoveWindow(MeView,0,0,LOWORD(lp),HIWORD(lp),TRUE);
		}
		return 0;
	case WM_SETFOCUS:
		if(MeView!=NULL)
		{
			SetFocus(MeView);
		}
		return 0;
	case WM_COMMAND:
		PwWindowFunc(w,msg,wp,lp);   /* the menus */
		return 0;
	case WM_CLOSE:
		EdFinish(BI_FALSE);   /* Cancel: asks first if anything changed */
		return 0;
	case WM_ERASEBKGND:
		return 1;
	}
	return DefWindowProcA(w,msg,wp,lp);
}

BOOL FlyByManeuverEditorRegister(HINSTANCE inst)
{
	WNDCLASSA wc;
	BOOL ok=TRUE;

	ZeroMemory(&wc,sizeof(wc));
	wc.lpfnWndProc=MeFrameProc;
	wc.hInstance=inst;
	wc.hCursor=LoadCursor(NULL,IDC_ARROW);
	wc.hIcon=LoadIcon(NULL,IDI_APPLICATION);
	wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
	wc.lpszClassName=ME_FRAME_CLASS;
	if(RegisterClassA(&wc)==0 && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
	{
		ok=FALSE;
	}

	ZeroMemory(&wc,sizeof(wc));
	wc.style=CS_DBLCLKS;
	wc.lpfnWndProc=MeViewProc;
	wc.hInstance=inst;
	wc.hCursor=LoadCursor(NULL,IDC_ARROW);
	wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);
	wc.lpszClassName=ME_VIEW_CLASS;
	if(RegisterClassA(&wc)==0 && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
	{
		ok=FALSE;
	}
	return ok;
}

/* The viewer and the editor side by side, centered on the Settings
   dialog's monitor. */
static void MePlace(HWND owner,int *x,int *y,int *wid,int *hei)
{
	MONITORINFO mi;
	RECT work,ed;
	int edWid,total;

	mi.cbSize=sizeof(mi);
	if(GetMonitorInfoA(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&mi))
	{
		work=mi.rcWork;
	}
	else
	{
		SystemParametersInfoA(SPI_GETWORKAREA,0,&work,0);
	}

	/* The editor's outer width. */
	ed.left=0;
	ed.top=0;
	ed.right=ED_CLIENT_WIDTH;
	ed.bottom=100;
	AdjustWindowRectEx(&ed,WS_POPUP|WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_TOOLWINDOW);
	edWid=ed.right-ed.left;

	*wid=ME_OPEN_WID;
	if(*wid>(work.right-work.left)-edWid-ME_GAP)
	{
		*wid=(work.right-work.left)-edWid-ME_GAP;
	}
	if(*wid<400)
	{
		*wid=400;
	}
	*hei=ME_OPEN_HEI;
	if(*hei>work.bottom-work.top)
	{
		*hei=work.bottom-work.top;
	}
	total=*wid+ME_GAP+edWid;
	*x=work.left+((work.right-work.left)-total)/2;
	if(*x<work.left)
	{
		*x=work.left;
	}
	*y=work.top+((work.bottom-work.top)-*hei)/2;
}

/* ---- OK / Cancel ---- */

static void MeDoneFunc(int ok)
{
	if(ok==BI_TRUE)
	{
		/* Both lists go into a copy first: the settings change only if
		   both fit. */
		static FLYBY_SETTINGS neo;
		neo=*MeSet;
		if(FlyByManeuverLayerWrite(&neo,EdDocument())!=BI_OK)
		{
			MessageBoxA(EdWindow(),
			            "The maneuver changes don't fit in the settings file.\n"
			            "Restore or delete some of them, then press OK again.",
			            "FLYBY2 Edit Maneuvers",MB_OK|MB_ICONWARNING);
			return;   /* keep the window open */
		}
		if(EdHasScenes()==BI_TRUE && FlyBySceneLayerWrite(&neo,EdSceneDocument())!=BI_OK)
		{
			MessageBoxA(EdWindow(),
			            "The scene changes don't fit in the settings file.\n"
			            "Restore or delete some of the scenes, then press OK again.",
			            "FLYBY2 Edit Maneuvers",MB_OK|MB_ICONWARNING);
			return;
		}
		*MeSet=neo;
		MeResult=1;
	}
	MeDone=1;
}

/* ---- the window ---- */

int FlyByEditManeuvers(HWND owner,FLYBY_SETTINGS *s)
{
	static FLYBY_MANLAYER_INFO info;
	static FLYBY_SCENELAYER_INFO sceneInfo;
	char note[MT_KEY_LEN+200];
	int x,y,wid,hei;
	HMENU menu;

	MeSet=s;
	MeDone=0;
	MeResult=0;

	FlyByManeuverLayerRead(&MeStart,s,&info);
	FlyBySceneLayerRead(&MeScenes,s,&sceneInfo);
	note[0]=0;
	if(info.nBad>0)
	{
		snprintf(note,sizeof(note),"[Maneuver.%s] in the settings file can't be read (%s); it is kept as it is.",
		         info.badKey[0],info.badWhy[0]);
	}
	else if(info.fixedLines>0)
	{
		snprintf(note,sizeof(note),"The settings file changes a 1997 maneuver. Those lines are kept but not used: "
		         "the 1997 ones are fixed (Copy one to change it).");
	}
	else if(sceneInfo.nBad>0)
	{
		snprintf(note,sizeof(note),"[Scene.%s] in the settings file can't be read (%.80s); it is kept as it is.",
		         sceneInfo.badKey[0],sceneInfo.badWhy[0]);
	}

	FlyByInitRenderer();
	menu=PwBuildMenu(PW_SETTINGS);
	MePlace(owner,&x,&y,&wid,&hei);
	MeFrame=CreateWindowExA(0,ME_FRAME_CLASS,"FLYBY2 Edit Maneuvers",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
	                        x,y,wid,hei,owner,menu,GetModuleHandleA(NULL),NULL);
	if(MeFrame==NULL)
	{
		DestroyMenu(menu);
		return 0;
	}
	{
		RECT rc;
		GetClientRect(MeFrame,&rc);
		MeView=CreateWindowExA(0,ME_VIEW_CLASS,"",WS_CHILD|WS_VISIBLE|WS_TABSTOP,
		                       0,0,rc.right,rc.bottom,MeFrame,NULL,GetModuleHandleA(NULL),NULL);
	}
	if(MeView==NULL)
	{
		DestroyWindow(MeFrame);
		MeFrame=NULL;
		return 0;
	}
	MeOpenDevice();
	BiSetShadMode(BI_ON);

	if(PwInitialize(PW_SETTINGS,MeFrame)!=BI_OK ||
	   EdInitializeSettings(MeFrame,&MeStart,&MeScenes,&sceneInfo,PwOnEditorNotify,MeDoneFunc,note,
	                        "Saved in Documents\\FLYBY2\\FLYBY2 Settings.txt")!=BI_OK)
	{
		EdClose();
		BiCloseWindow();
		MeDeviceOpen=0;
		DestroyWindow(MeFrame);
		MeFrame=NULL;
		MeView=NULL;
		return 0;
	}
	PwLoadScenes(s);   /* which aircraft are ticked and the lens; the scenes themselves are the editor's (10c-3) */
	PwStart();

	EnableWindow(owner,FALSE);   /* modal, like a dialog */
	ShowWindow(MeFrame,SW_SHOW);
	EdShowWindow(BI_TRUE);
	SetFocus(MeView);

	while(MeDone==0)
	{
		MSG m;
		while(MeDone==0 && PeekMessageA(&m,NULL,0,0,PM_REMOVE))
		{
			if(m.message==WM_QUIT)
			{
				PostQuitMessage((int)m.wParam);   /* for the Settings dialog's loop */
				MeDone=-1;
				break;
			}
			if(EdWindow()!=NULL && IsDialogMessageA(EdWindow(),&m))
			{
				continue;   /* Tab between the editor's controls, Esc = Cancel */
			}
			TranslateMessage(&m);
			DispatchMessageA(&m);
		}
		if(MeDone!=0)
		{
			break;
		}
		if(PwIdle()==BI_TRUE)
		{
			Sleep(1);
		}
		else
		{
			MsgWaitForMultipleObjects(0,NULL,FALSE,50,QS_ALLINPUT);
		}
	}

	EnableWindow(owner,TRUE);   /* before the windows go, so the Settings dialog gets the focus back */
	EdClose();
	if(MeDeviceOpen!=0)
	{
		BiCloseWindow();
		MeDeviceOpen=0;
	}
	DestroyWindow(MeFrame);   /* and the view inside it; the menu goes with the window */
	MeFrame=NULL;
	MeView=NULL;
	SetForegroundWindow(owner);
	return MeResult;
}

#endif /* FLYBY_NO_CONFIGURATOR */
