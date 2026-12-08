/* Configure aircraft window. See configurator.h. */

#ifndef FLYBY_NO_CONFIGURATOR

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#include <impulse.h>
#include <bistr.h>
#include <aurora.h>     /* before smoke.h (aurora.h has no include guard) */

#include "lineup.h"
#include "glow.h"
#include "settings.h"
#include "viewcore.h"
#include "viewinput.h"
#include "maneuver.h"
#include "canopy.h"
#include "mantable.h"
#include "manlayer.h"
#include "smoke.h"
#include "configurator.h"
#include "flyby2_s_res.h"

/* The renderer's scratch memory, shared with the screensaver (flyby2_s.c);
   the Settings dialog and the screensaver never run in the same process
   at the same time. */
extern char BiWork[];
extern char BiWork2[];
extern char BiWork3[];
extern const unsigned long FlyByWorkSize;

/* The screensaver device's own (impulse/src/winscsv/iwinscsv.c, not in
   impulse.h): draw into window w, sized to it. */
void BiOpenWindowForScreenSaver(HWND w);

#define CFG_VIEW_CLASS    "FlyByAircraftView"
#define CFG_TIMER         1
#define CFG_TIMER_MSEC    10
#define CFG_SWEEP_MSEC    12000   /* One turn around the aircraft. */
#define CFG_MISS_FRAMES   25      /* Frames showing "no surface under the cursor". */

typedef struct
{
	int loaded;
	BISRF srf;
	VIEWMODELINFO info;
	FLYBY_GLOW glow;
} CFG_MODEL;

static CFG_MODEL CfgModel[FLYBY_MAX_AIRCRAFT][FLYBY_MODELS_PER_AIRCRAFT];
static MTLIST CfgMan;           /* The maneuvers: built-in with your changes (12f) */

static void CfgShowCategoryButton(void);
static FLYBY_SETTINGS CfgSet;   /* Working copy: aircraft[], versions[], noManeuvers[], glowTune[], smokeTune[] (-1 = default) */
static int CfgFilling=0;        /* Set while the code fills the maneuver list (ignore its notifications) */
static int CfgAircraft=0,CfgSub=0,CfgMaster=1;
static VIEWCAMERA CfgCam;
static VIEWINPUT CfgInput;
static HWND CfgDlg=NULL,CfgView=NULL;
static int CfgDeviceOpen=0;
static int CfgPhase=0;          /* Glow shade in the last frame drawn */
static int CfgMiss=0;
static DWORD CfgSweepLast=0;

/* "Show smoke in the view" (Bucket 14b): the current aircraft's smoke and
   vapor as the screensaver lays them in straight, level flight at the
   1997 speed, a point every 0.1 s (a frame), drawn by the screensaver's
   smoke code (smoke.c) behind the model at rest: the trail is laid where
   the model was before. Made again whenever the aircraft, its model or
   its smoke values change. */
#define CFG_SMOKE_STEP    0.1F    /* s between two points (a frame) */
#define CFG_SMOKE_STEPS   310     /* points of smoke: more than a ribbon lives (30 s) */
#define CFG_VAPOR_STEPS   12      /* points of vapor: more than vapor lives (1 s) */
#define CFG_SMOKE_FIT     0.6F    /* while the smoke is shown, the view also frames this much of the trail,
                                     in aircraft lengths from where it begins */
static ARSMOKECLASS CfgSmokeClass,CfgVaporClass;
static ARSMOKEINST CfgSmokeInst,CfgVaporInst;
static FLYBY_SMOKE_PLAN CfgSmokePlan;
static int CfgSmokeReady=0;              /* the smoke sets are made */
static int CfgSmokeAircraft=-1,CfgSmokeSub=-1;
static FLYBY_SMOKE_TUNE CfgSmokeTuneMade;   /* what the trail was made for */
static real CfgSmokeNow=0.0F;

/* Resizing (user, 2026-11-25): opens at 1280x960 (user, 2026-11-26; was
   1000x700) or smaller if the screen is, size not saved; the
   dialog template's size is the smallest. Each control keeps its place
   from the template: the 3D view grows; the panel stays on the right; the
   aircraft list grows down; everything under the view or the list moves
   down with the bottom edge. The panel's second column (14b: from the
   left edge of the "Smoke and vapor" group) stays at the top; only OK and
   Cancel move down with the bottom edge. */
#define CFG_OPEN_WID      1280
#define CFG_OPEN_HEI      960
#define CFG_MAX_CHILDREN  64
#define CFG_MOVE_X        1
#define CFG_MOVE_Y        2
#define CFG_GROW_X        4
#define CFG_GROW_Y        8

typedef struct
{
	HWND hwnd;
	RECT rc;       /* In the template layout (client coordinates). */
	int how;       /* CFG_MOVE_.../CFG_GROW_... */
} CFG_CHILD;

static CFG_CHILD CfgChild[CFG_MAX_CHILDREN];
static int CfgNumChild=0;
static RECT CfgClient0;            /* Client area at the template size */
static POINT CfgMinTrack;          /* Window size at the template size */

/* The distance choices: 0 = fit the aircraft in the view, else meters. */
static const int CfgDistances[]={0,100,200,300,500};
#define CFG_NUM_DISTANCES ((int)(sizeof(CfgDistances)/sizeof(CfgDistances[0])))

/* ---- renderer ---- */

void FlyByInitRenderer(void)
{
	static int ready=0;
	if(ready==0)
	{
		BiMemoryInitialize();
		BiCalcInitialize();
		BiGraphInitialize(BiWork,FlyByWorkSize);
		BiGraphSetBuffer2(BiWork2,FlyByWorkSize);
		BiGraphSetBuffer3(BiWork3,FlyByWorkSize);
		BiDeviceInitialize();
		BiSetShadMode(BI_ON);
		ready=1;
	}
}

/* ---- values ---- */

static int CfgGlowColor(int a)
{
	return FlyByAircraft[a].glow;
}

static int CfgNumModels(int a)
{
	int j,n=0;
	for(j=0; j<FLYBY_MODELS_PER_AIRCRAFT; j++)
	{
		if(FlyByAircraft[a].model[j]!=NULL)
		{
			n=j+1;
		}
	}
	return n;
}

static int CfgValue(int v,int def)
{
	return (v>=0 ? v : def);
}

static int CfgFlicker(int a) { return CfgValue(CfgSet.glowTune[a].flicker,1); }
static int CfgBlink(int a)   { return CfgValue(CfgSet.glowTune[a].blink,FLYBY_GLOW_BLINK); }
/* The glow color shown: its own (12e) or the lineup's. */
static int CfgEffGlow(int a) { return CfgValue(CfgSet.glowTune[a].color,CfgGlowColor(a)); }
static int CfgSwing(int a)   { return CfgValue(CfgSet.glowTune[a].swing10,FlyByGlowDefaultSwing10(CfgEffGlow(a))); }
static int CfgSteps(int a)   { return CfgValue(CfgSet.glowTune[a].steps,FLYBY_GLOW_MIN_STEPS); }

/* A value equal to the default is stored as "default" (-1), so the
   settings file only lists what was really changed. */
static int CfgStore(int v,int def)
{
	return (v==def ? -1 : v);
}

static int CfgTuned(int a)
{
	return FlyBySettingsAircraftChanged(&CfgSet,a);
}

/* The smoke values in use (-1 -> the default). */
static FLYBY_SMOKE_TUNE CfgSmoke(int a)
{
	FLYBY_SMOKE_TUNE t=CfgSet.smokeTune[a];
	FlyBySettingsSmokeTuneResolve(&t);
	return t;
}

/* ---- models ---- */

static CFG_MODEL *CfgCurrent(void)
{
	CFG_MODEL *m;
	if(CfgAircraft<0 || FlyByNumAircraft<=CfgAircraft || CfgSub<0 || FLYBY_MODELS_PER_AIRCRAFT<=CfgSub ||
	   FlyByAircraft[CfgAircraft].model[CfgSub]==NULL)
	{
		return NULL;
	}
	m=&CfgModel[CfgAircraft][CfgSub];
	if(m->loaded==0)
	{
		if(BiLoadSrfFromString(&m->srf,(char **)FlyByAircraft[CfgAircraft].model[CfgSub])!=BI_OK)
		{
			return NULL;
		}
		ViewGetModelInfo(&m->info,&m->srf);
		FlyByGlowFindAircraft(&m->glow,&m->srf,CfgAircraft,&CfgSet.glowTune[CfgAircraft]);
		FlyByCanopyPaint(&m->srf,CfgAircraft,CfgSet.canopy[CfgAircraft]);
		m->loaded=1;
	}
	return m;
}

static BISRF *CfgCurrentSrf(void)
{
	CFG_MODEL *m=CfgCurrent();
	return (m!=NULL ? &m->srf : NULL);
}

/* The aircraft's values changed: load its models again with the new
   colors and shades (as the screensaver does, so a glow or canopy color can
   change back too). */
static void CfgRetune(int a)
{
	int j;
	for(j=0; j<FLYBY_MODELS_PER_AIRCRAFT; j++)
	{
		CFG_MODEL *m=&CfgModel[a][j];
		if(m->loaded!=0)
		{
			BiFreeSrf(&m->srf);
			m->loaded=0;
			if(BiLoadSrfFromString(&m->srf,(char **)FlyByAircraft[a].model[j])==BI_OK)
			{
				FlyByGlowFindAircraft(&m->glow,&m->srf,a,&CfgSet.glowTune[a]);
				FlyByCanopyPaint(&m->srf,a,CfgSet.canopy[a]);
				m->loaded=1;
			}
		}
	}
}

static void CfgFreeModels(void)
{
	int i,j;
	for(i=0; i<FLYBY_MAX_AIRCRAFT; i++)
	{
		for(j=0; j<FLYBY_MODELS_PER_AIRCRAFT; j++)
		{
			if(CfgModel[i][j].loaded!=0)
			{
				BiFreeSrf(&CfgModel[i][j].srf);
				CfgModel[i][j].loaded=0;
			}
		}
	}
}

/* ---- smoke (Bucket 14b) ---- */

static void CfgSmokeOpen(void)
{
	if(CfgSmokeReady==0)
	{
		FlyBySmokeSetInit(&CfgSmokeClass,&CfgVaporClass,&CfgSmokeInst,&CfgVaporInst);
		CfgSmokeReady=1;
		CfgSmokeAircraft=-1;
	}
}

static void CfgSmokeClose(void)
{
	if(CfgSmokeReady!=0)
	{
		ArFreeSmokeInstance(&CfgSmokeInst);
		ArFreeSmokeInstance(&CfgVaporInst);
		CfgSmokeReady=0;
	}
}

static int CfgSmokeShown(void)
{
	return (IsDlgButtonChecked(CfgDlg,IDC_CV_SMOKE_SHOW)==BST_CHECKED);
}

/* The trail of the current aircraft, model and smoke values (made again
   only when one of them changed): straight and level along +z at the 1997
   speed (FLYBY_SPEED, maneuver.h), the newest point where the model is. */
static void CfgSmokeMake(void)
{
	int k;
	const FLYBY_SMOKE_TUNE *t=&CfgSet.smokeTune[CfgAircraft];
	if(CfgSmokeReady==0 ||
	   (CfgSmokeAircraft==CfgAircraft && CfgSmokeSub==CfgSub && memcmp(&CfgSmokeTuneMade,t,sizeof(*t))==0))
	{
		return;
	}
	FlyBySmokePlanMake(&CfgSmokePlan,CfgAircraft,CfgSub,&CfgSet);
	FlyBySmokeClassPlan(&CfgSmokeClass,&CfgVaporClass,&CfgSmokePlan);
	ArClearSmokeInstance(&CfgSmokeInst);
	ArClearSmokeInstance(&CfgVaporInst);
	ArBeginAppendSmokeNode(&CfgSmokeInst);
	ArBeginAppendSmokeNode(&CfgVaporInst);
	for(k=CFG_SMOKE_STEPS; k>=0; k--)
	{
		BIPOSATT pos=BiOrgPA;
		real tk=(real)(CFG_SMOKE_STEPS-k)*CFG_SMOKE_STEP;
		pos.p.z=-(real)k*CFG_SMOKE_STEP*FLYBY_SPEED;
		FlyBySmokeLay(&CfgSmokePlan,&CfgSmokeInst,0,&pos,tk);
		if(k<=CFG_VAPOR_STEPS)
		{
			FlyBySmokeLay(&CfgSmokePlan,&CfgVaporInst,1,&pos,tk);
		}
	}
	ArEndAppendSmokeNode(&CfgSmokeInst);
	ArEndAppendSmokeNode(&CfgVaporInst);
	CfgSmokeNow=(real)CFG_SMOKE_STEPS*CFG_SMOKE_STEP;
	CfgSmokeAircraft=CfgAircraft;
	CfgSmokeSub=CfgSub;
	CfgSmokeTuneMade=*t;
}

/* ViewDraw's hook: the smoke after the model, as the screensaver draws. */
static void CfgDrawSmoke(BIPOSATT *eye)
{
	CfgSmokeMake();
	if(CfgSmokeReady!=0)
	{
		FlyBySmokeDraw(&CfgSmokePlan,&CfgSmokeClass,&CfgSmokeInst,&CfgVaporClass,&CfgVaporInst,CfgSmokeNow,eye);
	}
}

/* What the view frames: the aircraft; while its smoke is shown, also the
   first stretch of its trails (CFG_SMOKE_FIT aircraft lengths from where
   the first of them is first shown), so that a smoke value can be judged
   without zooming out. */
static void CfgFitInfo(VIEWMODELINFO *fit,const CFG_MODEL *m)
{
	*fit=m->info;
	if(CfgSmokeShown() && CfgSmokeReady!=0)
	{
		real back,dx,dy,dz;
		CfgSmokeMake();
		/* 1997: a point is first shown 0.2 s (smoke) or 0.1 s (vapor) old;
		   the new layouts show it at once. */
		back=BiSmaller(CfgSmokePlan.start.z-CfgSmokeClass.rbn.t0*FLYBY_SPEED,CfgSmokePlan.vapor.z-CfgVaporClass.trl.t0*FLYBY_SPEED);
		back=BiSmaller(back,fit->min.z)-CFG_SMOKE_FIT*(fit->max.z-fit->min.z);
		fit->min.z=back;
		fit->cen.z=(fit->min.z+fit->max.z)/2.0F;
		dx=fit->max.x-fit->min.x;
		dy=fit->max.y-fit->min.y;
		dz=fit->max.z-fit->min.z;
		fit->radius=sqrt(dx*dx+dy*dy+dz*dz)/2.0F;
	}
}

/* ---- drawing ---- */

static void CfgDraw(void)
{
	char title[256],sub[128];
	CFG_MODEL *m;
	if(CfgDeviceOpen==0)
	{
		return;
	}
	m=CfgCurrent();
	title[0]=0;
	sub[0]=0;
	if(m!=NULL)
	{
		CfgPhase=FlyByGlowPhaseOf(&m->glow);
		FlyByGlowApply(&m->glow,&m->srf,CfgPhase);
		CfgCam.hasGlow=(m->glow.n>0 ? BI_TRUE : BI_FALSE);
		BiStrCopy(title,sizeof(title),FlyByAircraft[CfgAircraft].name);
		if(CfgNumModels(CfgAircraft)>1)
		{
			snprintf(sub,sizeof(sub),"Model %d of %d",CfgSub+1,CfgNumModels(CfgAircraft));
		}
	}
	CfgCam.drawMore=((m!=NULL && CfgSmokeShown()) ? CfgDrawSmoke : NULL);
	if(CfgMiss>0)
	{
		BiStrAppend(sub,sizeof(sub),(sub[0]!=0 ? "   -- no surface under the cursor" : "No surface under the cursor"));
		CfgMiss--;
	}
	{
		static VIEWMODELINFO none;   /* No model: an empty view. */
		ViewDraw(&CfgCam,(m!=NULL ? &m->srf : NULL),(m!=NULL ? &m->info : &none),title,sub);
	}
	BiSwapBuffers();
}

/* Camera distance from the Distance box (Fit: the whole aircraft). */
static void CfgApplyDistance(void)
{
	int k=(int)SendDlgItemMessageA(CfgDlg,IDC_CV_DISTANCE,CB_GETCURSEL,0,0);
	CFG_MODEL *m=CfgCurrent();
	if(k<=0 || CFG_NUM_DISTANCES<=k)
	{
		if(m!=NULL)
		{
			VIEWCAMERA fit=CfgCam;
			VIEWMODELINFO info;
			CfgFitInfo(&info,m);
			ViewReset(&fit,&info);
			CfgCam.dist=fit.dist;
		}
	}
	else
	{
		CfgCam.dist=(real)CfgDistances[k];
	}
}

/* Look at the aircraft's center (with its smoke shown: the middle of the
   aircraft and the framed stretch of trail) from the current direction. */
static void CfgFrame(void)
{
	CFG_MODEL *m=CfgCurrent();
	long h=CfgCam.h,p=CfgCam.p;
	if(m!=NULL)
	{
		VIEWMODELINFO info;
		CfgFitInfo(&info,m);
		ViewReset(&CfgCam,&info);
		CfgCam.h=h;
		CfgCam.p=p;
	}
	CfgApplyDistance();
}

/* The View box: 0 3/4, 1 front, 2 rear, 3 left, 4 right, 5 top, 6 below. */
static void CfgApplyPreset(int k)
{
	static const int preset[]={0,1,2,4,3,5,6};   /* ViewPreset numbers */
	if(k<=0 || 7<=k)
	{
		CFG_MODEL *m=CfgCurrent();
		if(m!=NULL)
		{
			VIEWCAMERA v=CfgCam;
			ViewReset(&v,&m->info);
			CfgCam.h=v.h;
			CfgCam.p=v.p;
		}
	}
	else
	{
		ViewPreset(&CfgCam,preset[k]);
	}
}

static void CfgResetView(void)
{
	CFG_MODEL *m=CfgCurrent();
	if(m!=NULL)
	{
		VIEWMODELINFO info;
		CfgFitInfo(&info,m);
		ViewReset(&CfgCam,&info);
	}
	SendDlgItemMessageA(CfgDlg,IDC_CV_PRESET,CB_SETCURSEL,0,0);
	CfgApplyDistance();
}

static void CfgStopSweep(void)
{
	CheckDlgButton(CfgDlg,IDC_CV_SWEEP,BST_UNCHECKED);
}

/* ---- the 3D view window ---- */

static LRESULT CALLBACK CfgViewProc(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
	switch(msg)
	{
	case WM_LBUTTONDOWN:
	case WM_MBUTTONDOWN:
		SetFocus(w);   /* The wheel goes to the window with the focus. */
		CfgStopSweep();
		/* fall through */
	case WM_MOUSEMOVE:
	case WM_LBUTTONUP:
	case WM_MBUTTONUP:
	case WM_RBUTTONUP:
	case WM_CAPTURECHANGED:
	case WM_MOUSEWHEEL:
		if(CfgDlg!=NULL)
		{
			CFG_MODEL *m=CfgCurrent();
			int flags=(m!=NULL ? ViewInputMessage(&CfgInput,&CfgCam,&m->info,CfgCurrentSrf,w,msg,wp,lp) : 0);
			if((flags&VIEWINPUT_MISS)!=0)
			{
				CfgMiss=CFG_MISS_FRAMES;
			}
			if((flags&VIEWINPUT_RESET)!=0)
			{
				CfgResetView();
			}
			if((flags&(VIEWINPUT_REDRAW|VIEWINPUT_RESET))!=0)
			{
				CfgDraw();
			}
			if(m!=NULL && (flags&VIEWINPUT_DEFAULT)==0)
			{
				return 0;
			}
		}
		break;
	case WM_ERASEBKGND:
		return 1;   /* The next frame covers it. */
	case WM_PAINT:
		{
			PAINTSTRUCT ps;
			BeginPaint(w,&ps);
			EndPaint(w,&ps);
			CfgDraw();
		}
		return 0;
	}
	return DefWindowProcA(w,msg,wp,lp);
}

BOOL FlyByConfiguratorRegister(HINSTANCE inst)
{
	WNDCLASSA wc;
	ZeroMemory(&wc,sizeof(wc));
	wc.lpfnWndProc=CfgViewProc;
	wc.hInstance=inst;
	wc.hCursor=LoadCursor(NULL,IDC_ARROW);
	wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);
	wc.lpszClassName=CFG_VIEW_CLASS;
	return (RegisterClassA(&wc)!=0 || GetLastError()==ERROR_CLASS_ALREADY_EXISTS);
}

/* ---- resizing ---- */

static BOOL CALLBACK CfgCollectChild(HWND c,LPARAM lp)
{
	if(GetParent(c)==(HWND)lp && CfgNumChild<CFG_MAX_CHILDREN)
	{
		RECT rc;
		GetWindowRect(c,&rc);
		MapWindowPoints(NULL,(HWND)lp,(POINT *)&rc,2);
		CfgChild[CfgNumChild].hwnd=c;
		CfgChild[CfgNumChild].rc=rc;
		CfgChild[CfgNumChild].how=0;
		CfgNumChild++;
	}
	return TRUE;
}

/* Remember where everything is at the template size and how it moves. */
static void CfgLayoutInit(HWND w)
{
	RECT view,list,col2,win;
	int i;
	CfgNumChild=0;
	EnumChildWindows(w,CfgCollectChild,(LPARAM)w);
	GetClientRect(w,&CfgClient0);
	GetWindowRect(w,&win);
	CfgMinTrack.x=win.right-win.left;
	CfgMinTrack.y=win.bottom-win.top;

	GetWindowRect(GetDlgItem(w,IDC_CV_VIEW),&view);
	MapWindowPoints(NULL,w,(POINT *)&view,2);
	GetWindowRect(GetDlgItem(w,IDC_CV_LIST),&list);
	MapWindowPoints(NULL,w,(POINT *)&list,2);
	GetWindowRect(GetDlgItem(w,IDC_CV_SMOKE_GROUP),&col2);
	MapWindowPoints(NULL,w,(POINT *)&col2,2);

	for(i=0; i<CfgNumChild; i++)
	{
		const RECT *rc=&CfgChild[i].rc;
		if(CfgChild[i].hwnd==GetDlgItem(w,IDC_CV_VIEW))
		{
			CfgChild[i].how=CFG_GROW_X|CFG_GROW_Y;
		}
		else if(rc->left>=col2.left)           /* the panel's second column */
		{
			CfgChild[i].how=CFG_MOVE_X;
			if(CfgChild[i].hwnd==GetDlgItem(w,IDOK) || CfgChild[i].hwnd==GetDlgItem(w,IDCANCEL))
			{
				CfgChild[i].how|=CFG_MOVE_Y;
			}
		}
		else if(rc->left>=view.right)          /* the panel's first column */
		{
			CfgChild[i].how=CFG_MOVE_X;
			if(CfgChild[i].hwnd==GetDlgItem(w,IDC_CV_LIST))
			{
				CfgChild[i].how|=CFG_GROW_Y;
			}
			else if(rc->top>=list.bottom)
			{
				CfgChild[i].how|=CFG_MOVE_Y;
			}
		}
		else if(rc->top>=view.bottom)          /* under the view */
		{
			CfgChild[i].how=CFG_MOVE_Y;
		}
	}
}

static void CfgLayout(HWND w)
{
	RECT now;
	int i,dx,dy;
	HDWP dwp;
	GetClientRect(w,&now);
	dx=(now.right-now.left)-(CfgClient0.right-CfgClient0.left);
	dy=(now.bottom-now.top)-(CfgClient0.bottom-CfgClient0.top);
	dx=(dx>0 ? dx : 0);
	dy=(dy>0 ? dy : 0);

	dwp=BeginDeferWindowPos(CfgNumChild);
	for(i=0; i<CfgNumChild; i++)
	{
		RECT rc=CfgChild[i].rc;
		int how=CfgChild[i].how;
		if((how&CFG_MOVE_X)!=0) { rc.left+=dx; rc.right+=dx; }
		if((how&CFG_MOVE_Y)!=0) { rc.top+=dy;  rc.bottom+=dy; }
		if((how&CFG_GROW_X)!=0) { rc.right+=dx; }
		if((how&CFG_GROW_Y)!=0) { rc.bottom+=dy; }
		if(dwp!=NULL)
		{
			dwp=DeferWindowPos(dwp,CfgChild[i].hwnd,NULL,rc.left,rc.top,rc.right-rc.left,rc.bottom-rc.top,SWP_NOZORDER|SWP_NOACTIVATE);
		}
	}
	if(dwp!=NULL)
	{
		EndDeferWindowPos(dwp);
	}
	InvalidateRect(w,NULL,TRUE);

	/* New drawing buffer at the view's new size. */
	if(CfgDeviceOpen!=0)
	{
		BiCloseWindow();
		BiOpenWindowForScreenSaver(CfgView);
		CfgDraw();
	}
}

/* Open at 1280x960 (smaller if the screen is), centered on the screen the
   Settings dialog is on. */
static void CfgOpenSize(HWND w,HWND owner)
{
	MONITORINFO mi;
	HMONITOR mon=MonitorFromWindow(owner!=NULL ? owner : w,MONITOR_DEFAULTTONEAREST);
	RECT work;
	int wid=CFG_OPEN_WID,hei=CFG_OPEN_HEI;
	ZeroMemory(&mi,sizeof(mi));
	mi.cbSize=sizeof(mi);
	if(mon!=NULL && GetMonitorInfoA(mon,&mi))
	{
		work=mi.rcWork;
	}
	else
	{
		SystemParametersInfoA(SPI_GETWORKAREA,0,&work,0);
	}
	wid=(wid<work.right-work.left ? wid : work.right-work.left);
	hei=(hei<work.bottom-work.top ? hei : work.bottom-work.top);
	wid=(wid>CfgMinTrack.x ? wid : CfgMinTrack.x);
	hei=(hei>CfgMinTrack.y ? hei : CfgMinTrack.y);
	SetWindowPos(w,NULL,work.left+((work.right-work.left)-wid)/2,work.top+((work.bottom-work.top)-hei)/2,
	             wid,hei,SWP_NOZORDER);
}

/* ---- the panel ---- */

static void CfgListText(char *buf,size_t size,int a)
{
	BiStrCopy(buf,size,FlyByAircraft[a].name);
	if(CfgSet.aircraft[a]==0)
	{
		BiStrAppend(buf,size,"  (left out)");
	}
	if(CfgTuned(a))
	{
		BiStrAppend(buf,size," *");
	}
}

static void CfgFillList(void)
{
	HWND lb=GetDlgItem(CfgDlg,IDC_CV_LIST);
	int i;
	char text[160];
	SendMessageA(lb,LB_RESETCONTENT,0,0);
	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		CfgListText(text,sizeof(text),i);
		SendMessageA(lb,LB_ADDSTRING,0,(LPARAM)text);   /* Not sorted: row = lineup index */
	}
	SendMessageA(lb,LB_SETCURSEL,(WPARAM)CfgAircraft,0);
}

/* The " *" after the name of an aircraft with its own values. */
static void CfgUpdateListRow(int a)
{
	HWND lb=GetDlgItem(CfgDlg,IDC_CV_LIST);
	char text[160],now[160];
	CfgListText(text,sizeof(text),a);
	if(SendMessageA(lb,LB_GETTEXTLEN,(WPARAM)a,0)<(LRESULT)sizeof(now))
	{
		SendMessageA(lb,LB_GETTEXT,(WPARAM)a,(LPARAM)now);
		if(strcmp(now,text)==0)
		{
			return;
		}
	}
	SendMessageA(lb,LB_DELETESTRING,(WPARAM)a,0);
	SendMessageA(lb,LB_INSERTSTRING,(WPARAM)a,(LPARAM)text);
	SendMessageA(lb,LB_SETCURSEL,(WPARAM)CfgAircraft,0);
}

static void CfgFillModels(void)
{
	HWND cb=GetDlgItem(CfgDlg,IDC_CV_MODEL);
	int j,n=CfgNumModels(CfgAircraft);
	char text[32];
	SendMessageA(cb,CB_RESETCONTENT,0,0);
	for(j=0; j<n || j<1; j++)
	{
		if(n>1 && FlyByAircraft[CfgAircraft].version[j]!=NULL)
		{
			BiStrCopy(text,sizeof(text),FlyByAircraft[CfgAircraft].version[j]);
		}
		else
		{
			snprintf(text,sizeof(text),"Model %d",j+1);
		}
		SendMessageA(cb,CB_ADDSTRING,0,(LPARAM)text);
	}
	SendMessageA(cb,CB_SETCURSEL,(WPARAM)CfgSub,0);
	EnableWindow(cb,n>1);
	EnableWindow(GetDlgItem(CfgDlg,IDC_CV_MODEL_LABEL),n>1);
}

static void CfgSetText(int id,const char *str)
{
	SetDlgItemTextA(CfgDlg,id,str);
}

/* ---- colors (12e) ---- */

static void CfgShowTune(void);
static void CfgShowSmoke(void);

static const struct
{
	const char *name;
	int col15;
} CfgCanopyPresets[]=
{
	{"1997 blue",FLYBY_CANOPY_1997_BLUE},
	{"Clear blue",FLYBY_CANOPY_CLEAR_BLUE},
	{"Dark smoke",FLYBY_CANOPY_DARK_SMOKE},
	{"Gold tint",FLYBY_CANOPY_GOLD_TINT},
	{"Black",FLYBY_CANOPY_BLACK},
};
#define CFG_NUM_CANOPY ((int)(sizeof(CfgCanopyPresets)/sizeof(CfgCanopyPresets[0])))
#define CFG_CANOPY_OTHER (-2)   /* item data of "Other..." */

static const int CfgGlowColors[]=
{
	FLYBY_GLOW_RED,FLYBY_GLOW_ORANGE,FLYBY_GLOW_LIGHTORANGE,FLYBY_GLOW_DEEPORANGE,FLYBY_GLOW_SALMON
};
#define CFG_NUM_GLOW ((int)(sizeof(CfgGlowColors)/sizeof(CfgGlowColors[0])))

static COLORREF CfgCustomColors[16];   /* the color picker's 16 custom colors (this session) */

static void CfgComboAdd(int id,const char *text,int data)
{
	LRESULT k=SendDlgItemMessageA(CfgDlg,id,CB_ADDSTRING,0,(LPARAM)text);
	if(k>=0)
	{
		SendDlgItemMessageA(CfgDlg,id,CB_SETITEMDATA,(WPARAM)k,(LPARAM)data);
	}
}

/* Canopy box: As built, the presets, the current custom color, Other... */
static void CfgFillCanopy(void)
{
	int a=CfgAircraft,i,cur=CfgSet.canopy[a],sel=0,n=0;
	const FLYBY_CANOPY *c=FlyByCanopyOf(a);
	SendDlgItemMessageA(CfgDlg,IDC_CV_CANOPY,CB_RESETCONTENT,0,0);
	if(c==NULL)
	{
		CfgComboAdd(IDC_CV_CANOPY,"None",-1);
		SendDlgItemMessageA(CfgDlg,IDC_CV_CANOPY,CB_SETCURSEL,0,0);
		EnableWindow(GetDlgItem(CfgDlg,IDC_CV_CANOPY),FALSE);
		EnableWindow(GetDlgItem(CfgDlg,IDC_CV_CANOPY_LABEL),FALSE);
		return;
	}
	CfgComboAdd(IDC_CV_CANOPY,"As built",-1);
	n++;
	for(i=0; i<CFG_NUM_CANOPY; i++)
	{
		if(CfgCanopyPresets[i].col15==cur)
		{
			sel=n;
		}
		CfgComboAdd(IDC_CV_CANOPY,CfgCanopyPresets[i].name,CfgCanopyPresets[i].col15);
		n++;
	}
	if(cur>=0 && sel==0)
	{
		char text[64];
		snprintf(text,sizeof(text),"Custom (%d,%d,%d)",((cur>>5)&31)*255/31,((cur>>10)&31)*255/31,(cur&31)*255/31);
		CfgComboAdd(IDC_CV_CANOPY,text,cur);
		sel=n;
		n++;
	}
	CfgComboAdd(IDC_CV_CANOPY,"Other...",CFG_CANOPY_OTHER);
	SendDlgItemMessageA(CfgDlg,IDC_CV_CANOPY,CB_SETCURSEL,(WPARAM)sel,0);
	EnableWindow(GetDlgItem(CfgDlg,IDC_CV_CANOPY),TRUE);
	EnableWindow(GetDlgItem(CfgDlg,IDC_CV_CANOPY_LABEL),TRUE);
}

/* Glow color box: As built (its lineup color), then the five glow colors. */
static void CfgFillGlowColors(void)
{
	int a=CfgAircraft,i,sel=0;
	char text[64];
	const char *built=FlyBySettingsGlowColorName(CfgGlowColor(a));
	SendDlgItemMessageA(CfgDlg,IDC_CV_GLOWCOL,CB_RESETCONTENT,0,0);
	if(built==NULL)
	{
		CfgComboAdd(IDC_CV_GLOWCOL,"None",-1);
		SendDlgItemMessageA(CfgDlg,IDC_CV_GLOWCOL,CB_SETCURSEL,0,0);
		return;
	}
	snprintf(text,sizeof(text),"As built (%s)",built);
	CfgComboAdd(IDC_CV_GLOWCOL,text,-1);
	for(i=0; i<CFG_NUM_GLOW; i++)
	{
		CfgComboAdd(IDC_CV_GLOWCOL,FlyBySettingsGlowColorName(CfgGlowColors[i]),CfgGlowColors[i]);
		if(CfgSet.glowTune[a].color==CfgGlowColors[i])
		{
			sel=i+1;
		}
	}
	SendDlgItemMessageA(CfgDlg,IDC_CV_GLOWCOL,CB_SETCURSEL,(WPARAM)sel,0);
}

/* The 8-bit color the picker starts from. */
static COLORREF CfgCol15ToRgb(int col15)
{
	return RGB(((col15>>5)&31)*255/31,((col15>>10)&31)*255/31,(col15&31)*255/31);
}

static int CfgRgbToCol15(COLORREF c)
{
	int r=(GetRValue(c)*31+127)/255,g=(GetGValue(c)*31+127)/255,b=(GetBValue(c)*31+127)/255;
	return (g<<10)|(r<<5)|b;
}

static void CfgReadCanopy(void)
{
	int a=CfgAircraft;
	const FLYBY_CANOPY *c=FlyByCanopyOf(a);
	LRESULT k=SendDlgItemMessageA(CfgDlg,IDC_CV_CANOPY,CB_GETCURSEL,0,0);
	int v=(int)SendDlgItemMessageA(CfgDlg,IDC_CV_CANOPY,CB_GETITEMDATA,(WPARAM)k,0);
	if(c==NULL || k<0)
	{
		return;
	}
	if(v==CFG_CANOPY_OTHER)
	{
		CHOOSECOLORA cc;
		ZeroMemory(&cc,sizeof(cc));
		cc.lStructSize=sizeof(cc);
		cc.hwndOwner=CfgDlg;
		cc.rgbResult=CfgCol15ToRgb(CfgSet.canopy[a]>=0 ? CfgSet.canopy[a] : c->col15);
		cc.lpCustColors=CfgCustomColors;
		cc.Flags=CC_RGBINIT|CC_FULLOPEN;
		if(!ChooseColorA(&cc))
		{
			CfgFillCanopy();   /* cancelled: back to what it was */
			return;
		}
		v=CfgRgbToCol15(cc.rgbResult);
	}
	CfgSet.canopy[a]=(v==c->col15 ? -1 : v);   /* the model's own color = as built */
	CfgRetune(a);
	CfgFillCanopy();
	CfgShowTune();
	CfgDraw();
}

static void CfgReadGlowColor(void)
{
	int a=CfgAircraft;
	LRESULT k=SendDlgItemMessageA(CfgDlg,IDC_CV_GLOWCOL,CB_GETCURSEL,0,0);
	int v=(int)SendDlgItemMessageA(CfgDlg,IDC_CV_GLOWCOL,CB_GETITEMDATA,(WPARAM)k,0);
	FLYBY_GLOW_TUNE *t=&CfgSet.glowTune[a];
	int oldSwing=CfgSwing(a);
	if(k<0 || CfgGlowColor(a)==FLYBY_GLOW_NONE)
	{
		return;
	}
	t->color=(v==CfgGlowColor(a) ? -1 : v);
	/* A swing the user set stays; one left at the default follows the new
	   color's default (red 8.0, the others 3.0). */
	if(t->swing10>=0)
	{
		t->swing10=CfgStore(oldSwing,FlyByGlowDefaultSwing10(CfgEffGlow(a)));
	}
	CfgRetune(a);
	CfgShowTune();
	CfgDraw();
}

/* Include in the flyby, Versions and the maneuver ticks -> controls. */
static void CfgShowFlying(void)
{
	int a=CfgAircraft,j,n=CfgNumModels(a),i,nOn=0;
	HWND lv=GetDlgItem(CfgDlg,IDC_CV_MANEUVERS);

	CheckDlgButton(CfgDlg,IDC_CV_FLIES,CfgSet.aircraft[a]!=0 ? BST_CHECKED : BST_UNCHECKED);

	for(j=0; j<2; j++)
	{
		int id=(j==0 ? IDC_CV_VER1 : IDC_CV_VER2);
		if(n>1)
		{
			SetDlgItemTextA(CfgDlg,id,FlyByAircraft[a].version[j]!=NULL ? FlyByAircraft[a].version[j] : (j==0 ? "Model 1" : "Model 2"));
			CheckDlgButton(CfgDlg,id,FlyBySettingsVersionFlies(&CfgSet,a,j) ? BST_CHECKED : BST_UNCHECKED);
			EnableWindow(GetDlgItem(CfgDlg,id),TRUE);
			ShowWindow(GetDlgItem(CfgDlg,id),SW_SHOW);
		}
		else
		{
			SetDlgItemTextA(CfgDlg,id,(j==0 ? "One model" : ""));
			CheckDlgButton(CfgDlg,id,j==0 ? BST_CHECKED : BST_UNCHECKED);
			EnableWindow(GetDlgItem(CfgDlg,id),FALSE);
			ShowWindow(GetDlgItem(CfgDlg,id),(j==0 ? SW_SHOW : SW_HIDE));
		}
	}
	EnableWindow(GetDlgItem(CfgDlg,IDC_CV_VER_LABEL),n>1);
	CfgFillCanopy();

	CfgFilling=1;
	for(i=0; i<CfgMan.n && i<ListView_GetItemCount(lv); i++)
	{
		int on=!FlyBySettingsManeuverOff(&CfgSet,a,CfgMan.man[i].key);
		ListView_SetCheckState(lv,i,on ? TRUE : FALSE);
		nOn+=on;
	}
	CfgFilling=0;
	CfgSetText(IDC_CV_MAN_NOTE,(nOn==0 ? "None ticked: it flies Straight." : "Unticked ones are never flown."));
	CfgShowCategoryButton();
}

/* The current aircraft's values -> controls. */
static void CfgShowTune(void)
{
	static const int glowIds[]=
	{
		IDC_CV_GROUP,IDC_CV_FLICKER,IDC_CV_GLOWCOL_LABEL,IDC_CV_GLOWCOL,IDC_CV_BLINK_LABEL,IDC_CV_BLINK,IDC_CV_BLINK_VAL,
		IDC_CV_SWING_LABEL,IDC_CV_SWING,IDC_CV_SWING_VAL,IDC_CV_STEPS_LABEL,IDC_CV_STEPS,IDC_CV_STEPS_VAL
	};
	int a=CfgAircraft,i,hasGlow=(CfgGlowColor(a)!=FLYBY_GLOW_NONE),on=CfgFlicker(a);
	char text[64];

	CheckDlgButton(CfgDlg,IDC_CV_FLICKER,(hasGlow && on) ? BST_CHECKED : BST_UNCHECKED);
	CfgFillGlowColors();
	SendDlgItemMessageA(CfgDlg,IDC_CV_BLINK,TBM_SETPOS,TRUE,CfgBlink(a));
	SendDlgItemMessageA(CfgDlg,IDC_CV_SWING,TBM_SETPOS,TRUE,CfgSwing(a));
	SendDlgItemMessageA(CfgDlg,IDC_CV_STEPS,TBM_SETPOS,TRUE,CfgSteps(a));

	snprintf(text,sizeof(text),"%d",CfgBlink(a));
	CfgSetText(IDC_CV_BLINK_VAL,hasGlow ? text : "");
	snprintf(text,sizeof(text),"%d.%d",CfgSwing(a)/10,CfgSwing(a)%10);
	CfgSetText(IDC_CV_SWING_VAL,hasGlow ? text : "");
	snprintf(text,sizeof(text),"%d",CfgSteps(a));
	CfgSetText(IDC_CV_STEPS_VAL,hasGlow ? text : "");

	for(i=0; i<(int)(sizeof(glowIds)/sizeof(glowIds[0])); i++)
	{
		int enable=hasGlow;
		if(glowIds[i]!=IDC_CV_GROUP && glowIds[i]!=IDC_CV_FLICKER && glowIds[i]!=IDC_CV_GLOWCOL_LABEL && glowIds[i]!=IDC_CV_GLOWCOL)
		{
			enable=(hasGlow && on);   /* Blink, swing and steps only matter while it flickers. */
		}
		EnableWindow(GetDlgItem(CfgDlg,glowIds[i]),enable);
	}

	if(!hasGlow)
	{
		CfgSetText(IDC_CV_NOTE,"This aircraft has no exhaust glow.");
	}
	else if(CfgMaster==0)
	{
		CfgSetText(IDC_CV_NOTE,"Exhaust glow flicker is off in Settings: the screensaver draws every glow steady.");
	}
	else
	{
		CfgSetText(IDC_CV_NOTE,"* = has its own values. Blink is in frames (10.7 a second).");
	}
	CfgShowSmoke();
	CfgUpdateListRow(a);
}

static void CfgSelectAircraft(int a)
{
	if(a<0 || FlyByNumAircraft<=a || FLYBY_MAX_AIRCRAFT<=a)
	{
		return;
	}
	CfgAircraft=a;
	CfgSub=0;
	CfgMiss=0;
	CfgFillModels();
	CfgShowFlying();
	CfgShowTune();
	CfgFrame();
	CfgDraw();
}

static void CfgSelectModel(int sub)
{
	if(sub<0 || CfgNumModels(CfgAircraft)<=sub)
	{
		return;
	}
	CfgSub=sub;
	CfgShowSmoke();
	CfgFrame();
	CfgDraw();
}

/* A control changed one of the current aircraft's values. */
static void CfgReadTune(void)
{
	int a=CfgAircraft,col=CfgGlowColor(a);
	FLYBY_GLOW_TUNE *t=&CfgSet.glowTune[a];
	if(col==FLYBY_GLOW_NONE)
	{
		return;
	}
	t->flicker=CfgStore(IsDlgButtonChecked(CfgDlg,IDC_CV_FLICKER)==BST_CHECKED ? 1 : 0,1);
	t->blink=CfgStore((int)SendDlgItemMessageA(CfgDlg,IDC_CV_BLINK,TBM_GETPOS,0,0),FLYBY_GLOW_BLINK);
	t->swing10=CfgStore((int)SendDlgItemMessageA(CfgDlg,IDC_CV_SWING,TBM_GETPOS,0,0),FlyByGlowDefaultSwing10(CfgEffGlow(a)));
	t->steps=CfgStore((int)SendDlgItemMessageA(CfgDlg,IDC_CV_STEPS,TBM_GETPOS,0,0),FLYBY_GLOW_MIN_STEPS);
	CfgRetune(a);
	CfgShowTune();
	CfgDraw();
}

/* Back to the defaults: glow flicker and color, canopy, Versions,
   maneuvers, smoke and vapor (not whether it is in the flyby). */
static void CfgResetTune(int a)
{
	CfgSet.glowTune[a].flicker=-1;
	CfgSet.glowTune[a].blink=-1;
	CfgSet.glowTune[a].swing10=-1;
	CfgSet.glowTune[a].steps=-1;
	CfgSet.glowTune[a].color=-1;
	CfgSet.canopy[a]=-1;
	CfgSet.versions[a]=0;
	CfgSet.noManeuvers[a][0]=0;
	CfgSet.addManeuvers[a][0]=0;
	FlyBySettingsSmokeTuneDefaults(&CfgSet.smokeTune[a]);
	CfgRetune(a);
}

/* A Versions box was clicked: at least one version stays ticked. */
static void CfgReadVersions(int clicked)
{
	int a=CfgAircraft,j,mask=0,all=0;
	for(j=0; j<2; j++)
	{
		if(FlyByAircraft[a].model[j]!=NULL)
		{
			all|=(1<<j);
		}
	}
	if(IsDlgButtonChecked(CfgDlg,IDC_CV_VER1)==BST_CHECKED)
	{
		mask|=1;
	}
	if(IsDlgButtonChecked(CfgDlg,IDC_CV_VER2)==BST_CHECKED)
	{
		mask|=2;
	}
	mask&=all;
	if(mask==0)
	{
		CheckDlgButton(CfgDlg,clicked,BST_CHECKED);   /* the last one can't be unticked */
		MessageBeep(MB_OK);
		return;
	}
	CfgSet.versions[a]=(mask==all ? 0 : mask);
	CfgShowTune();   /* list marker */
}

/* Number of aircraft in the category. */
static int CfgCategoryCount(int category)
{
	int i,n=0;
	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		if(FlyByAircraft[i].category==category)
		{
			n++;
		}
	}
	return n;
}

/* "Apply to all Attack && strike": named for the aircraft's category (9d);
   disabled if it is the only one in it. The same text on the smoke
   group's button (14b). */
static void CfgShowCategoryButton(void)
{
	char txt[96];
	int more=(CfgCategoryCount(FlyByAircraft[CfgAircraft].category)>1);
	const char *p=FlyByCategoryName(FlyByAircraft[CfgAircraft].category);
	size_t n=0;
	BiStrCopy(txt,sizeof(txt),"Apply to all ");
	n=strlen(txt);
	for(; *p!=0 && n+3<sizeof(txt); p++)
	{
		if(*p=='&')
		{
			txt[n++]='&';   /* a plain & on a button */
		}
		txt[n++]=*p;
	}
	txt[n]=0;
	SetDlgItemTextA(CfgDlg,IDC_CV_MAN_APPLY,txt);
	EnableWindow(GetDlgItem(CfgDlg,IDC_CV_MAN_APPLY),more);
	SetDlgItemTextA(CfgDlg,IDC_CV_SMOKE_CAT,txt);
	EnableWindow(GetDlgItem(CfgDlg,IDC_CV_SMOKE_CAT),more);
}

/* Give every aircraft of the current one's category the same maneuver
   ticks (asks first). */
static void CfgApplyToCategory(void)
{
	int a=CfgAircraft,cat=FlyByAircraft[a].category,n=CfgCategoryCount(cat)-1,b,i;
	char msg[256];
	if(n<1)
	{
		return;
	}
	snprintf(msg,sizeof(msg),"Give the other %d %s aircraft the same maneuvers as the %s?",n,FlyByCategoryName(cat),FlyByAircraft[a].name);
	if(MessageBoxA(CfgDlg,msg,"FLYBY2 Configure Aircraft",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)
	{
		return;
	}
	for(b=0; b<FlyByNumAircraft && b<FLYBY_MAX_AIRCRAFT; b++)
	{
		if(b!=a && FlyByAircraft[b].category==cat)
		{
			for(i=0; i<CfgMan.n; i++)
			{
				FlyBySettingsSetManeuverOff(&CfgSet,b,CfgMan.man[i].key,FlyBySettingsManeuverOff(&CfgSet,a,CfgMan.man[i].key));
			}
		}
	}
	CfgFillList();
	CfgShowTune();
}

/* ---- smoke and vapor (Bucket 14b) ---- */

/* Select the item whose data is v (none: the first). */
static void CfgComboSelectData(int id,int v)
{
	int k,n=(int)SendDlgItemMessageA(CfgDlg,id,CB_GETCOUNT,0,0),sel=0;
	for(k=0; k<n; k++)
	{
		if((int)SendDlgItemMessageA(CfgDlg,id,CB_GETITEMDATA,(WPARAM)k,0)==v)
		{
			sel=k;
		}
	}
	SendDlgItemMessageA(CfgDlg,id,CB_SETCURSEL,(WPARAM)sel,0);
}

/* The data of the selected item, or def if none is selected. */
static int CfgComboData(int id,int def)
{
	LRESULT k=SendDlgItemMessageA(CfgDlg,id,CB_GETCURSEL,0,0);
	if(k<0)
	{
		return def;
	}
	return (int)SendDlgItemMessageA(CfgDlg,id,CB_GETITEMDATA,(WPARAM)k,0);
}

/* The Ribbons box: per engine, per engine group, one, as in 1997, with
   the counts of the model shown (smoketable.c). Filled again only when
   another aircraft or model is shown, never while the box is in use. */
static int CfgRibbonsAircraft=-1,CfgRibbonsSub=-1;

static void CfgFillRibbons(void)
{
	const FLYBY_SMOKE_GEOMETRY *g=FlyBySmokeGeometry(CfgAircraft,CfgSub);
	char text[64];
	if(CfgRibbonsAircraft==CfgAircraft && CfgRibbonsSub==CfgSub)
	{
		return;
	}
	CfgRibbonsAircraft=CfgAircraft;
	CfgRibbonsSub=CfgSub;
	SendDlgItemMessageA(CfgDlg,IDC_CV_RIBBONS,CB_RESETCONTENT,0,0);
	if(g!=NULL)
	{
		snprintf(text,sizeof(text),"Per engine (%d)",g->nEngine);
	}
	else
	{
		BiStrCopy(text,sizeof(text),"Per engine");
	}
	CfgComboAdd(IDC_CV_RIBBONS,text,FLYBY_SMOKE_LAYOUT_ENGINES);
	if(g!=NULL)
	{
		snprintf(text,sizeof(text),"Per engine group (%d)",g->nGroup);
	}
	else
	{
		BiStrCopy(text,sizeof(text),"Per engine group");
	}
	CfgComboAdd(IDC_CV_RIBBONS,text,FLYBY_SMOKE_LAYOUT_GROUPS);
	CfgComboAdd(IDC_CV_RIBBONS,"One on the centerline",FLYBY_SMOKE_LAYOUT_ONE);
	CfgComboAdd(IDC_CV_RIBBONS,"As in 1997",FLYBY_SMOKE_LAYOUT_1997);
}

/* Meters in tenths as "5.0 m". */
static void CfgMeters(char *buf,size_t size,long tenths)
{
	snprintf(buf,size,"%ld.%ld m",tenths/10,tenths%10);
}

/* "Smoke begins 5.0 m behind the tail end": what begins d meters behind
   which place; with why, in brackets, when that is further back than the
   asked tenths of a meter. Appended to buf. */
static void CfgBegins(char *buf,size_t size,const char *what,real d,int asked10,const char *place,const char *why)
{
	char meters[32],part[160];
	long d10=(long)floor(d*10.0F+0.5F);
	d10=(d10>0 ? d10 : 0);
	CfgMeters(meters,sizeof(meters),d10);
	snprintf(part,sizeof(part),"%s begins %s behind the %s%s%s%s.",what,meters,place,
	         (d10>asked10 ? " (" : ""),(d10>asked10 ? why : ""),(d10>asked10 ? ")" : ""));
	BiStrAppend(buf,size,part);
}

/* Where the smoke and the vapor of the model shown begin. The values ask
   for a place; a trail never begins inside the model, so it may begin
   further back than asked (FlyBySmokePlanMake, smoke.c): the note gives
   the place the plan has and says when that is not the place asked for.
   Returns 0 if the model's smoke is the 1997 smoke (the values under the
   Ribbons box are not used then). */
static int CfgSmokeNote(char *buf,size_t size)
{
	FLYBY_SMOKE_TUNE t=CfgSmoke(CfgAircraft);
	const FLYBY_SMOKE_GEOMETRY *g=FlyBySmokeGeometry(CfgAircraft,CfgSub);
	const FLYBY_SMOKE_RIBBON *rib;
	FLYBY_SMOKE_PLAN plan;
	int i,n,exhaust=(t.from==FLYBY_SMOKE_FROM_EXHAUST);
	real base;

	FlyBySmokePlanMake(&plan,CfgAircraft,CfgSub,&CfgSet);
	if(g==NULL)
	{
		BiStrCopy(buf,size,"No smoke table entry for this model: its smoke and vapor are as in 1997.");
		return 0;
	}
	if(plan.layout==FLYBY_SMOKE_LAYOUT_1997)
	{
		BiStrCopy(buf,size,"As in 1997: one ribbon and two vapor lines from the middle of the model. The values below are not used.");
		return 0;
	}
	switch(plan.layout)
	{
	case FLYBY_SMOKE_LAYOUT_ONE:
		rib=&g->one;
		n=1;
		break;
	case FLYBY_SMOKE_LAYOUT_GROUPS:
		rib=g->group;
		n=g->nGroup;
		break;
	default:
		rib=g->engine;
		n=g->nEngine;
		break;
	}
	base=(real)g->tail;
	if(exhaust)
	{
		base=(real)rib[0].z;
		for(i=1; i<n; i++)
		{
			base=BiSmaller(base,(real)rib[i].z);   /* the rearmost exhaust */
		}
	}
	buf[0]=0;
	CfgBegins(buf,size,"Smoke",base-plan.start.z,t.gap10,(exhaust ? "exhaust" : "tail end"),"no closer: it would touch the model");
	BiStrAppend(buf,size," ");
	CfgBegins(buf,size,"Vapor",(real)g->tip[2]-plan.vapor.z,t.vaporGap10,"wingtips","no closer");
	return 1;
}

/* The current aircraft's smoke values -> controls. */
static void CfgShowSmoke(void)
{
	static const int ids[]=
	{
		IDC_CV_WIDTH_LABEL,IDC_CV_WIDTH,IDC_CV_GAP_LABEL,IDC_CV_GAP,IDC_CV_GAP_VAL,
		IDC_CV_FROM_LABEL,IDC_CV_FROM,IDC_CV_VGAP_LABEL,IDC_CV_VGAP,IDC_CV_VGAP_VAL
	};
	FLYBY_SMOKE_TUNE t=CfgSmoke(CfgAircraft);
	int i,used;
	char text[256];

	CfgFillRibbons();
	CfgComboSelectData(IDC_CV_RIBBONS,t.layout);
	CfgComboSelectData(IDC_CV_WIDTH,t.width);
	CfgComboSelectData(IDC_CV_FROM,t.from);
	SendDlgItemMessageA(CfgDlg,IDC_CV_GAP,TBM_SETPOS,TRUE,t.gap10);
	SendDlgItemMessageA(CfgDlg,IDC_CV_VGAP,TBM_SETPOS,TRUE,t.vaporGap10);
	CfgMeters(text,sizeof(text),t.gap10);
	CfgSetText(IDC_CV_GAP_VAL,text);
	CfgMeters(text,sizeof(text),t.vaporGap10);
	CfgSetText(IDC_CV_VGAP_VAL,text);
	used=CfgSmokeNote(text,sizeof(text));
	CfgSetText(IDC_CV_SMOKE_NOTE,text);
	for(i=0; i<(int)(sizeof(ids)/sizeof(ids[0])); i++)
	{
		EnableWindow(GetDlgItem(CfgDlg,ids[i]),used);   /* as in 1997: the others are not used */
	}
}

/* A smoke control was used: all of them -> the current aircraft's values
   (a value equal to its default is stored as the default). If a value
   changed, the view shows the smoke from then on. */
static void CfgReadSmoke(void)
{
	FLYBY_SMOKE_TUNE *t=&CfgSet.smokeTune[CfgAircraft],was=*t;
	t->layout=CfgStore(CfgComboData(IDC_CV_RIBBONS,FLYBY_SMOKE_LAYOUT_ENGINES),FLYBY_SMOKE_LAYOUT_ENGINES);
	t->width=CfgStore(CfgComboData(IDC_CV_WIDTH,FLYBY_SMOKE_WIDTH_THIN),FLYBY_SMOKE_WIDTH_THIN);
	t->from=CfgStore(CfgComboData(IDC_CV_FROM,FLYBY_SMOKE_FROM_TAIL),FLYBY_SMOKE_FROM_TAIL);
	t->gap10=CfgStore((int)SendDlgItemMessageA(CfgDlg,IDC_CV_GAP,TBM_GETPOS,0,0),FLYBY_SMOKE_DEFAULT_GAP10);
	t->vaporGap10=CfgStore((int)SendDlgItemMessageA(CfgDlg,IDC_CV_VGAP,TBM_GETPOS,0,0),FLYBY_SMOKE_DEFAULT_VAPOR_GAP10);
	if((was.layout!=t->layout || was.width!=t->width || was.from!=t->from || was.gap10!=t->gap10 || was.vaporGap10!=t->vaporGap10) &&
	   !CfgSmokeShown())
	{
		CheckDlgButton(CfgDlg,IDC_CV_SMOKE_SHOW,BST_CHECKED);
		CfgFrame();
	}
	CfgShowSmoke();
	CfgUpdateListRow(CfgAircraft);
	CfgDraw();
}

/* Give the other aircraft (all, or those of the current one's category)
   the same smoke and vapor values (asks first). Each keeps its own
   engines and wingtips (the smoke table). */
static void CfgApplySmoke(int sameCategory)
{
	int a=CfgAircraft,cat=FlyByAircraft[a].category,b,n=0;
	char msg[256];
	for(b=0; b<FlyByNumAircraft && b<FLYBY_MAX_AIRCRAFT; b++)
	{
		if(b!=a && (sameCategory==0 || FlyByAircraft[b].category==cat))
		{
			n++;
		}
	}
	if(n<1)
	{
		return;
	}
	if(sameCategory!=0)
	{
		snprintf(msg,sizeof(msg),"Give the other %d %s aircraft the same smoke and vapor as the %s?",n,FlyByCategoryName(cat),FlyByAircraft[a].name);
	}
	else
	{
		snprintf(msg,sizeof(msg),"Give the other %d aircraft the same smoke and vapor as the %s?",n,FlyByAircraft[a].name);
	}
	if(MessageBoxA(CfgDlg,msg,"FLYBY2 Configure Aircraft",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)
	{
		return;
	}
	for(b=0; b<FlyByNumAircraft && b<FLYBY_MAX_AIRCRAFT; b++)
	{
		if(b!=a && (sameCategory==0 || FlyByAircraft[b].category==cat))
		{
			CfgSet.smokeTune[b]=CfgSet.smokeTune[a];
		}
	}
	CfgFillList();
	CfgShowTune();
}

/* A maneuver tick changed. */
static void CfgReadManeuver(int i)
{
	HWND lv=GetDlgItem(CfgDlg,IDC_CV_MANEUVERS);
	if(i<0 || CfgMan.n<=i)
	{
		return;
	}
	FlyBySettingsSetManeuverOff(&CfgSet,CfgAircraft,CfgMan.man[i].key,ListView_GetCheckState(lv,i) ? 0 : 1);
	CfgShowFlying();
	CfgShowTune();
}

/* The maneuver names, one checkbox row each (same style as the Settings
   aircraft list): the built-in ones and yours (12f), hidden ones marked. */
static void CfgFillManeuvers(void)
{
	HWND lv=GetDlgItem(CfgDlg,IDC_CV_MANEUVERS);
	RECT rc;
	LVCOLUMNA col;
	int i;

	CfgFilling=1;
	ListView_SetExtendedListViewStyle(lv,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT);
	GetClientRect(lv,&rc);
	ZeroMemory(&col,sizeof(col));
	col.mask=LVCF_WIDTH;
	col.cx=rc.right-rc.left-GetSystemMetrics(SM_CXVSCROLL);
	SendMessageA(lv,LVM_INSERTCOLUMNA,0,(LPARAM)&col);
	FlyByManeuverLayerRead(&CfgMan,&CfgSet,NULL);
	for(i=0; i<CfgMan.n; i++)
	{
		LVITEMA item;
		char name[MT_NAME_LEN+16];
		snprintf(name,sizeof(name),"%s%s",CfgMan.man[i].name,(CfgMan.man[i].show ? "" : "  (hidden)"));
		ZeroMemory(&item,sizeof(item));
		item.mask=LVIF_TEXT;
		item.iItem=i;
		item.pszText=name;
		SendMessageA(lv,LVM_INSERTITEMA,0,(LPARAM)&item);
	}
	CfgFilling=0;
}

static void CfgInitControls(void)
{
	static const char * const presets[]={"3/4 view","Front","Rear","Left side","Right side","Top","Below"};
	int i;
	char text[32];

	SendDlgItemMessageA(CfgDlg,IDC_CV_BLINK,TBM_SETRANGE,FALSE,MAKELPARAM(1,FLYBY_GLOW_TUNE_MAX_BLINK));
	SendDlgItemMessageA(CfgDlg,IDC_CV_SWING,TBM_SETRANGE,FALSE,MAKELPARAM(0,FLYBY_GLOW_TUNE_MAX_SWING10));
	SendDlgItemMessageA(CfgDlg,IDC_CV_SWING,TBM_SETLINESIZE,0,1);
	SendDlgItemMessageA(CfgDlg,IDC_CV_SWING,TBM_SETPAGESIZE,0,10);
	SendDlgItemMessageA(CfgDlg,IDC_CV_SWING,TBM_SETTICFREQ,10,0);
	SendDlgItemMessageA(CfgDlg,IDC_CV_STEPS,TBM_SETRANGE,FALSE,MAKELPARAM(1,FLYBY_GLOW_TUNE_MAX_STEPS));

	/* Smoke and vapor (14b): the gaps 0 to 50 m in tenths (arrow keys
	   0.1 m, Page Up / Down 1 m, a tick every 5 m); the boxes. */
	for(i=0; i<2; i++)
	{
		int id=(i==0 ? IDC_CV_GAP : IDC_CV_VGAP);
		SendDlgItemMessageA(CfgDlg,id,TBM_SETRANGE,FALSE,MAKELPARAM(0,FLYBY_SMOKE_MAX_GAP10));
		SendDlgItemMessageA(CfgDlg,id,TBM_SETLINESIZE,0,1);
		SendDlgItemMessageA(CfgDlg,id,TBM_SETPAGESIZE,0,10);
		SendDlgItemMessageA(CfgDlg,id,TBM_SETTICFREQ,50,0);
	}
	CfgComboAdd(IDC_CV_WIDTH,"Thin",FLYBY_SMOKE_WIDTH_THIN);
	CfgComboAdd(IDC_CV_WIDTH,"Engines, then +10 m",FLYBY_SMOKE_WIDTH_ENGINES);
	CfgComboAdd(IDC_CV_WIDTH,"Engines, 10 m at most",FLYBY_SMOKE_WIDTH_ENGINES_MAX10);
	CfgComboAdd(IDC_CV_FROM,"The tail end",FLYBY_SMOKE_FROM_TAIL);
	CfgComboAdd(IDC_CV_FROM,"The exhaust",FLYBY_SMOKE_FROM_EXHAUST);

	for(i=0; i<(int)(sizeof(presets)/sizeof(presets[0])); i++)
	{
		SendDlgItemMessageA(CfgDlg,IDC_CV_PRESET,CB_ADDSTRING,0,(LPARAM)presets[i]);
	}
	SendDlgItemMessageA(CfgDlg,IDC_CV_PRESET,CB_SETCURSEL,0,0);
	for(i=0; i<CFG_NUM_DISTANCES; i++)
	{
		if(CfgDistances[i]==0)
		{
			BiStrCopy(text,sizeof(text),"Fit");
		}
		else
		{
			snprintf(text,sizeof(text),"%d m",CfgDistances[i]);
		}
		SendDlgItemMessageA(CfgDlg,IDC_CV_DISTANCE,CB_ADDSTRING,0,(LPARAM)text);
	}
	SendDlgItemMessageA(CfgDlg,IDC_CV_DISTANCE,CB_SETCURSEL,0,0);
	CfgFillManeuvers();
	CfgFillList();
}

/* Timer: the glow's shade, the sweep and the timed messages. */
static void CfgTick(void)
{
	int redraw=0;
	CFG_MODEL *m=CfgCurrent();
	DWORD now=GetTickCount();
	if(m!=NULL && m->glow.n>0 && FlyByGlowPhaseOf(&m->glow)!=CfgPhase)
	{
		redraw=1;
	}
	if(IsDlgButtonChecked(CfgDlg,IDC_CV_SWEEP)==BST_CHECKED && ViewInputDragging(&CfgInput)!=BI_TRUE)
	{
		DWORD dt=now-CfgSweepLast;
		long turn=(long)((dt*0x10000UL)/CFG_SWEEP_MSEC);
		if(turn>0)
		{
			CfgCam.h=((CfgCam.h+turn+0x8000)&0xffff)-0x8000;
			CfgSweepLast+=(DWORD)((unsigned long)turn*CFG_SWEEP_MSEC/0x10000UL);
			redraw=1;
		}
	}
	else
	{
		CfgSweepLast=now;
	}
	if(CfgMiss>0 || CfgCam.showPivot>0)
	{
		redraw=1;
	}
	if(ViewInputDragging(&CfgInput)!=BI_TRUE && CfgCam.showPivot<0)
	{
		CfgCam.showPivot=0;   /* One more frame to remove the drag marker. */
		redraw=1;
	}
	if(redraw)
	{
		CfgDraw();
	}
}

static INT_PTR CALLBACK CfgDialogProc(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
	switch(msg)
	{
	case WM_INITDIALOG:
		CfgDlg=w;
		CfgView=GetDlgItem(w,IDC_CV_VIEW);
		ViewInputInit(&CfgInput);
		ZeroMemory(&CfgCam,sizeof(CfgCam));
		CfgCam.ortho=BI_OFF;
		CfgCam.edges=BI_OFF;
		CfgCam.help=BI_OFF;
		CfgCam.glow=BI_ON;     /* The preview always shows the aircraft's own flicker. */
		CfgCam.compact=BI_ON;
		CfgCam.h=-0x6000;
		CfgCam.p=-0x0c00;
		FlyByInitRenderer();
		CfgSmokeOpen();
		CfgRibbonsAircraft=-1;   /* a new window: its Ribbons box is empty */
		if(CfgView!=NULL)
		{
			BiOpenWindowForScreenSaver(CfgView);
			CfgDeviceOpen=1;
		}
		CfgInitControls();
		CfgLayoutInit(w);
		CfgOpenSize(w,GetWindow(w,GW_OWNER));   /* WM_SIZE lays it out and redraws */
		CfgSelectAircraft(CfgAircraft);
		CfgSweepLast=GetTickCount();
		SetTimer(w,CFG_TIMER,CFG_TIMER_MSEC,NULL);
		return TRUE;

	case WM_SIZE:
		if(CfgNumChild>0 && wp!=SIZE_MINIMIZED)
		{
			CfgLayout(w);
		}
		return TRUE;

	case WM_GETMINMAXINFO:
		if(CfgMinTrack.x>0)
		{
			MINMAXINFO *mm=(MINMAXINFO *)lp;
			mm->ptMinTrackSize=CfgMinTrack;
		}
		return TRUE;

	case WM_TIMER:
		if(wp==CFG_TIMER)
		{
			CfgTick();
		}
		return TRUE;

	case WM_HSCROLL:
		if((HWND)lp==GetDlgItem(w,IDC_CV_BLINK) || (HWND)lp==GetDlgItem(w,IDC_CV_SWING) || (HWND)lp==GetDlgItem(w,IDC_CV_STEPS))
		{
			CfgReadTune();
		}
		else if((HWND)lp==GetDlgItem(w,IDC_CV_GAP) || (HWND)lp==GetDlgItem(w,IDC_CV_VGAP))
		{
			CfgReadSmoke();
		}
		return TRUE;

	case WM_NOTIFY:
		{
			const NMLISTVIEW *nm=(const NMLISTVIEW *)lp;
			if(nm->hdr.idFrom==IDC_CV_MANEUVERS && nm->hdr.code==LVN_ITEMCHANGED && CfgFilling==0 &&
			   (nm->uChanged&LVIF_STATE)!=0 && ((nm->uNewState^nm->uOldState)&LVIS_STATEIMAGEMASK)!=0)
			{
				CfgReadManeuver(nm->iItem);
			}
		}
		return TRUE;

	case WM_COMMAND:
		switch(LOWORD(wp))
		{
		case IDC_CV_CANOPY:
			if(HIWORD(wp)==CBN_SELCHANGE)
			{
				CfgReadCanopy();
			}
			return TRUE;
		case IDC_CV_GLOWCOL:
			if(HIWORD(wp)==CBN_SELCHANGE)
			{
				CfgReadGlowColor();
			}
			return TRUE;
		case IDC_CV_FLIES:
			CfgSet.aircraft[CfgAircraft]=(IsDlgButtonChecked(w,IDC_CV_FLIES)==BST_CHECKED ? 1 : 0);
			CfgUpdateListRow(CfgAircraft);
			return TRUE;
		case IDC_CV_VER1:
		case IDC_CV_VER2:
			CfgReadVersions(LOWORD(wp));
			return TRUE;
		case IDC_CV_LIST:
			if(HIWORD(wp)==LBN_SELCHANGE)
			{
				CfgSelectAircraft((int)SendDlgItemMessageA(w,IDC_CV_LIST,LB_GETCURSEL,0,0));
			}
			return TRUE;
		case IDC_CV_MODEL:
			if(HIWORD(wp)==CBN_SELCHANGE)
			{
				CfgSelectModel((int)SendDlgItemMessageA(w,IDC_CV_MODEL,CB_GETCURSEL,0,0));
			}
			return TRUE;
		case IDC_CV_FLICKER:
			CfgReadTune();
			return TRUE;
		case IDC_CV_MAN_APPLY:
			CfgApplyToCategory();
			return TRUE;
		case IDC_CV_RIBBONS:
		case IDC_CV_WIDTH:
		case IDC_CV_FROM:
			if(HIWORD(wp)==CBN_SELCHANGE)
			{
				CfgReadSmoke();
			}
			return TRUE;
		case IDC_CV_SMOKE_SHOW:
			CfgFrame();   /* with the smoke: the aircraft and the start of its trails; without: the aircraft */
			CfgDraw();
			return TRUE;
		case IDC_CV_SMOKE_ALL:
			CfgApplySmoke(0);
			return TRUE;
		case IDC_CV_SMOKE_CAT:
			CfgApplySmoke(1);
			return TRUE;
		case IDC_CV_RESET:
			CfgResetTune(CfgAircraft);
			CfgShowFlying();
			CfgShowTune();
			CfgDraw();
			return TRUE;
		case IDC_CV_RESET_ALL:
			if(MessageBoxA(w,"Put every aircraft back to the defaults (every version, every maneuver, canopy and glow as built, the normal glow flicker, the normal smoke and vapor)?\n"
			                 "Which aircraft are in the flyby is not changed.","FLYBY2 Configure Aircraft",
			               MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES)
			{
				int i;
				for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
				{
					CfgResetTune(i);
				}
				CfgFillList();
				CfgShowFlying();
				CfgShowTune();
				CfgDraw();
			}
			return TRUE;
		case IDC_CV_PRESET:
			if(HIWORD(wp)==CBN_SELCHANGE)
			{
				CfgStopSweep();
				CfgApplyPreset((int)SendDlgItemMessageA(w,IDC_CV_PRESET,CB_GETCURSEL,0,0));
				CfgDraw();
			}
			return TRUE;
		case IDC_CV_DISTANCE:
			if(HIWORD(wp)==CBN_SELCHANGE)
			{
				CfgApplyDistance();
				CfgDraw();
			}
			return TRUE;
		case IDC_CV_SWEEP:
			CfgSweepLast=GetTickCount();
			return TRUE;
		case IDOK:
			EndDialog(w,1);
			return TRUE;
		case IDCANCEL:
			EndDialog(w,0);
			return TRUE;
		}
		break;

	case WM_DESTROY:
		KillTimer(w,CFG_TIMER);
		if(CfgDeviceOpen!=0)
		{
			BiCloseWindow();
			CfgDeviceOpen=0;
		}
		CfgFreeModels();
		CfgSmokeClose();
		CfgNumChild=0;
		CfgMinTrack.x=0;
		CfgMinTrack.y=0;
		CfgDlg=NULL;
		CfgView=NULL;
		return TRUE;
	}
	return FALSE;
}

int FlyByConfigureAircraft(HWND owner,FLYBY_SETTINGS *s,int glowMaster)
{
	INT_PTR r;
	CfgSet=*s;   /* the Settings dialog's values, including its aircraft ticks */
	CfgMaster=(glowMaster!=0);
	if(CfgAircraft<0 || FlyByNumAircraft<=CfgAircraft)
	{
		CfgAircraft=0;
	}
	FlyByConfiguratorRegister(GetModuleHandleA(NULL));
	r=DialogBoxParamA(GetModuleHandleA(NULL),MAKEINTRESOURCEA(FLYBY_DLG_AIRCRAFT),owner,CfgDialogProc,0);
	if(r==1)
	{
		memcpy(s->aircraft,CfgSet.aircraft,sizeof(s->aircraft));
		memcpy(s->versions,CfgSet.versions,sizeof(s->versions));
		memcpy(s->canopy,CfgSet.canopy,sizeof(s->canopy));
		memcpy(s->noManeuvers,CfgSet.noManeuvers,sizeof(s->noManeuvers));
		memcpy(s->addManeuvers,CfgSet.addManeuvers,sizeof(s->addManeuvers));
		memcpy(s->glowTune,CfgSet.glowTune,sizeof(s->glowTune));
		memcpy(s->smokeTune,CfgSet.smokeTune,sizeof(s->smokeTune));
		return 1;
	}
	return 0;
}

#endif /* FLYBY_NO_CONFIGURATOR */
