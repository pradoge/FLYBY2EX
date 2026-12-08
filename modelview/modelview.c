/* FLYBY2 Model Viewer

   Opens a window showing one of the screensaver's aircraft, drawn by the
   same Blue Impulse software renderer the screensaver uses.

   Mouse
     Left drag            rotate around the center of rotation
     Wheel                zoom in / out
     Middle drag          pan
     Middle click         make the point under the cursor the center of rotation
     Right click          reset the view

   Keys
     Left/Right, PgUp/PgDn  previous / next model
     1-6                    front / rear / right / left / top / bottom
     O                      perspective <-> orthographic
     E                      show all edges (X-ray)
     C                      keep the center-of-rotation mark visible
     Z                      depth test on/off (off = draw order only, as in 1997)
     G                      exhaust glow flicker on/off (starts as set in the
                            screensaver's Settings; not saved)
     R or Home              reset the view
     Ctrl+O                 open an .srf file (also: drag a file onto the window,
                            or pass it on the command line)
     F5                     reload the opened .srf file
     H or F1                show / hide help
     Esc                    quit

   The aircraft list comes from FlyByAircraft[] (flyby2_s/lineup.c), so new
   aircraft appear here automatically. */

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <impulse.h>

#include "lineup.h"
#include "glow.h"
#include "canopy.h"
#include "settings.h"
#include "viewcore.h"
#include "viewinput.h"
#include <bistr.h>

/* From the Blue Impulse Win32 layer (impulse/src/win32dib/iwinapi.c). */
extern HWND BiWnd;
extern HMENU BiMenu;
void BiWinSetExtraWindowFunc(int (*func)(HWND,UINT,WPARAM,LPARAM));
void BiWinNoQuitConfirm(void);
void BiSetWindowName(char str[]);

#define BIWORKSIZE 0x100000L   /* see flyby2_s.c: must hold the biggest model */
static char BiWork[BIWORKSIZE];
static char BiWork2[BIWORKSIZE];
static char BiWork3[BIWORKSIZE];

/***************************************************************************/

#define MAX_MODELS (FLYBY_MAX_AIRCRAFT*FLYBY_MODELS_PER_AIRCRAFT)

typedef struct
{
	int aircraft;        /* Index into FlyByAircraft[] */
	int sub,nSub;        /* Model 1 of 2 etc. */
	int loaded;
	BISRF srf;
	FLYBY_GLOW glow;     /* Exhaust glow faces (glow.h) */
} VIEWENTRY;

static int nEntry=0;
static VIEWENTRY entry[MAX_MODELS];

/* A model opened from a file sits after the built-in ones (index nEntry). */
static int fileLoaded=BI_FALSE;
static char fileName[MAX_PATH]="";
static BISRF fileSrf;
static FLYBY_GLOW fileGlow;

static int cur=0;
static VIEWCAMERA cam;
static VIEWMODELINFO info;

static int dirty=BI_TRUE;
static int pivotAlways=BI_FALSE;
static int missFrames=0;
static int glowPhase=0;   /* Shade shown in the last frame drawn */

static VIEWINPUT input;   /* Mouse (viewinput.c, shared with the screensaver's Configure aircraft) */

/* Menu commands */
#define IDM_OPEN       100
#define IDM_RELOAD     101
#define IDM_EXIT       102
#define IDM_RESET      110
#define IDM_VIEW1      111   /* ..116 */
#define IDM_ORTHO      120
#define IDM_EDGES      121
#define IDM_PIVOT      122
#define IDM_HELP       123
#define IDM_GLOW       126
#define IDM_PREV       124
#define IDM_NEXT       125
#define IDM_MODEL_BASE 1000

static HMENU modelMenu,viewMenu,fileMenu;

/***************************************************************************/

static void BuildEntries(void)
{
	int i,j,n;
	for(i=0; i<FlyByNumAircraft; i++)
	{
		n=0;
		for(j=0; j<FLYBY_MODELS_PER_AIRCRAFT; j++)
		{
			if(FlyByAircraft[i].model[j]!=NULL)
			{
				n++;
			}
		}
		for(j=0; j<FLYBY_MODELS_PER_AIRCRAFT && nEntry<MAX_MODELS; j++)
		{
			if(FlyByAircraft[i].model[j]!=NULL)
			{
				entry[nEntry].aircraft=i;
				entry[nEntry].sub=j;
				entry[nEntry].nSub=n;
				entry[nEntry].loaded=BI_FALSE;
				nEntry++;
			}
		}
	}
}

static void EntryName(char *buf,size_t size,int idx)
{
	if(idx==nEntry)
	{
		const char *base=strrchr(fileName,'\\');
		snprintf(buf,size,"File: %s",(base!=NULL ? base+1 : fileName));
	}
	else if(entry[idx].nSub>1)
	{
		snprintf(buf,size,"%s (model %d of %d)",FlyByAircraft[entry[idx].aircraft].name,entry[idx].sub+1,entry[idx].nSub);
	}
	else
	{
		BiStrCopy(buf,size,FlyByAircraft[entry[idx].aircraft].name);
	}
}

static int NumSelectable(void)
{
	return nEntry+(fileLoaded==BI_TRUE ? 1 : 0);
}

static BISRF *CurrentSrf(void)
{
	if(cur==nEntry)
	{
		return (fileLoaded==BI_TRUE ? &fileSrf : NULL);
	}
	if(entry[cur].loaded!=BI_TRUE)
	{
		const FLYBY_AIRCRAFT *ac=&FlyByAircraft[entry[cur].aircraft];
		if(BiLoadSrfFromString(&entry[cur].srf,(char **)ac->model[entry[cur].sub])!=BI_OK)
		{
			return NULL;
		}
		FlyByGlowFindAircraft(&entry[cur].glow,&entry[cur].srf,entry[cur].aircraft,&FlyBySettingsGet()->glowTune[entry[cur].aircraft]);   /* the aircraft's own values (Configure aircraft) */
		FlyByCanopyPaint(&entry[cur].srf,entry[cur].aircraft,FlyBySettingsGet()->canopy[entry[cur].aircraft]);
		entry[cur].loaded=BI_TRUE;
	}
	return &entry[cur].srf;
}

/* Glow faces of the current model (call after CurrentSrf), or NULL. */
static FLYBY_GLOW *CurrentGlow(void)
{
	if(cur==nEntry)
	{
		return (fileLoaded==BI_TRUE ? &fileGlow : NULL);
	}
	return (entry[cur].loaded==BI_TRUE ? &entry[cur].glow : NULL);
}

/* BI_TRUE if the current model has glow faces and flicker is on. */
static int Flickering(void)
{
	FLYBY_GLOW *glow;
	if(cam.glow!=BI_ON || CurrentSrf()==NULL)
	{
		return BI_FALSE;
	}
	glow=CurrentGlow();
	return (glow!=NULL && glow->n>0 && glow->on!=0 ? BI_TRUE : BI_FALSE);
}

static void UpdateTitleAndMenu(void)
{
	int i;
	char name[256],title[320];
	EntryName(name,BI_ARRAY_SIZE(name),cur);
	snprintf(title,BI_ARRAY_SIZE(title),"FLYBY2 Model Viewer - %s",name);
	SetWindowTextA(BiWnd,title);

	for(i=0; i<nEntry; i++)
	{
		CheckMenuItem(modelMenu,IDM_MODEL_BASE+i,MF_BYCOMMAND|(i==cur ? MF_CHECKED : MF_UNCHECKED));
	}
	CheckMenuItem(viewMenu,IDM_ORTHO,MF_BYCOMMAND|(cam.ortho==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(viewMenu,IDM_EDGES,MF_BYCOMMAND|(cam.edges==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(viewMenu,IDM_PIVOT,MF_BYCOMMAND|(pivotAlways==BI_TRUE ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(viewMenu,IDM_HELP ,MF_BYCOMMAND|(cam.help==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	CheckMenuItem(viewMenu,IDM_GLOW ,MF_BYCOMMAND|(cam.glow==BI_ON ? MF_CHECKED : MF_UNCHECKED));
	EnableMenuItem(fileMenu,IDM_RELOAD,MF_BYCOMMAND|(fileLoaded==BI_TRUE ? MF_ENABLED : MF_GRAYED));
	DrawMenuBar(BiWnd);
}

/* Switch model. Keeps the view direction, zoom mode and toggles; reframes. */
static void SelectModel(int idx)
{
	BISRF *srf;
	int n=NumSelectable();
	if(n<=0)
	{
		return;
	}
	cur=(idx%n+n)%n;
	srf=CurrentSrf();
	if(srf!=NULL)
	{
		long h=cam.h,p=cam.p;
		ViewGetModelInfo(&info,srf);
		ViewReset(&cam,&info);
		cam.h=h;
		cam.p=p;
	}
	cam.showPivot=(pivotAlways==BI_TRUE ? -1 : 0);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void ResetView(void)
{
	BISRF *srf=CurrentSrf();
	if(srf!=NULL)
	{
		ViewGetModelInfo(&info,srf);
		ViewReset(&cam,&info);
	}
	cam.showPivot=(pivotAlways==BI_TRUE ? -1 : 0);
	dirty=BI_TRUE;
}

static int LoadFile(const char *fn)
{
	BISRF neo;
	char tmp[MAX_PATH];
	BiStrCopy(tmp,BI_ARRAY_SIZE(tmp),fn);
	tmp[MAX_PATH-1]=0;
	if(BiLoadSrf(&neo,tmp)!=BI_OK)
	{
		char msg[MAX_PATH+64];
		snprintf(msg,BI_ARRAY_SIZE(msg),"Could not load\n%s",fn);
		MessageBoxA(BiWnd,msg,"FLYBY2 Model Viewer",MB_OK|MB_ICONWARNING);
		return BI_ERR;
	}
	if(fileLoaded==BI_TRUE)
	{
		BiFreeSrf(&fileSrf);
	}
	fileSrf=neo;
	fileLoaded=BI_TRUE;
	/* Not in the lineup: flicker the glow color it uses, if just one. */
	FlyByGlowFind(&fileGlow,&fileSrf,FlyByGlowGuess(&fileSrf));
	if(fn!=fileName)
	{
		BiStrCopy(fileName,BI_ARRAY_SIZE(fileName),fn);
		fileName[MAX_PATH-1]=0;
	}
	return BI_OK;
}

static void OpenFileDialog(void)
{
	OPENFILENAMEA ofn;
	char fn[MAX_PATH]="";
	memset(&ofn,0,sizeof(ofn));
	ofn.lStructSize=sizeof(ofn);
	ofn.hwndOwner=BiWnd;
	ofn.lpstrFilter="SRF models (*.srf)\0*.srf\0All files (*.*)\0*.*\0";
	ofn.lpstrFile=fn;
	ofn.nMaxFile=MAX_PATH;
	ofn.lpstrTitle="Open SRF model";
	ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_HIDEREADONLY;
	if(GetOpenFileNameA(&ofn)==TRUE && LoadFile(fn)==BI_OK)
	{
		SelectModel(nEntry);
	}
}

static void ReloadFile(void)
{
	if(fileLoaded==BI_TRUE && LoadFile(fileName)==BI_OK)
	{
		/* Keep the camera so that before/after can be compared. */
		if(cur==nEntry)
		{
			ViewGetModelInfo(&info,&fileSrf);
		}
		else
		{
			SelectModel(nEntry);
		}
		dirty=BI_TRUE;
	}
}

static void ToggleOrtho(void)
{
	cam.ortho=(cam.ortho==BI_ON ? BI_OFF : BI_ON);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void ToggleEdges(void)
{
	cam.edges=(cam.edges==BI_ON ? BI_OFF : BI_ON);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void ToggleDepthTest(void)
{
	BiZBufferMode=(BiZBufferMode==BI_ON ? BI_OFF : BI_ON);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void TogglePivot(void)
{
	pivotAlways=(pivotAlways==BI_TRUE ? BI_FALSE : BI_TRUE);
	cam.showPivot=(pivotAlways==BI_TRUE ? -1 : 0);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void ToggleHelp(void)
{
	cam.help=(cam.help==BI_ON ? BI_OFF : BI_ON);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void ToggleGlow(void)
{
	cam.glow=(cam.glow==BI_ON ? BI_OFF : BI_ON);
	UpdateTitleAndMenu();
	dirty=BI_TRUE;
}

static void Preset(int v)
{
	ViewPreset(&cam,v);
	dirty=BI_TRUE;
}

/***************************************************************************/

static void BuildMenu(void)
{
	int i;
	HMENU bar=CreateMenu();

	fileMenu=CreatePopupMenu();
	AppendMenuA(fileMenu,MF_STRING,IDM_OPEN  ,"&Open .srf file...\tCtrl+O");
	AppendMenuA(fileMenu,MF_STRING,IDM_RELOAD,"&Reload file\tF5");
	AppendMenuA(fileMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(fileMenu,MF_STRING,IDM_EXIT  ,"E&xit\tEsc");
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)fileMenu,"&File");

	modelMenu=CreatePopupMenu();
	AppendMenuA(modelMenu,MF_STRING,IDM_PREV,"&Previous\tLeft");
	AppendMenuA(modelMenu,MF_STRING,IDM_NEXT,"&Next\tRight");
	AppendMenuA(modelMenu,MF_SEPARATOR,0,NULL);
	for(i=0; i<nEntry; i++)
	{
		char name[256];
		UINT flags=MF_STRING;
		EntryName(name,BI_ARRAY_SIZE(name),i);
		if(i>0 && i%24==0)
		{
			flags|=MF_MENUBARBREAK;   /* New column: keeps the list on screen. */
		}
		AppendMenuA(modelMenu,flags,IDM_MODEL_BASE+i,name);
	}
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)modelMenu,"&Aircraft");

	viewMenu=CreatePopupMenu();
	AppendMenuA(viewMenu,MF_STRING,IDM_RESET  ,"&Reset view\tRight click / R");
	AppendMenuA(viewMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+0,"&Front\t1");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+1,"R&ear\t2");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+2,"Right &side\t3");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+3,"&Left side\t4");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+4,"&Top\t5");
	AppendMenuA(viewMenu,MF_STRING,IDM_VIEW1+5,"&Bottom\t6");
	AppendMenuA(viewMenu,MF_SEPARATOR,0,NULL);
	AppendMenuA(viewMenu,MF_STRING,IDM_ORTHO  ,"&Orthographic\tO");
	AppendMenuA(viewMenu,MF_STRING,IDM_EDGES  ,"Show all e&dges\tE");
	AppendMenuA(viewMenu,MF_STRING,IDM_PIVOT  ,"Show &center of rotation\tC");
	AppendMenuA(viewMenu,MF_STRING,IDM_GLOW   ,"Exhaust &glow flicker\tG");
	AppendMenuA(viewMenu,MF_STRING,IDM_HELP   ,"&Help overlay\tH");
	AppendMenuA(bar,MF_POPUP,(UINT_PTR)viewMenu,"&View");

	BiMenu=bar;
}

static void OnCommand(int id)
{
	if(IDM_MODEL_BASE<=id && id<IDM_MODEL_BASE+nEntry)
	{
		SelectModel(id-IDM_MODEL_BASE);
		return;
	}
	if(IDM_VIEW1<=id && id<IDM_VIEW1+6)
	{
		Preset(id-IDM_VIEW1+1);
		return;
	}
	switch(id)
	{
	case IDM_OPEN:   OpenFileDialog();            break;
	case IDM_RELOAD: ReloadFile();                break;
	case IDM_EXIT:   PostMessage(BiWnd,WM_CLOSE,0,0); break;
	case IDM_RESET:  ResetView();                 break;
	case IDM_ORTHO:  ToggleOrtho();               break;
	case IDM_EDGES:  ToggleEdges();               break;
	case IDM_PIVOT:  TogglePivot();               break;
	case IDM_HELP:   ToggleHelp();                break;
	case IDM_GLOW:   ToggleGlow();                break;
	case IDM_PREV:   SelectModel(cur-1);          break;
	case IDM_NEXT:   SelectModel(cur+1);          break;
	}
}

static int OnKey(WPARAM vk)
{
	int ctrl=((GetKeyState(VK_CONTROL)&0x8000)!=0);
	if(ctrl)
	{
		if(vk=='O')
		{
			OpenFileDialog();
			return BI_TRUE;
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
	case VK_LEFT:
	case VK_PRIOR:  SelectModel(cur-1); return BI_TRUE;
	case VK_RIGHT:
	case VK_NEXT:   SelectModel(cur+1); return BI_TRUE;
	case 'O':       ToggleOrtho();      return BI_TRUE;
	case 'E':       ToggleEdges();      return BI_TRUE;
	case 'Z':       ToggleDepthTest();  return BI_TRUE;
	case 'C':       TogglePivot();      return BI_TRUE;
	case 'G':       ToggleGlow();       return BI_TRUE;
	case 'R':
	case VK_HOME:   ResetView();        return BI_TRUE;
	case 'H':
	case VK_F1:     ToggleHelp();       return BI_TRUE;
	case VK_F5:     ReloadFile();       return BI_TRUE;
	case VK_ESCAPE: PostMessage(BiWnd,WM_CLOSE,0,0); return BI_TRUE;
	}
	return BI_FALSE;
}

static int ViewerWindowFunc(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
	switch(msg)
	{
	case WM_LBUTTONDOWN:
	case WM_MBUTTONDOWN:
	case WM_MOUSEMOVE:
	case WM_LBUTTONUP:
	case WM_MBUTTONUP:
	case WM_RBUTTONUP:
	case WM_CAPTURECHANGED:
	case WM_MOUSEWHEEL:
		{
			int flags=ViewInputMessage(&input,&cam,&info,CurrentSrf,w,msg,wp,lp);
			if((flags&VIEWINPUT_REDRAW)!=0)
			{
				dirty=BI_TRUE;
			}
			if((flags&VIEWINPUT_MISS)!=0)
			{
				missFrames=25;
			}
			if((flags&VIEWINPUT_RESET)!=0)
			{
				ResetView();
			}
			return ((flags&VIEWINPUT_DEFAULT)!=0 ? BI_ERR : BI_OK);   /* WM_CAPTURECHANGED: let the default handler see it too. */
		}
	case WM_KEYDOWN:
		if(OnKey(wp)==BI_TRUE)
		{
			return BI_OK;
		}
		return BI_ERR;
	case WM_COMMAND:
		OnCommand(LOWORD(wp));
		return BI_OK;
	case WM_DROPFILES:
		{
			char fn[MAX_PATH];
			HDROP drop=(HDROP)wp;
			if(DragQueryFileA(drop,0,fn,MAX_PATH)>0 && LoadFile(fn)==BI_OK)
			{
				SelectModel(nEntry);
			}
			DragFinish(drop);
		}
		return BI_OK;
	case WM_SIZE:
		dirty=BI_TRUE;
		return BI_ERR;   /* The library resizes its draw buffer. */
	case WM_PAINT:
		dirty=BI_TRUE;
		return BI_ERR;
	case WM_ERASEBKGND:
		return BI_OK;    /* No white flash on resize; the next frame covers it. */
	}
	return BI_ERR;
}

/***************************************************************************/

int main(int ac,char *av[])
{
	ViewInputInit(&input);
	BiMemoryInitialize();
	BiCalcInitialize();
	BiGraphInitialize(BiWork,BIWORKSIZE);
	BiGraphSetBuffer2(BiWork2,BIWORKSIZE);
	BiGraphSetBuffer3(BiWork3,BIWORKSIZE);
	BiDeviceInitialize();

	BuildEntries();
	BuildMenu();

	BiSetWindowName("FLYBY2 Model Viewer");
	BiOpenWindow(1024,768);
	BiWinNoQuitConfirm();
	BiWinSetExtraWindowFunc(ViewerWindowFunc);
	DragAcceptFiles(BiWnd,TRUE);

	/* BiOpenWindow sizes its draw buffer to the outer window (and ignores
	   the menu bar). Re-send the real client size so the picture is centered
	   and nothing is drawn under the bottom edge. */
	{
		RECT rc;
		GetClientRect(BiWnd,&rc);
		SendMessage(BiWnd,WM_SIZE,SIZE_RESTORED,MAKELPARAM(rc.right-rc.left,rc.bottom-rc.top));
	}

	BiSetShadMode(BI_ON);

	memset(&cam,0,sizeof(cam));
	cam.ortho=BI_OFF;
	cam.edges=BI_OFF;
	cam.help=BI_ON;
	cam.glow=(FlyByLoadGlowFlicker()!=0 ? BI_ON : BI_OFF);
	cam.hasGlow=BI_FALSE;

	/* Optional: an .srf file on the command line (or dropped on the exe).
	   __argv keeps quoted paths with spaces intact. */
#ifdef _MSC_VER
	if(__argc>=2 && LoadFile(__argv[1])==BI_OK)
#else
	if(ac>=2 && LoadFile(av[1])==BI_OK)
#endif
	{
		SelectModel(nEntry);
	}
	else
	{
		SelectModel(0);
	}
	ResetView();

	for(;;)
	{
		BiUpdateDevice();   /* Dispatches window messages to ViewerWindowFunc. */

		/* Exhaust glow flicker: redraw when the shade changes. */
		if(Flickering()==BI_TRUE && FlyByGlowPhaseOf(CurrentGlow())!=glowPhase)
		{
			dirty=BI_TRUE;
		}

		if(dirty==BI_TRUE)
		{
			char title[256],sub[MAX_PATH+64];
			BISRF *srf=CurrentSrf();

			EntryName(title,BI_ARRAY_SIZE(title),cur);
			if(cur==nEntry)
			{
				snprintf(sub,BI_ARRAY_SIZE(sub),"%s",fileName);
			}
			else
			{
				snprintf(sub,BI_ARRAY_SIZE(sub),"Model %d of %d in the lineup   (lineup key \"%s\")",
				    cur+1,nEntry,FlyByAircraft[entry[cur].aircraft].key);
			}
			if(missFrames>0)
			{
				BiStrAppend(sub,BI_ARRAY_SIZE(sub),"   -- no surface under the cursor");
				missFrames--;
			}

			if(srf!=NULL && CurrentGlow()!=NULL)
			{
				glowPhase=(Flickering()==BI_TRUE ? FlyByGlowPhaseOf(CurrentGlow()) : 0);
				FlyByGlowApply(CurrentGlow(),srf,glowPhase);   /* phase 0 = the model's own color */
			}
			cam.hasGlow=(srf!=NULL && CurrentGlow()!=NULL && CurrentGlow()->n>0 ? BI_TRUE : BI_FALSE);
			ViewDraw(&cam,srf,&info,title,sub);
			BiSwapBuffers();

			/* Keep redrawing only while a timed overlay is counting down. */
			dirty=(cam.showPivot>0 || missFrames>0 ? BI_TRUE : BI_FALSE);
			if(dirty==BI_TRUE)
			{
				Sleep(30);
			}
			if(ViewInputDragging(&input)!=BI_TRUE && cam.showPivot<0 && pivotAlways!=BI_TRUE)
			{
				cam.showPivot=0;
				dirty=BI_TRUE;   /* One more frame to remove the drag marker. */
			}
		}
		else
		{
			/* Idle until something happens (no busy loop). While a glow is
			   flickering, wake often enough to catch each change of shade. */
			MsgWaitForMultipleObjects(0,NULL,FALSE,(Flickering()==BI_TRUE ? 5 : 50),QS_ALLINPUT);
		}
	}
	return 0;
}
