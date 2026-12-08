/* Flight path viewer window (see pvwin.h): the 3D view, its menus, mouse
   and keys, and playback. Shared by pathview.exe and the screensaver's
   "Edit maneuvers..." window (12f-2), which differ only in the window
   they draw into and in how the maneuver table is kept (editor.h). */

#include <windows.h>
#include <windowsx.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <impulse.h>

#include "data.h"
#include "lineup.h"
#include "maneuver.h"
#include "pathcore.h"
#include "mantable.h"
#include "editor.h"
#include "settings.h"
#include "manlayer.h"
#include "scene.h"
#include "scenelayer.h"
#include "pvwin.h"
#include <bistr.h>

static int PwMode=PW_PATHVIEW;
static HWND PwFrame=NULL;      /* Window with the menu bar and the title */

/***************************************************************************/

static PVSTATE pv;
static int dirty=BI_TRUE;

/* 1997 frame pace: Sleep(32) lands on the third 15.625 ms timer tick. */
#define PV_FRAME_MSEC 46.875

static LARGE_INTEGER perfFreq,lastTick;
static double playAccum=0.0;

enum
{
	DRAG_NONE,
	DRAG_ORBIT,
	DRAG_MIDDLE
};
static int drag=DRAG_NONE;
static int middleMoved=BI_FALSE;
static int lastX,lastY,startX,startY;

#define CLICK_TOLERANCE 3

/* Menu commands */
#define IDM_EXIT        100
#define IDM_PREV_MAN    110
#define IDM_NEXT_MAN    111
#define IDM_RESET       120
#define IDM_VIEW1       121   /* ..126 */
#define IDM_SSVCAM      127
#define IDM_ORTHO       128
#define IDM_DEPTH       129
#define IDM_HELP        130
#define IDM_BUILDINGS   140
#define IDM_FINEGRID    141
#define IDM_HEIGHT      142
#define IDM_SMOKE       143
#define IDM_CAMERA      144
#define IDM_GHOST0      145
#define IDM_GHOST1      146
#define IDM_GHOST2      147
#define IDM_SIZE1       150
#define IDM_SIZE3       151
#define IDM_SIZE6       152
#define IDM_SIZE12      153
#define IDM_PLAY        160
#define IDM_STEP_FWD    161
#define IDM_STEP_BACK   162
#define IDM_FIRST       163
#define IDM_LAST        164
#define IDM_SPEED_Q     165
#define IDM_SPEED_1     166
#define IDM_SPEED_4     167
#define IDM_RANDOM      168
#define IDM_DIR_MINUS   169
#define IDM_DIR_PLUS    170
#define IDM_EDITOR      180
#define IDM_UNDO        181
#define IDM_REDO        182
#define IDM_SAVE        183
#define IDM_RELOAD      184
#define IDM_OK          185   /* Settings mode: File > OK */
#define IDM_MAN_BASE    1000
#define IDM_AIR_BASE    2000
#define IDM_YOUR_BASE   3000
#define IDM_SCENE_BASE  4000

static HMENU manMenu,airMenu,viewMenu,showMenu,playMenu,editMenu;

/***************************************************************************/

/* Your maneuvers from the screensaver's settings file (12f): the ones you
   added and the built-in ones you changed or hid there. Shown read-only;
   they are edited in the screensaver's Settings. */
static MTLIST YourList;
static int YourIdx[MT_MAX_MANEUVER];
static int nYour=0;
static int YourShown=-1;   /* Index into YourIdx being shown, -1: the editor's maneuver */

void PwLoadYours(void)
{
	static FLYBY_MANLAYER_INFO info;
	int i;
	FlyByManeuverLayerRead(&YourList,FlyBySettingsGet(),&info);
	nYour=0;
	for(i=0; i<YourList.n; i++)
	{
		if(info.shipped[i]==0 || info.changed[i]!=0)
		{
			YourIdx[nYour++]=i;
		}
	}
}

/* Scenes of two or three aircraft (10c-2): the built-in ones with the
   settings' [Scene.KEY] sections applied (scenelayer.h). In pathview they
   are looked at; in the screensaver's window they are edited (10c-3), and
   the scenes shown here are the editor's own list (editor.h). */
static FLYBY_SCENELIST PwSceneList;
static FLYBY_SCENE_DEF PwSceneDef[FLYBY_SCENELAYER_MAX_SCENE];
static int nScene=0;
static int SceneShown=-1;                  /* Index of the scene being shown, -1: a maneuver */
static const FLYBY_SETTINGS *PwSet=NULL;   /* Which aircraft are ticked */

/* BI_TRUE: the scenes are the editor's (it has the Maneuvers / Scenes switch). */
static int EditingScenes(void)
{
	return ((PwMode==PW_SETTINGS && EdHasScenes()==BI_TRUE) ? BI_TRUE : BI_FALSE);
}

static int NumScene(void)
{
	return (EditingScenes()==BI_TRUE ? EdNumScene() : nScene);
}

static const char *SceneName(int i)
{
	return (EditingScenes()==BI_TRUE ? EdScene(i)->name : PwSceneDef[i].name);
}

static int SceneIsShown(int i)
{
	return (EditingScenes()==BI_TRUE ? EdScene(i)->show : PwSceneDef[i].show);
}

void PwLoadScenes(const FLYBY_SETTINGS *set)
{
	int i;
	if(SceneShown>=0)
	{
		PvSetScene(&pv,NULL);
		SceneShown=-1;
	}
	PwSet=set;
	PvSetSmokeSettings(&pv,set);   /* each aircraft's smoke as set there (Bucket 14) */
	FlyBySceneLayerRead(&PwSceneList,set,NULL);
	nScene=PwSceneList.n;
	for(i=0; i<nScene; i++)
	{
		FlyBySceneEditToDef(&PwSceneDef[i],&PwSceneList.scene[i]);
	}
	pv.lens=(set->wideView!=0 ? FLYBY_LENS_WIDE_VIEW : FLYBY_LENS_1997);
}

static void LeaveScene(void)
{
	if(SceneShown>=0)
	{
		SceneShown=-1;
		PvSetScene(&pv,NULL);
	}
}

static const MTMAN *YourManeuver(int k)
{
	return (0<=k && k<nYour ? &YourList.man[YourIdx[k]] : NULL);
}

static void UpdateTitleAndMenu(void)
{
	int i;
	char title[256];
	if(SceneShown>=0 && SceneShown<NumScene() && EditingScenes()==BI_TRUE)
	{
		snprintf(title,sizeof(title),"FLYBY2 Edit Maneuvers - scene: %s%s",SceneName(SceneShown),(EdModified()==BI_TRUE ? "  (changes not kept yet)" : ""));
	}
	else if(SceneShown>=0 && SceneShown<NumScene())
	{
		snprintf(title,sizeof(title),"%s - scene: %s  (view only)",(PwMode==PW_SETTINGS ? "FLYBY2 Edit Maneuvers" : "FLYBY2 Flight Path Viewer"),SceneName(SceneShown));
	}
	else if(YourManeuver(YourShown)!=NULL)
	{
		snprintf(title,sizeof(title),"FLYBY2 Flight Path Viewer - %s  (yours, from the screensaver's settings; read-only)",YourManeuver(YourShown)->name);
	}
	else if(PwMode==PW_SETTINGS)
	{
		snprintf(title,sizeof(title),"FLYBY2 Edit Maneuvers - %s%s",EdCurrent()->name,(EdModified()==BI_TRUE ? "  (changes not kept yet)" : ""));
	}
	else
	{
		snprintf(title,sizeof(title),"FLYBY2 Flight Path Viewer - %s%s",EdCurrent()->name,(EdModified()==BI_TRUE ? "  (unsaved changes)" : ""));
	}
	SetWindowTextA(PwFrame,title);

	for(i=0; i<EdNumManeuver(); i++)
	{
		CheckMenuItem(manMenu,IDM_MAN_BASE+i,MF_BYCOMMAND|(i==EdCurrentIndex() && YourShown<0 && SceneShown<0 ? MF_CHECKED : MF_UNCHECKED));
	}
	for(i=0; i<NumScene(); i++)
	{
		CheckMenuItem(manMenu,IDM_SCENE_BASE+i,MF_BYCOMMAND|(i==SceneShown ? MF_CHECKED : MF_UNCHECKED));
	}
	for(i=0; i<nYour; i++)
	{
		CheckMenuItem(manMenu,IDM_YOUR_BASE+i,MF_BYCOMMAND|(i==YourShown ? MF_CHECKED : MF_UNCHECKED));
	}
	CheckMenuItem(editMenu,IDM_EDITOR,MF_BYCOMMAND|(EdWindowVisible()==BI_TRUE ? MF_CHECKED : MF_UNCHECKED));
	for(i=0; i<FlyByNumAircraft; i++)
	{
		CheckMenuItem(airMenu,IDM_AIR_BASE+i,MF_BYCOMMAND|(i==pv.aircraft ? MF_CHECKED : MF_UNCHECKED));
	}
	CheckMenuItem(viewMenu,IDM_SSVCAM ,MF_BYCOMMAND|(pv.cam.mode==PV_CAM_SCREENSAVER ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(viewMenu,IDM_ORTHO  ,MF_BYCOMMAND|(pv.cam.ortho==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(viewMenu,IDM_DEPTH  ,MF_BYCOMMAND|(BiZBufferMode==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(viewMenu,IDM_HELP   ,MF_BYCOMMAND|(pv.help==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(showMenu,IDM_BUILDINGS,MF_BYCOMMAND|(pv.showBuildings==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(showMenu,IDM_FINEGRID ,MF_BYCOMMAND|(pv.showFineGrid==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(showMenu,IDM_HEIGHT   ,MF_BYCOMMAND|(pv.showHeightLines==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(showMenu,IDM_SMOKE    ,MF_BYCOMMAND|(pv.showSmoke==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(showMenu,IDM_CAMERA   ,MF_BYCOMMAND|(pv.showCamera==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuRadioItem(showMenu,IDM_GHOST0,IDM_GHOST2,
	    (pv.ghostEvery<=0 ? IDM_GHOST0 : (pv.ghostEvery==10 ? IDM_GHOST1 : IDM_GHOST2)),MF_BYCOMMAND);
	CheckMenuRadioItem(showMenu,IDM_SIZE1,IDM_SIZE12,
	    (pv.scale<2.0 ? IDM_SIZE1 : (pv.scale<4.0 ? IDM_SIZE3 : (pv.scale<9.0 ? IDM_SIZE6 : IDM_SIZE12))),MF_BYCOMMAND);
	CheckMenuRadioItem(playMenu,IDM_SPEED_Q,IDM_SPEED_4,
	    (pv.speed<0.9 ? IDM_SPEED_Q : (pv.speed>1.1 ? IDM_SPEED_4 : IDM_SPEED_1)),MF_BYCOMMAND);
	CheckMenuItem(playMenu,IDM_PLAY,MF_BYCOMMAND|(pv.playing==BI_TRUE ? MF_CHECKED : MF_UNCHECKED));
	DrawMenuBar(PwFrame);
}

static void SetPlaying(int on)
{
	if(on==BI_TRUE && pv.frame>=pv.path.n-1)
	{
		PvSetFrame(&pv,0);
	}
	pv.playing=on;
	playAccum=0.0;
	QueryPerformanceCounter(&lastTick);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void FitKeepingOrtho(void)
{
	if(pv.cam.mode!=PV_CAM_SCREENSAVER)
	{
		int ortho=pv.cam.ortho;
		PvCameraFit(&pv);
		pv.cam.ortho=ortho;
	}
}

static void RebuildManMenu(void)
{
	int i;
	while(GetMenuItemCount(manMenu)>3)
	{
		DeleteMenu(manMenu,3,MF_BYPOSITION);
	}
	for(i=0; i<EdNumManeuver(); i++)
	{
		char item[MT_NAME_LEN+32];
		snprintf(item,sizeof(item),"%s%s",EdManeuver(i)->name,(EdManeuver(i)->show ? "" : "  (hidden)"));
		AppendMenuA(manMenu,MF_STRING,IDM_MAN_BASE+i,item);
	}
	if(nYour>0)
	{
		AppendMenuA(manMenu,MF_SEPARATOR,0,NULL);
		AppendMenuA(manMenu,MF_STRING|MF_GRAYED,0,"Yours (screensaver settings, read-only):");
		for(i=0; i<nYour; i++)
		{
			const MTMAN *m=YourManeuver(i);
			char item[MT_NAME_LEN+48];
			snprintf(item,sizeof(item),"   %s%s%s",m->name,(FlyByManeuverShipped(m->key)!=NULL ? "  (built-in, changed)" : ""),(m->show ? "" : "  (hidden)"));
			AppendMenuA(manMenu,MF_STRING,IDM_YOUR_BASE+i,item);
		}
	}
	if(NumScene()>0)
	{
		AppendMenuA(manMenu,MF_SEPARATOR,0,NULL);
		AppendMenuA(manMenu,MF_STRING|MF_GRAYED,0,(EditingScenes()==BI_TRUE ? "Scenes of two or three aircraft:" : "Scenes of two or three aircraft (view only):"));
		for(i=0; i<NumScene(); i++)
		{
			char item[FLYBY_SCENELAYER_NAME_LEN+32];
			snprintf(item,sizeof(item),"   %s%s",SceneName(i),(SceneIsShown(i) ? "" : "  (hidden)"));
			AppendMenuA(manMenu,MF_STRING,IDM_SCENE_BASE+i,item);
		}
	}
}

/* Fly one of your maneuvers (read-only). */
static void ShowYours(int k)
{
	const MTMAN *m=YourManeuver(k);
	if(m==NULL)
	{
		return;
	}
	LeaveScene();
	YourShown=k;
	pv.step=m->step;
	pv.nStep=m->nStep;
	pv.maneuverName=m->name;
	pv.maneuverKey=m->key;
	pv.startHeight=m->startHeight;
	pv.selStep=-1;
	pv.frame=0;
	PvRebuild(&pv);
	FitKeepingOrtho();
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

/* Fly a scene: the editor's (it switches to the scenes and tells us, see
   OnSceneEdited), or in pathview one of the settings' to look at. */
static void ShowScene(int k)
{
	if(k<0 || k>=NumScene())
	{
		return;
	}
	if(EditingScenes()==BI_TRUE)
	{
		EdSetCurrentScene(k);
		return;
	}
	YourShown=-1;
	SceneShown=k;
	PvShowScene(&pv,&PwSceneDef[k],PwSet);
	FitKeepingOrtho();
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

/* The editor shows its scenes and something about them changed (10c-3). */
static void OnSceneEdited(int flags)
{
	const FLYBY_SCENE_DEF *def=EdSceneDef();
	int k=EdCurrentSceneIndex();

	YourShown=-1;
	if(SceneShown!=k || pv.scene!=def || (flags&ED_CHANGED_CURRENT))
	{
		/* Another scene (or back from the maneuvers, or undo): from its start */
		SceneShown=k;
		PvShowScene(&pv,def,PwSet);
		FitKeepingOrtho();
	}
	else if(flags&ED_CHANGED_STEPS)
	{
		PvSceneEdited(&pv,PwSet);   /* flown again; the frame and the view stay */
	}
	pv.selAircraft=EdSceneAircraft();
	pv.selStep=EdSelectedStep();

	if((flags&ED_PICKED_STEP) && pv.selStep>=0 && pv.selAircraft>=0 && pv.selAircraft<pv.nAir && pv.sf!=NULL)
	{
		/* Show the scene at the moment that aircraft ends the picked step. */
		const PVPATH *path=PvPathOf(&pv,pv.selAircraft);
		int i,last=-1;
		if(pv.playing==BI_TRUE)
		{
			pv.playing=BI_FALSE;
		}
		for(i=0; i<path->n; i++)
		{
			if(path->s[i].step==pv.selStep && pv.sf[i].done[pv.selAircraft]==0)
			{
				last=i;
			}
		}
		if(last>=0)
		{
			PvSetFrame(&pv,last);
		}
	}

	if(flags&(ED_CHANGED_LIST|ED_CHANGED_CURRENT))
	{
		RebuildManMenu();
	}
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

/* The editor changed something (see editor.h). */
void PwOnEditorNotify(int flags)
{
	const MTMAN *m=EdCurrent();
	if(EditingScenes()==BI_TRUE && EdMode()==ED_MODE_SCENES)
	{
		OnSceneEdited(flags);
		return;
	}
	if((flags&~ED_CHANGED_STATUS)==ED_PICKED_CURRENT && YourShown<0 && SceneShown<0)
	{
		return;   /* a click on the maneuver that is shown already */
	}
	if(YourShown>=0 || SceneShown>=0)
	{
		if((flags&(ED_CHANGED_CURRENT|ED_CHANGED_STEPS|ED_PICKED_STEP|ED_PICKED_CURRENT))==0)
		{
			/* Only the editor's status changed: keep showing yours. */
			if(flags&ED_CHANGED_LIST)
			{
				RebuildManMenu();
			}
			UpdateTitleAndMenu();
			return;
		}
		YourShown=-1;   /* back to the editor's maneuver */
		LeaveScene();
		flags|=ED_CHANGED_CURRENT;
	}
	pv.maneuver=EdCurrentIndex();
	pv.step=m->step;
	pv.nStep=m->nStep;
	pv.maneuverName=m->name;
	pv.maneuverKey=m->key;
	pv.startHeight=m->startHeight;
	pv.selStep=EdSelectedStep();

	if(flags&ED_CHANGED_CURRENT)
	{
		pv.frame=0;
		PvRebuild(&pv);
		FitKeepingOrtho();
	}
	else if(flags&ED_CHANGED_STEPS)
	{
		PvRebuild(&pv);
	}

	if((flags&ED_PICKED_STEP) && pv.selStep>=0)
	{
		/* Show the aircraft where the picked step ends. */
		int i,last=-1;
		if(pv.playing==BI_TRUE)
		{
			pv.playing=BI_FALSE;
		}
		for(i=0; i<pv.path.n; i++)
		{
			if(pv.path.s[i].step==pv.selStep)
			{
				last=i;
			}
		}
		if(last>=0)
		{
			PvSetFrame(&pv,last);
		}
	}

	if(flags&(ED_CHANGED_LIST|ED_CHANGED_CURRENT))
	{
		RebuildManMenu();
	}
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void SelectManeuver(int idx)
{
	if((YourShown>=0 || SceneShown>=0) && idx==EdCurrentIndex() && EditingScenes()!=BI_TRUE)
	{
		YourShown=-1;   /* one of yours or a scene to look at: back to the editor's maneuver */
		LeaveScene();
		PwOnEditorNotify(ED_CHANGED_CURRENT);
		return;
	}
	EdSetCurrent(idx);   /* the editor shows its maneuvers and calls OnEditorNotify */
}

/* Page Up / Page Down: the maneuvers, then the scenes. */
static void StepSelection(int d)
{
	if(SceneShown>=0)
	{
		if(SceneShown+d<0)
		{
			SelectManeuver(EdNumManeuver()-1);
		}
		else
		{
			ShowScene(SceneShown+d);
		}
	}
	else if(YourShown<0 && d>0 && EdCurrentIndex()>=EdNumManeuver()-1 && NumScene()>0)
	{
		ShowScene(0);
	}
	else
	{
		SelectManeuver(EdCurrentIndex()+d);
	}
}

/* Start position changed: fly the same maneuver again from the start. */
static void Refly(void)
{
	pv.frame=0;
	PvRebuild(&pv);
	FitKeepingOrtho();
	dirty=BI_TRUE;
}

static void ToggleEditor(void)
{
	EdShowWindow(EdWindowVisible()==BI_TRUE ? BI_FALSE : BI_TRUE);
	UpdateTitleAndMenu();
}

static void SelectAircraft(int idx)
{
	int n=FlyByNumAircraft;
	pv.aircraft=(idx%n+n)%n;
	PvSetModel(&pv,FlyByAircraft[pv.aircraft].model[0],pv.scale);
	pv.aircraftName=FlyByAircraft[pv.aircraft].name;
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void SetScale(real s)
{
	PvSetModel(&pv,FlyByAircraft[pv.aircraft].model[0],s);
	PvSceneModels(&pv,PwSet);   /* a scene's aircraft too */
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void CycleScale(void)
{
	if(pv.scale<2.0)      SetScale(3.0);
	else if(pv.scale<4.0) SetScale(6.0);
	else if(pv.scale<9.0) SetScale(12.0);
	else                  SetScale(1.0);
}

static void CycleGhosts(void)
{
	pv.ghostEvery=(pv.ghostEvery==20 ? 10 : (pv.ghostEvery==10 ? 0 : 20));
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void ResetView(void)
{
	int ortho=pv.cam.ortho;
	PvCameraFit(&pv);
	pv.cam.ortho=ortho;
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void Preset(int v)
{
	if(pv.cam.mode==PV_CAM_SCREENSAVER)
	{
		int ortho=pv.cam.ortho;
		PvCameraFit(&pv);
		pv.cam.ortho=ortho;
	}
	PvCameraPreset(&pv,v);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void ToggleScreensaverCamera(void)
{
	if(pv.cam.mode==PV_CAM_SCREENSAVER)
	{
		pv.cam.mode=PV_CAM_ORBIT;   /* back to the orbit camera as it was */
	}
	else
	{
		pv.cam.mode=PV_CAM_SCREENSAVER;
	}
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void LeaveScreensaverCamera(void)
{
	if(pv.cam.mode==PV_CAM_SCREENSAVER)
	{
		pv.cam.mode=PV_CAM_ORBIT;
		UpdateTitleAndMenu();
	}
}

static void Toggle(int *flag)
{
	*flag=(*flag==BI_ON ? BI_OFF : BI_ON);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void StepFrame(int d)
{
	if(pv.playing==BI_TRUE)
	{
		SetPlaying(BI_FALSE);
	}
	PvSetFrame(&pv,pv.frame+d);
	dirty=BI_TRUE;
}

static void SetSpeed(real s)
{
	pv.speed=s;
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

/* Start direction and camera picked as FlyByMain does. rand()%0x10000 with
   RAND_MAX 32767 only reaches 0-179 degrees: kept, as in 1997. */
static void RandomStart(void)
{
	pv.startDir=rand()%0x10000;
	if(SceneShown>=0 && pv.scene!=NULL)
	{
		/* as FlyBySceneShow: the scene's own camera distance */
		const FLYBY_SCENE_DEF *def=pv.scene;
		pv.eye.dist=def->camMin+(real)(rand()%((int)(def->camMax-def->camMin)+1));
	}
	else
	{
		pv.eye.dist=(real)(rand()%150+50);
	}
	pv.eye.dir=rand()%0x10000;
	pv.eye.dy=(real)(rand()%50)-25.0F;
	Refly();
}

static void TurnStart(long d)
{
	pv.startDir=(pv.startDir+d)&0xffff;
	Refly();
}

/***************************************************************************/

HMENU PwBuildMenu(int mode)
{
	int i;
	HMENU bar=CreateMenu();
	HMENU fileMenu=CreatePopupMenu();

	PwMode=mode;
	if(mode==PW_SETTINGS)
	{
		AppendMenuA(fileMenu,MF_STRING,IDM_OK,"&OK (keep the changes)");
		AppendMenuA(fileMenu,MF_STRING,IDM_EXIT,"&Cancel\tEsc");
	}
	else
	{
		AppendMenuA(fileMenu,MF_STRING,IDM_EXIT,"E&xit\tEsc");
	}
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)fileMenu,"&File");

	manMenu=CreatePopupMenu();
	AppendMenuA(manMenu,MF_STRING,IDM_PREV_MAN,"&Previous\tPgUp");
	AppendMenuA(manMenu,MF_STRING,IDM_NEXT_MAN,"&Next\tPgDn");
	AppendMenuA(manMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)manMenu,"&Maneuver");   /* items: RebuildManMenu */

	editMenu=CreatePopupMenu();
	AppendMenuA(editMenu,MF_STRING,IDM_EDITOR,"Maneuver &editor\tE");
	AppendMenuA(editMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(editMenu,MF_STRING,IDM_UNDO,"&Undo\tCtrl+Z");
	AppendMenuA(editMenu,MF_STRING,IDM_REDO,"&Redo\tCtrl+Y");
	if(mode!=PW_SETTINGS)
	{
		AppendMenuA(editMenu,MF_SEPARATOR,0,NULL);
		AppendMenuA(editMenu,MF_STRING,IDM_SAVE,"&Save table to project\tCtrl+S");
		AppendMenuA(editMenu,MF_STRING,IDM_RELOAD,"Re&load table from file");
	}
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)editMenu,"&Edit");

	airMenu=CreatePopupMenu();
	for(i=0; i<FlyByNumAircraft; i++)
	{
		UINT flags=MF_STRING;
		if(i>0 && i%24==0)
		{
			flags|=MF_MENUBARBREAK;
		}
		AppendMenuA(airMenu,flags,IDM_AIR_BASE+i,FlyByAircraft[i].name);
	}
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)airMenu,"&Aircraft");

	viewMenu=CreatePopupMenu();
	AppendMenuA(viewMenu,MF_STRING,IDM_RESET  ,"&Reset view\tRight click / R");
	AppendMenuA(viewMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+0,"&Front\t1");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+1,"R&ear\t2");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+2,"Right &side\t3");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+3,"&Left side\t4");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+4,"&Top\t5");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+5,"&Bottom\t6");
	AppendMenuA(viewMenu,MF_STRING,IDM_SSVCAM ,"Screensaver &camera\tV");
	AppendMenuA(viewMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(viewMenu,MF_STRING,IDM_ORTHO  ,"&Orthographic\tO");
	AppendMenuA(viewMenu,MF_STRING,IDM_DEPTH  ,"&Depth test\tZ");
	AppendMenuA(viewMenu,MF_STRING,IDM_HELP   ,"&Help overlay\tH");
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)viewMenu,"&View");

	showMenu=CreatePopupMenu();
	AppendMenuA(showMenu,MF_STRING,IDM_BUILDINGS,"&Buildings\tB");
	AppendMenuA(showMenu,MF_STRING,IDM_FINEGRID ,"100 m &grid\tG");
	AppendMenuA(showMenu,MF_STRING,IDM_HEIGHT   ,"&Height lines and shadow\tL");
	AppendMenuA(showMenu,MF_STRING,IDM_SMOKE    ,"Screensaver &smoke\tS");
	AppendMenuA(showMenu,MF_STRING,IDM_CAMERA   ,"Screensaver &camera position\tC");
	AppendMenuA(showMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(showMenu,MF_STRING,IDM_GHOST2   ,"Ghost aircraft every &2 s\tA");
	AppendMenuA(showMenu,MF_STRING,IDM_GHOST1   ,"Ghost aircraft every &1 s");
	AppendMenuA(showMenu,MF_STRING,IDM_GHOST0   ,"No ghost aircraft");
	AppendMenuA(showMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(showMenu,MF_STRING,IDM_SIZE1    ,"Aircraft true size\tX");
	AppendMenuA(showMenu,MF_STRING,IDM_SIZE3    ,"Aircraft x3");
	AppendMenuA(showMenu,MF_STRING,IDM_SIZE6    ,"Aircraft x6");
	AppendMenuA(showMenu,MF_STRING,IDM_SIZE12   ,"Aircraft x12");
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)showMenu,"&Show");

	playMenu=CreatePopupMenu();
	AppendMenuA(playMenu,MF_STRING,IDM_PLAY     ,"&Play / pause\tSpace");
	AppendMenuA(playMenu,MF_STRING,IDM_STEP_FWD ,"&Next frame\tRight");
	AppendMenuA(playMenu,MF_STRING,IDM_STEP_BACK,"P&revious frame\tLeft");
	AppendMenuA(playMenu,MF_STRING,IDM_FIRST    ,"&First frame\tHome");
	AppendMenuA(playMenu,MF_STRING,IDM_LAST     ,"&Last frame\tEnd");
	AppendMenuA(playMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(playMenu,MF_STRING,IDM_SPEED_Q  ,"Speed 1/4x");
	AppendMenuA(playMenu,MF_STRING,IDM_SPEED_1  ,"Speed 1x (1997 pace)");
	AppendMenuA(playMenu,MF_STRING,IDM_SPEED_4  ,"Speed 4x");
	AppendMenuA(playMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(playMenu,MF_STRING,IDM_RANDOM   ,"Random start, like the screensaver\tD");
	AppendMenuA(playMenu,MF_STRING,IDM_DIR_MINUS,"Start direction -15 deg\t[");
	AppendMenuA(playMenu,MF_STRING,IDM_DIR_PLUS ,"Start direction +15 deg\t]");
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)playMenu,"&Play");

	return bar;
}

static void OnCommand(int id)
{
	if(IDM_MAN_BASE<=id && id<IDM_MAN_BASE+EdNumManeuver())
	{
		SelectManeuver(id-IDM_MAN_BASE);
		return;
	}
	if(IDM_YOUR_BASE<=id && id<IDM_YOUR_BASE+nYour)
	{
		ShowYours(id-IDM_YOUR_BASE);
		return;
	}
	if(IDM_SCENE_BASE<=id && id<IDM_SCENE_BASE+NumScene())
	{
		ShowScene(id-IDM_SCENE_BASE);
		return;
	}
	if(IDM_AIR_BASE<=id && id<IDM_AIR_BASE+FlyByNumAircraft)
	{
		SelectAircraft(id-IDM_AIR_BASE);
		return;
	}
	if(IDM_VIEW1<=id && id<IDM_VIEW1+6)
	{
		Preset(id-IDM_VIEW1+1);
		return;
	}
	switch(id)
	{
	case IDM_EXIT:      PostMessage(PwFrame,WM_CLOSE,0,0);         break;
	case IDM_PREV_MAN:  StepSelection(-1);                       break;
	case IDM_NEXT_MAN:  StepSelection(1);                        break;
	case IDM_EDITOR:    ToggleEditor();                          break;
	case IDM_UNDO:      EdUndo();                                break;
	case IDM_REDO:      EdRedo();                                break;
	case IDM_SAVE:      if(PwMode!=PW_SETTINGS) EdSave();        break;
	case IDM_RELOAD:    if(PwMode!=PW_SETTINGS) EdReload();      break;
	case IDM_OK:        EdFinish(BI_TRUE);                       break;
	case IDM_RESET:     ResetView();                             break;
	case IDM_SSVCAM:    ToggleScreensaverCamera();               break;
	case IDM_ORTHO:     Toggle(&pv.cam.ortho);                   break;
	case IDM_DEPTH:     Toggle(&BiZBufferMode);                  break;
	case IDM_HELP:      Toggle(&pv.help);                        break;
	case IDM_BUILDINGS: Toggle(&pv.showBuildings);               break;
	case IDM_FINEGRID:  Toggle(&pv.showFineGrid);                break;
	case IDM_HEIGHT:    Toggle(&pv.showHeightLines);             break;
	case IDM_SMOKE:     Toggle(&pv.showSmoke);                   break;
	case IDM_CAMERA:    Toggle(&pv.showCamera);                  break;
	case IDM_GHOST0:    pv.ghostEvery=0;  UpdateTitleAndMenu(); dirty=BI_TRUE; break;
	case IDM_GHOST1:    pv.ghostEvery=10; UpdateTitleAndMenu(); dirty=BI_TRUE; break;
	case IDM_GHOST2:    pv.ghostEvery=20; UpdateTitleAndMenu(); dirty=BI_TRUE; break;
	case IDM_SIZE1:     SetScale(1.0);                           break;
	case IDM_SIZE3:     SetScale(3.0);                           break;
	case IDM_SIZE6:     SetScale(6.0);                           break;
	case IDM_SIZE12:    SetScale(12.0);                          break;
	case IDM_PLAY:      SetPlaying(pv.playing==BI_TRUE ? BI_FALSE : BI_TRUE); break;
	case IDM_STEP_FWD:  StepFrame(1);                            break;
	case IDM_STEP_BACK: StepFrame(-1);                           break;
	case IDM_FIRST:     StepFrame(-pv.path.n);                   break;
	case IDM_LAST:      StepFrame(pv.path.n);                    break;
	case IDM_SPEED_Q:   SetSpeed(0.25);                          break;
	case IDM_SPEED_1:   SetSpeed(1.0);                           break;
	case IDM_SPEED_4:   SetSpeed(4.0);                           break;
	case IDM_RANDOM:    RandomStart();                           break;
	case IDM_DIR_MINUS: TurnStart(-0x0aab);                      break;
	case IDM_DIR_PLUS:  TurnStart( 0x0aab);                      break;
	}
}

static int OnKey(WPARAM vk)
{
	int shift=((GetKeyState(VK_SHIFT)&0x8000)!=0);
	int ctrl=((GetKeyState(VK_CONTROL)&0x8000)!=0);
	if(ctrl)
	{
		switch(vk)
		{
		case 'S': OnCommand(IDM_SAVE); return BI_TRUE;
		case 'Z': OnCommand(IDM_UNDO); return BI_TRUE;
		case 'Y': OnCommand(IDM_REDO); return BI_TRUE;
		}
		return BI_FALSE;
	}
	if('1'<=vk && vk<='6')
	{
		Preset((int)(vk-'0'));
		return BI_TRUE;
	}
	if(VK_NUMPAD1<=vk && vk<=VK_NUMPAD6)
	{
		Preset((int)(vk-VK_NUMPAD0));
		return BI_TRUE;
	}
	switch(vk)
	{
	case VK_SPACE:     OnCommand(IDM_PLAY);      return BI_TRUE;
	case VK_RIGHT:     StepFrame(1);             return BI_TRUE;
	case VK_LEFT:      StepFrame(-1);            return BI_TRUE;
	case VK_HOME:      StepFrame(-pv.path.n);    return BI_TRUE;
	case VK_END:       StepFrame(pv.path.n);     return BI_TRUE;
	case VK_PRIOR:     OnCommand(IDM_PREV_MAN);  return BI_TRUE;
	case VK_NEXT:      OnCommand(IDM_NEXT_MAN);  return BI_TRUE;
	case VK_OEM_MINUS:
	case VK_SUBTRACT:  SetSpeed(pv.speed>1.1 ? 1.0 : 0.25); return BI_TRUE;
	case VK_OEM_PLUS:
	case VK_ADD:       SetSpeed(pv.speed<0.9 ? 1.0 : 4.0);  return BI_TRUE;
	case VK_OEM_4:     OnCommand(IDM_DIR_MINUS); return BI_TRUE;   /* [ */
	case VK_OEM_6:     OnCommand(IDM_DIR_PLUS);  return BI_TRUE;   /* ] */
	case 'V':          OnCommand(IDM_SSVCAM);    return BI_TRUE;
	case 'O':          OnCommand(IDM_ORTHO);     return BI_TRUE;
	case 'Z':          OnCommand(IDM_DEPTH);     return BI_TRUE;
	case 'R':          OnCommand(IDM_RESET);     return BI_TRUE;
	case 'B':          OnCommand(IDM_BUILDINGS); return BI_TRUE;
	case 'G':          OnCommand(IDM_FINEGRID);  return BI_TRUE;
	case 'L':          OnCommand(IDM_HEIGHT);    return BI_TRUE;
	case 'S':          OnCommand(IDM_SMOKE);     return BI_TRUE;
	case 'C':          OnCommand(IDM_CAMERA);    return BI_TRUE;
	case 'A':          CycleGhosts();            return BI_TRUE;
	case 'X':          CycleScale();             return BI_TRUE;
	case 'M':          SelectAircraft(pv.aircraft+(shift ? -1 : 1)); return BI_TRUE;
	case 'D':          OnCommand(IDM_RANDOM);    return BI_TRUE;
	case 'E':          OnCommand(IDM_EDITOR);    return BI_TRUE;
	case 'H':
	case VK_F1:        OnCommand(IDM_HELP);      return BI_TRUE;
	case VK_ESCAPE:    PostMessage(PwFrame,WM_CLOSE,0,0); return BI_TRUE;
	}
	return BI_FALSE;
}

int PwWindowFunc(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
	int x,y;
	switch(msg)
	{
	case WM_LBUTTONDOWN:
		SetFocus(w);   /* keys go to the view (a child window in the screensaver) */
		if(drag==DRAG_NONE)
		{
			drag=DRAG_ORBIT;
			lastX=GET_X_LPARAM(lp);
			lastY=GET_Y_LPARAM(lp);
			SetCapture(w);
		}
		return BI_OK;
	case WM_MBUTTONDOWN:
		SetFocus(w);
		if(drag==DRAG_NONE)
		{
			drag=DRAG_MIDDLE;
			middleMoved=BI_FALSE;
			startX=lastX=GET_X_LPARAM(lp);
			startY=lastY=GET_Y_LPARAM(lp);
			SetCapture(w);
		}
		return BI_OK;
	case WM_MOUSEMOVE:
		x=GET_X_LPARAM(lp);
		y=GET_Y_LPARAM(lp);
		if(drag==DRAG_ORBIT && (x!=lastX || y!=lastY))
		{
			LeaveScreensaverCamera();
			PvCameraOrbit(&pv.cam,x-lastX,y-lastY);
			dirty=BI_TRUE;
		}
		else if(drag==DRAG_MIDDLE)
		{
			if(middleMoved!=BI_TRUE &&
			   (abs(x-startX)>CLICK_TOLERANCE || abs(y-startY)>CLICK_TOLERANCE))
			{
				middleMoved=BI_TRUE;
			}
			if(middleMoved==BI_TRUE)
			{
				LeaveScreensaverCamera();
				PvCameraPan(&pv.cam,x-lastX,y-lastY);
				dirty=BI_TRUE;
			}
		}
		if(drag!=DRAG_MIDDLE || middleMoved==BI_TRUE)
		{
			lastX=x;
			lastY=y;
		}
		return BI_OK;
	case WM_LBUTTONUP:
		if(drag==DRAG_ORBIT)
		{
			drag=DRAG_NONE;
			ReleaseCapture();
		}
		return BI_OK;
	case WM_MBUTTONUP:
		if(drag==DRAG_MIDDLE)
		{
			int wasClick=(middleMoved!=BI_TRUE);
			drag=DRAG_NONE;
			ReleaseCapture();
			if(wasClick && pv.cam.mode!=PV_CAM_SCREENSAVER)
			{
				int i=PvPickSample(&pv,GET_X_LPARAM(lp),GET_Y_LPARAM(lp),30);
				if(i>=0)
				{
					pv.cam.pivot=PvPathOf(&pv,pv.pickAircraft)->s[i].pos.p;
				}
			}
			dirty=BI_TRUE;
		}
		return BI_OK;
	case WM_RBUTTONUP:
		if(drag==DRAG_NONE)
		{
			ResetView();
		}
		return BI_OK;
	case WM_CAPTURECHANGED:
		if(drag!=DRAG_NONE)
		{
			drag=DRAG_NONE;
			dirty=BI_TRUE;
		}
		return BI_ERR;
	case WM_MOUSEWHEEL:
		LeaveScreensaverCamera();
		PvCameraZoom(&pv.cam,(real)GET_WHEEL_DELTA_WPARAM(wp)/(real)WHEEL_DELTA);
		dirty=BI_TRUE;
		return BI_OK;
	case WM_KEYDOWN:
		if(OnKey(wp)==BI_TRUE)
		{
			return BI_OK;
		}
		return BI_ERR;
	case WM_COMMAND:
		OnCommand(LOWORD(wp));
		return BI_OK;
	case WM_CLOSE:   /* pathview's own window (settings mode: the host's frame handles it) */
		if(PwMode==PW_SETTINGS)
		{
			return BI_ERR;
		}
		if(EdOkToQuit(w)!=BI_TRUE)
		{
			return BI_OK;   /* Cancel: keep running */
		}
		return BI_ERR;
	case WM_SIZE:
		dirty=BI_TRUE;
		return BI_ERR;
	case WM_PAINT:
		dirty=BI_TRUE;
		return BI_ERR;
	case WM_ERASEBKGND:
		return BI_OK;
	}
	return BI_ERR;
}

/***************************************************************************/

static int FindAircraft(const char *key)
{
	int i;
	for(i=0; i<FlyByNumAircraft; i++)
	{
		if(strcmp(FlyByAircraft[i].key,key)==0)
		{
			return i;
		}
	}
	return 0;
}

static void AdvancePlayback(void)
{
	LARGE_INTEGER now;
	double ms;
	QueryPerformanceCounter(&now);
	ms=(double)(now.QuadPart-lastTick.QuadPart)*1000.0/(double)perfFreq.QuadPart;
	lastTick=now;
	playAccum+=ms*pv.speed;
	while(playAccum>=PV_FRAME_MSEC)
	{
		playAccum-=PV_FRAME_MSEC;
		if(pv.frame<pv.path.n-1)
		{
			pv.frame++;
			dirty=BI_TRUE;
		}
		else
		{
			SetPlaying(BI_FALSE);
			break;
		}
	}
}

/***************************************************************************/

int PwInitialize(int mode,HWND frame)
{
	static int ready=0;
	PwMode=mode;
	PwFrame=frame;
	QueryPerformanceFrequency(&perfFreq);
	QueryPerformanceCounter(&lastTick);
	if(ready==0)
	{
		/* Once per run: the field, the smoke classes and the display
		   options. A second "Edit maneuvers..." keeps the view as it was. */
		srand((unsigned)GetTickCount());
		ArInitialize();
		if(PvInitialize(&pv,(char **)AIRPORT1997)!=BI_OK)
		{
			return BI_ERR;
		}
		pv.aircraft=FindAircraft("F16");
		ready=1;
	}
	MtSetStepped(FlyBySettingsGet()->steppedManeuvers);   /* [Debug] SteppedManeuvers=1: Bucket 9 motion */
	pv.playing=BI_FALSE;
	YourShown=-1;
	LeaveScene();
	nScene=0;       /* until PwLoadScenes */
	/* The screensaver camera view shows the screensaver's picture for this screen. */
	pv.screenW=GetSystemMetrics(SM_CXSCREEN);
	pv.screenH=GetSystemMetrics(SM_CYSCREEN);
	return BI_OK;
}

void PwStart(void)
{
	int i,loop=0;
	SelectAircraft(pv.aircraft);
	for(i=0; i<EdNumManeuver(); i++)
	{
		if(strcmp(EdManeuver(i)->key,"LOOP")==0)
		{
			loop=i;
		}
	}
	SelectManeuver(loop);
	RebuildManMenu();   /* SelectManeuver may not notify (same maneuver as before) */
	ResetView();
}

void PwRedraw(void)
{
	dirty=BI_TRUE;
}

int PwIdle(void)
{
	if(pv.playing==BI_TRUE)
	{
		AdvancePlayback();
	}
	if(dirty==BI_TRUE)
	{
		PvDraw(&pv);
		BiSwapBuffers();
		dirty=BI_FALSE;
	}
	return pv.playing;
}
