/* Maneuver editor window of the Flight Path Viewer (see editor.h). */

#include <windows.h>
#include <commdlg.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <impulse.h>

#include "maneuver.h"
#include "flown.h"
#include "mantable.h"
#include "scenelayer.h"
#include "editor.h"
#include <bistr.h>

/***************************************************************************/

/* One undo step: the maneuvers or the scenes as they were. */
typedef struct
{
	int scenes;                /* BI_TRUE: the scenes; BI_FALSE: the maneuvers */
	MTLIST *list;
	int nScene;
	FLYBY_SCENEEDIT *scene;    /* nScene of them */
	int cur;
	int sel;
	int air;
} EDSNAP;

#define ED_MAX_UNDO 60

static MTLIST Doc;            /* Being edited */
static MTLIST SavedDoc;       /* As in the file (settings mode: as it came in) */
static MTLIST Compiled;       /* As built into the programs */

/* Settings mode (12f-2, the screensaver's "Edit maneuvers..."): the
   table is the built-in one with your changes over it (manlayer.h).
   Built-in maneuvers can be changed or hidden but not deleted, and
   "Restore shipped" puts one back as built; your own can be deleted.
   OK and Cancel replace Save and Reload; the host keeps the result. */
static int EdSettings=BI_FALSE;

/* Scenes (10c-3, settings mode): a second list behind the Maneuvers /
   Scenes switch. Built-in scenes can be changed or hidden but not deleted,
   "Restore" puts one back as built; your own can be deleted. Every change
   leaves the scenes sound (FlyBySceneEditCheck), so OK can always write
   them. */
static int HaveScenes=BI_FALSE;      /* the switch is there */
static int Mode=ED_MODE_MANEUVERS;   /* which list the window shows */
static FLYBY_SCENELIST SDoc;         /* Being edited */
static FLYBY_SCENELIST SSaved;       /* As it came in */
static FLYBY_SCENELAYER_INFO SLayer; /* The sections that couldn't be read: KEYs a new scene must not take */
static int SCur=0;                   /* Scene */
static int SAir=0;                   /* Its aircraft whose steps are listed */
static int SSel=-1;                  /* Step of that aircraft, -1: none */
static FLYBY_SCENE_DEF SDef;         /* The current scene as the flight code takes it */

static void (*Done)(int ok)=NULL;
static char WhereText[BI_PATH_LEN+64]="";
static int Cur=0;
static int Sel=-1;
static char TablePath[BI_PATH_LEN]="";
static char LoadNote[BI_PATH_LEN+128]="";
static void (*Notify)(int flags)=NULL;

static EDSNAP *UndoBuf[ED_MAX_UNDO];
static int nUndo=0;
static EDSNAP *RedoBuf[ED_MAX_UNDO];
static int nRedo=0;
static int TypingField=0;     /* Field whose typing is merged into one undo step */

static HWND EdWnd=NULL;
static HFONT EdFont=NULL;
static int Updating=BI_FALSE; /* Setting control text from code: ignore EN_CHANGE */
static int InfoIsError=BI_FALSE;

/* The scene side (further down). */
static FLYBY_SCENE_STEP *SceneStep(void);
static void SceneMakeDef(void);
static void SceneRefreshAll(void);
static void SceneUpdateFields(void);
static void SceneUpdateButtons(void);
static void SceneUpdateInfo(void);
static void SceneUpdateStepLine(int i);
static void ScenePickStep(int i);
static void SceneAddStep(void);
static void SceneDeleteStep(void);
static void SceneMoveStep(int d);
static void SceneTypeChanged(void);
static int  SceneAmountTyped(void);
static void EnterMode(int mode);

enum
{
	IDC_MANLIST=101,
	IDC_NEW,
	IDC_COPY,
	IDC_DELMAN,
	IDC_RESTORE,
	IDC_NAMELABEL,
	IDC_NAME,
	IDC_KEY,
	IDC_STEPSLABEL,
	IDC_STEPLIST,
	IDC_ADD,
	IDC_DELSTEP,
	IDC_STEPUP,
	IDC_STEPDOWN,
	IDC_TYPELABEL,
	IDC_TYPE,
	IDC_AMOUNTLABEL,
	IDC_AMOUNT,
	IDC_AMOUNTUNIT,
	IDC_UNITS,
	IDC_UNITSUNIT,
	IDC_INFO,
	IDC_FIT,
	IDC_UNDO,
	IDC_REDO,
	IDC_SAVE,
	IDC_RELOAD,
	IDC_STATUS,
	IDC_PATH,
	IDC_MANLABEL,
	IDC_HEIGHTLABEL,
	IDC_HEIGHT,
	IDC_HEIGHTUNIT,
	IDC_RATELABEL,
	IDC_RATE,
	IDC_RATEUNIT,
	IDC_BSIZELABEL,
	IDC_BSIZE,
	IDC_BSIZEUNIT,
	IDC_SHOW,
	IDC_RESTORE_SHIPPED,
	IDC_OKBTN,
	IDC_CANCELBTN,

	/* The switch and the scene controls (10c-3) */
	IDC_MODE_MAN,
	IDC_MODE_SCENE,
	IDC_SC_LABEL,
	IDC_SC_LIST,
	IDC_SC_NEW,
	IDC_SC_COPY,
	IDC_SC_DEL,
	IDC_SC_RESTORE,
	IDC_SC_NAMELABEL,
	IDC_SC_NAME,
	IDC_SC_KEY,
	IDC_SC_STARTLABEL,
	IDC_SC_START,
	IDC_SC_STARTUNIT,
	IDC_SC_DIST,
	IDC_SC_DISTUNIT,
	IDC_SC_CAMLABEL,
	IDC_SC_CAMERA,
	IDC_SC_SHOW,
	IDC_SC_AIRLABEL,
	IDC_SC_AIR1,
	IDC_SC_AIR2,
	IDC_SC_AIR3,
	IDC_SC_ADDAIR,
	IDC_SC_DELAIR,
	IDC_SC_FLIESLABEL,
	IDC_SC_FLIES,
	IDC_SC_VERSION,
	IDC_SC_ROLELABEL,
	IDC_SC_ROLE,
	IDC_SC_SMOKE,
	IDC_SC_ENDS,
	IDC_SC_PLACELABEL,
	IDC_SC_BACK,
	IDC_SC_BACKUNIT,
	IDC_SC_RIGHT,
	IDC_SC_RIGHTUNIT,
	IDC_SC_UP,
	IDC_SC_UPUNIT,
	IDC_SC_LEADNOTE,
	IDC_SC_HDGLABEL,
	IDC_SC_HDG,
	IDC_SC_HDGUNIT,
	IDC_SC_WHOLABEL,
	IDC_SC_WHO,
	IDC_SC_ALABEL,
	IDC_SC_A,
	IDC_SC_BLABEL,
	IDC_SC_B,
	IDC_SC_CLABEL,
	IDC_SC_C,
	IDC_SC_ABCUNIT,
	IDC_SC_SECLABEL,
	IDC_SC_SEC,
	IDC_SC_SECUNIT,
	IDC_ED_END
};

#define ED_CLIENT_W ED_CLIENT_WIDTH

/* Heights of the lists when the screen has room (the window's height
   follows from the controls: nothing is cut off at its bottom). */
#define ED_LIST_H        120    /* the maneuvers */
#define ED_STEPS_H       190    /* a maneuver's steps */
#define ED_LIST_H_MIN     60
#define ED_STEPS_H_MIN    80
#define ED_SCENES_H       68    /* the scenes */
#define ED_SCENES_H_MIN   36
#define ED_SCSTEPS_H_MIN  52    /* an aircraft's steps */

/* Step types in the Type list. */
#define ED_NTYPE 21
static const char *TypeName[ED_NTYPE]=
{
	"Ahead (straight, no smoke)",
	"Pitch up (smoke)",
	"Pitch down (smoke)",
	"Roll left (vapor)",
	"Roll right (vapor)",
	"Turn left (smoke)",
	"Turn right (smoke)",
	"Yaw left (smoke)",
	"Yaw right (smoke)",
	"Barrel roll left (smoke)",
	"Barrel roll right (smoke)",
	"Hammerhead, pivot left (smoke)",
	"Hammerhead, pivot right (smoke)",
	"Falling leaf, left first (smoke)",
	"Falling leaf, right first (smoke)",
	"Cobra, nose up past vertical (smoke)",
	"Cobra spin, nose swings left (smoke)",
	"Cobra spin, nose swings right (smoke)",
	"Split-throttle pirouette, left idle (smoke)",
	"Split-throttle pirouette, right idle (smoke)",
	"Kvochur's bell (smoke)"
};

/* Scenes: three more, after those. */
#define ED_TYPE_SPEED   (ED_NTYPE)
#define ED_TYPE_FOLLOW  (ED_NTYPE+1)
#define ED_TYPE_FORM    (ED_NTYPE+2)
#define ED_NSCENETYPE   3
static const char *SceneTypeName[ED_NSCENETYPE]=
{
	"Speed: hold another speed from here on",
	"Follow another aircraft",
	"Formation on another aircraft"
};

static int TypeIndex(const FLYBY_STEP *s)
{
	int neg=(s->sgn<0);
	switch(s->op)
	{
	case FLYBY_STEP_PITCH:      return 1+neg;
	case FLYBY_STEP_BANK:       return 3+neg;
	case FLYBY_STEP_TURN:       return 5+neg;
	case FLYBY_STEP_YAW:        return 7+neg;
	case FLYBY_STEP_BARREL:     return 9+neg;
	case FLYBY_STEP_HAMMERHEAD: return 11+neg;
	case FLYBY_STEP_LEAF:       return 13+neg;
	case FLYBY_STEP_COBRA:      return 15;
	case FLYBY_STEP_CSPIN:      return 16+neg;
	case FLYBY_STEP_PIROUETTE:  return 18+neg;
	case FLYBY_STEP_BELL:       return 20;
	}
	return 0;
}

static int HasAngle(int op)
{
	return (op!=FLYBY_STEP_AHEAD && op!=FLYBY_STEP_HAMMERHEAD && op!=FLYBY_STEP_LEAF);
}

/* Steps whose Amount box holds dist (meters, or swings) rather than an angle. */
static int AmountIsDist(int op)
{
	return (op==FLYBY_STEP_AHEAD || op==FLYBY_STEP_HAMMERHEAD || op==FLYBY_STEP_LEAF);
}

/* Steps with a Size box (BELL: meters it slides back). */
static int HasSize(int op)
{
	return (op==FLYBY_STEP_BARREL || op==FLYBY_STEP_LEAF || op==FLYBY_STEP_BELL);
}

/* Steps whose angle has its own limits (and shows to 4 digits). */
static int LimitedAngle(int op,double *lo,double *hi)
{
	switch(op)
	{
	case FLYBY_STEP_COBRA:
	case FLYBY_STEP_CSPIN:     *lo=FLYBY_MIN_COBRA_DEG; *hi=FLYBY_MAX_COBRA_DEG; return BI_TRUE;
	case FLYBY_STEP_PIROUETTE: *lo=FLYBY_MIN_PIRO_DEG;  *hi=FLYBY_MAX_PIRO_DEG;  return BI_TRUE;
	case FLYBY_STEP_BELL:      *lo=FLYBY_MIN_BELL_DEG;  *hi=FLYBY_MAX_BELL_DEG;  return BI_TRUE;
	}
	return BI_FALSE;
}

static void SetType(FLYBY_STEP *s,int idx)
{
	static const int opOf[ED_NTYPE]=
	{
		FLYBY_STEP_AHEAD,
		FLYBY_STEP_PITCH,FLYBY_STEP_PITCH,
		FLYBY_STEP_BANK,FLYBY_STEP_BANK,
		FLYBY_STEP_TURN,FLYBY_STEP_TURN,
		FLYBY_STEP_YAW,FLYBY_STEP_YAW,
		FLYBY_STEP_BARREL,FLYBY_STEP_BARREL,
		FLYBY_STEP_HAMMERHEAD,FLYBY_STEP_HAMMERHEAD,
		FLYBY_STEP_LEAF,FLYBY_STEP_LEAF,
		FLYBY_STEP_COBRA,
		FLYBY_STEP_CSPIN,FLYBY_STEP_CSPIN,
		FLYBY_STEP_PIROUETTE,FLYBY_STEP_PIROUETTE,
		FLYBY_STEP_BELL
	};
	int op,oldOp=s->op;
	if(idx<0 || idx>=ED_NTYPE)
	{
		return;
	}
	op=opOf[idx];
	{
		/* sign of each type in TypeName order (the cobra has none, so not by parity) */
		static const int sgnOf[ED_NTYPE]={0, 1,-1, 1,-1, 1,-1, 1,-1, 1,-1, 1,-1, 1,-1, 1, 1,-1, 1,-1, 1};
		s->sgn=sgnOf[idx];
	}
	if(op==oldOp)
	{
		return;
	}
	s->op=op;
	s->rate=0.0F;    /* each kind has its own normal rate */
	s->size=0.0F;
	switch(op)
	{
	case FLYBY_STEP_AHEAD:
		s->dist=300.0F;
		s->angle=0;
		break;
	case FLYBY_STEP_HAMMERHEAD:
		s->dist=FLYBY_DEFAULT_HAMMER_DIST;
		s->angle=0;
		break;
	case FLYBY_STEP_LEAF:
		s->dist=(real)FLYBY_DEFAULT_LEAF_SWINGS;
		s->size=FLYBY_DEFAULT_LEAF_SIZE;
		s->angle=0;
		break;
	case FLYBY_STEP_COBRA:
		s->dist=0.0F;
		s->angle=(long)(FLYBY_DEFAULT_COBRA_DEG*65536.0F/360.0F+0.5F);
		break;
	case FLYBY_STEP_CSPIN:
		s->dist=0.0F;
		s->size=0.0F;
		s->angle=(long)(FLYBY_DEFAULT_CSPIN_DEG*65536.0F/360.0F+0.5F);
		break;
	case FLYBY_STEP_PIROUETTE:
		s->dist=0.0F;
		s->angle=(long)(FLYBY_DEFAULT_PIRO_DEG*65536.0F/360.0F+0.5F);
		break;
	case FLYBY_STEP_BELL:
		s->dist=0.0F;
		s->size=FLYBY_DEFAULT_BELL_SLIDE;
		s->angle=(long)(FLYBY_DEFAULT_BELL_DEG*65536.0F/360.0F+0.5F);
		break;
	default:
		s->dist=0.0F;
		if(HasAngle(oldOp)!=BI_TRUE)
		{
			s->angle=((op==FLYBY_STEP_BANK || op==FLYBY_STEP_BARREL) ? 65536 : 16384);
		}
		if(op==FLYBY_STEP_BARREL)
		{
			s->size=FLYBY_DEFAULT_BARREL_SIZE;
		}
		break;
	}
}

/***************************************************************************/
/* Undo */

static void FreeSnap(EDSNAP *s)
{
	if(s!=NULL)
	{
		free(s->list);
		free(s->scene);
		free(s);
	}
}

/* scenes: BI_TRUE = the scenes as they are now, BI_FALSE = the maneuvers. */
static EDSNAP *MakeSnapOf(int scenes)
{
	EDSNAP *s=(EDSNAP *)calloc(1,sizeof(EDSNAP));
	if(s==NULL)
	{
		return NULL;
	}
	s->scenes=scenes;
	if(scenes==BI_TRUE)
	{
		int i;
		s->scene=(FLYBY_SCENEEDIT *)malloc(sizeof(FLYBY_SCENEEDIT)*(size_t)(SDoc.n>0 ? SDoc.n : 1));
		if(s->scene==NULL)
		{
			free(s);
			return NULL;
		}
		s->nScene=SDoc.n;
		for(i=0; i<SDoc.n; i++)
		{
			s->scene[i]=SDoc.scene[i];
		}
		s->cur=SCur;
		s->sel=SSel;
		s->air=SAir;
	}
	else
	{
		s->list=(MTLIST *)malloc(sizeof(MTLIST));
		if(s->list==NULL)
		{
			free(s);
			return NULL;
		}
		*s->list=Doc;
		s->cur=Cur;
		s->sel=Sel;
	}
	return s;
}

static EDSNAP *MakeSnap(void)
{
	return MakeSnapOf(Mode==ED_MODE_SCENES ? BI_TRUE : BI_FALSE);
}

static void PushSnap(EDSNAP **buf,int *n,EDSNAP *s)
{
	if(s==NULL)
	{
		return;
	}
	if(*n>=ED_MAX_UNDO)
	{
		int i;
		FreeSnap(buf[0]);
		for(i=0; i<ED_MAX_UNDO-1; i++)
		{
			buf[i]=buf[i+1];
		}
		(*n)--;
	}
	buf[(*n)++]=s;
}

static void ClearRedo(void)
{
	while(nRedo>0)
	{
		FreeSnap(RedoBuf[--nRedo]);
	}
}

/* Call before every change to Doc (or, with the scenes showing, to SDoc).
   field: typing field id (0 = not typing). */
static void BeginEdit(int field)
{
	if(field!=0 && field==TypingField)
	{
		return;   /* still typing in the same field: one undo step */
	}
	TypingField=field;
	PushSnap(UndoBuf,&nUndo,MakeSnap());
	ClearRedo();
}

/***************************************************************************/
/* Controls */

static HWND Ctl(int id)
{
	return GetDlgItem(EdWnd,id);
}

static void SetCtlText(int id,const char *txt)
{
	Updating=BI_TRUE;
	SetWindowTextA(Ctl(id),txt);
	Updating=BI_FALSE;
}

static void StepLine(char *buf,int size,int i,const FLYBY_STEP *s)
{
	char txt[96];
	MtStepText(txt,sizeof(txt),s);
	snprintf(buf,size,"%2d   %s",i+1,txt);
}

/* The built-in version of a maneuver, or NULL (one of yours). */
static const MTMAN *Shipped(const char *key)
{
	int i;
	for(i=0; i<Compiled.n; i++)
	{
		if(strcmp(Compiled.man[i].key,key)==0)
		{
			return &Compiled.man[i];
		}
	}
	return NULL;
}

static int SameMan(const MTMAN *a,const MTMAN *b)
{
	int i;
	if(strcmp(a->name,b->name)!=0 || a->startHeight!=b->startHeight ||
	   (a->show!=0)!=(b->show!=0) || a->nStep!=b->nStep)
	{
		return BI_FALSE;
	}
	for(i=0; i<a->nStep; i++)
	{
		if(MtSameStep(&a->step[i],&b->step[i])!=BI_TRUE)
		{
			return BI_FALSE;
		}
	}
	return BI_TRUE;
}

/* A maneuver's line in the list: its name, "(hidden)" if not shown,
   and in settings mode "(yours)" for the ones you added. */
static void ManLine(char *buf,int size,int i)
{
	snprintf(buf,size,"%s%s%s",Doc.man[i].name,
	         (EdSettings==BI_TRUE && Shipped(Doc.man[i].key)==NULL ? "   (yours)" : ""),
	         (Doc.man[i].show ? "" : "   (hidden)"));
}

static void FillManList(void)
{
	int i;
	char line[MT_NAME_LEN+32];
	HWND lb=Ctl(IDC_MANLIST);
	SendMessageA(lb,WM_SETREDRAW,FALSE,0);
	SendMessageA(lb,LB_RESETCONTENT,0,0);
	for(i=0; i<Doc.n; i++)
	{
		ManLine(line,sizeof(line),i);
		SendMessageA(lb,LB_ADDSTRING,0,(LPARAM)line);
	}
	SendMessageA(lb,LB_SETCURSEL,Cur,0);
	SendMessageA(lb,WM_SETREDRAW,TRUE,0);
	InvalidateRect(lb,NULL,TRUE);
}

static void FillStepList(void)
{
	int i;
	char line[128];
	HWND lb=Ctl(IDC_STEPLIST);
	const MTMAN *m=&Doc.man[Cur];
	SendMessageA(lb,WM_SETREDRAW,FALSE,0);
	SendMessageA(lb,LB_RESETCONTENT,0,0);
	for(i=0; i<m->nStep; i++)
	{
		StepLine(line,sizeof(line),i,&m->step[i]);
		SendMessageA(lb,LB_ADDSTRING,0,(LPARAM)line);
	}
	SendMessageA(lb,LB_SETCURSEL,Sel,0);
	SendMessageA(lb,WM_SETREDRAW,TRUE,0);
	InvalidateRect(lb,NULL,TRUE);
}

static void UpdateStepLine(int i)
{
	char line[128];
	HWND lb=Ctl(IDC_STEPLIST);
	StepLine(line,sizeof(line),i,&Doc.man[Cur].step[i]);
	SendMessageA(lb,LB_DELETESTRING,i,0);
	SendMessageA(lb,LB_INSERTSTRING,i,(LPARAM)line);
	SendMessageA(lb,LB_SETCURSEL,Sel,0);
}

static void UpdateManLine(int i)
{
	HWND lb=Ctl(IDC_MANLIST);
	char line[MT_NAME_LEN+32];
	ManLine(line,sizeof(line),i);
	SendMessageA(lb,LB_DELETESTRING,i,0);
	SendMessageA(lb,LB_INSERTSTRING,i,(LPARAM)line);
	SendMessageA(lb,LB_SETCURSEL,Cur,0);
}

/* The current maneuver is one of the six 1997 ones: fixed (Show and Copy only). */
static int Fixed(void)
{
	return (Cur>=0 && Cur<Doc.n && MtOriginal(Doc.man[Cur].key)!=NULL ? BI_TRUE : BI_FALSE);
}

/* The current maneuver is flown by the flight model (13): whole-frame
   overshoots and "Make this step end exactly" don't apply. */
static int CurFlown(void)
{
	return (Cur>=0 && Cur<Doc.n ? MtIsFlown(Doc.man[Cur].key,Doc.man[Cur].step,Doc.man[Cur].nStep) : BI_FALSE);
}

/* The step the Type, Amount, Rate and Size fields stand for: the picked
   step of the maneuver, or (scenes) the picked step of the aircraft if it
   is an ordinary one. NULL: none. */
static FLYBY_STEP *FieldStep(void)
{
	if(Mode==ED_MODE_SCENES)
	{
		FLYBY_SCENE_STEP *st=SceneStep();
		return ((st!=NULL && st->kind==FLYBY_SCENE_NATIVE) ? &st->step : NULL);
	}
	return ((Sel>=0 && Sel<Doc.man[Cur].nStep) ? &Doc.man[Cur].step[Sel] : NULL);
}

/* Its steps can't be changed (a 1997 maneuver). Scenes: never. */
static int StepsLocked(void)
{
	return (Mode==ED_MODE_SCENES ? BI_FALSE : Fixed());
}

/* Flown by the flight model. Scenes: always. */
static int StepsFlown(void)
{
	return (Mode==ED_MODE_SCENES ? BI_TRUE : CurFlown());
}

/* The picked step's line in the list again, after it changed. */
static void StepLineChanged(void)
{
	if(Mode==ED_MODE_SCENES)
	{
		SceneUpdateStepLine(SSel);
	}
	else
	{
		UpdateStepLine(Sel);
	}
}

/* An angle for a field: the short number when it stands for exactly these
   units (13653 units read 75, as in the step list), else all its digits. */
static void AngleFieldText(char *txt,size_t size,long angle)
{
	double deg=(double)angle*360.0/65536.0;
	snprintf(txt,size,"%.4g",deg);
	if((long)floor(atof(txt)*65536.0/360.0+0.5)!=angle)
	{
		snprintf(txt,size,"%.8g",deg);
	}
}

/* What a stunt step does, for the info lines; other steps: whole. */
static void StepWhat(char *what,size_t size,const FLYBY_STEP *s,const char *whole)
{
	switch(s->op)
	{
	case FLYBY_STEP_LEAF:
		BiStrCopy(what,size,"Stalls nose-high, drops to each side in turn, dives out.");
		break;
	case FLYBY_STEP_COBRA:
		BiStrCopy(what,size,"Slides on past the stall, the belly brakes it, nose back down.");
		break;
	case FLYBY_STEP_CSPIN:
		BiStrCopy(what,size,"Cobra pull, flat spin 180 on thrust vectoring, rolling pull-out.");
		break;
	case FLYBY_STEP_PIROUETTE:
		BiStrCopy(what,size,"Climbs and slows; one engine idles, the nose cartwheels.");
		break;
	case FLYBY_STEP_BELL:
		BiStrCopy(what,size,"Climbs until stopped, slides back tail first, nose falls forward.");
		break;
	case FLYBY_STEP_HAMMERHEAD:
		BiStrCopy(what,size,"Slows up the line, rudder kicks it over, dives straight down.");
		break;
	case FLYBY_STEP_BARREL:
		BiStrCopy(what,size,"Rolls around a point ahead, comes out at its entry height.");
		break;
	default:
		BiStrCopy(what,size,whole);
		break;
	}
}

static void ShowShow(void)
{
	SendMessageA(Ctl(IDC_SHOW),BM_SETCHECK,(Doc.man[Cur].show ? BST_CHECKED : BST_UNCHECKED),0);
}

static void ShowHeight(void)
{
	char txt[32];
	snprintf(txt,sizeof(txt),"%.10g",(double)Doc.man[Cur].startHeight);
	SetCtlText(IDC_HEIGHT,txt);
}

static void SetInfo(const char *txt,int isError)
{
	InfoIsError=isError;
	SetCtlText(IDC_INFO,txt);
	InvalidateRect(Ctl(IDC_INFO),NULL,TRUE);
}

/* Ground warning beside the start height (13e): a flown maneuver whose
   path would come closer than MT_GROUND_CLEARANCE to the ground is started
   higher by the screensaver; say so here. Returns the lift. */
static real UpdateGround(void)
{
	real lift=0.0F,lowest=0.0F;
	const MTMAN *m;
	if(Cur<0 || Cur>=Doc.n)
	{
		return 0.0F;
	}
	m=&Doc.man[Cur];
	if(MtIsFlown(m->key,m->step,m->nStep)==BI_TRUE)
	{
		lift=MtFlownLift(m->step,m->nStep,m->startHeight,&lowest);
	}
	if(lift>0.0F)
	{
		char txt[128];
		snprintf(txt,sizeof(txt),"m. Lowest %.0f m: flies %.0f m higher",(double)lowest,(double)lift);
		SetCtlText(IDC_HEIGHTUNIT,txt);
	}
	else
	{
		SetCtlText(IDC_HEIGHTUNIT,"m high (normal 120; camera stays low)");
	}
	return lift;
}

/* Frames and overshoot of the selected step. */
static void UpdateInfo(void)
{
	char txt[256];
	const FLYBY_STEP *s;
	int frames;
	real lift;
	if(Mode==ED_MODE_SCENES)
	{
		SceneUpdateInfo();
		return;
	}
	lift=UpdateGround();
	if(Sel<0 || Sel>=Doc.man[Cur].nStep)
	{
		SetInfo("Pick a step in the list to change it.",BI_FALSE);
		return;
	}
	s=&Doc.man[Cur].step[Sel];
	if(MtIsFlown(Doc.man[Cur].key,Doc.man[Cur].step,Doc.man[Cur].nStep)==BI_TRUE)
	{
		/* Flown by the flight model: what this step does in the flown path */
		MTFLOWNINFO fi;
		MtFlownStepInfo(&fi,Doc.man[Cur].step,Doc.man[Cur].nStep,Doc.man[Cur].startHeight+lift,Sel);   /* where it really flies */
		if(fi.frames==0)
		{
			snprintf(txt,sizeof(txt),"Flown together with the next step (flight model).\r\nManeuver: %d frames (%.1f s).",
			    fi.total,(double)fi.total*0.1);
		}
		else
		{
			char what[128],whole[128];
			snprintf(whole,sizeof(whole),"Maneuver: %d frames (%.1f s), flown by the flight model.",fi.total,(double)fi.total*0.1);
			StepWhat(what,sizeof(what),s,whole);
			snprintf(txt,sizeof(txt),"%d frames (%.1f s): %.0f-%.0f m/s, %.0f-%.0f m high.\r\n%s",
			    fi.frames,(double)fi.frames*0.1,fi.vMin,fi.vMax,fi.yMin,fi.yMax,what);
		}
		SetInfo(txt,BI_FALSE);
		return;
	}
	frames=MtStepFrames(s);
	if(s->op==FLYBY_STEP_AHEAD)
	{
		real t=FLYBY_FRAME_TIME;
		double over=(double)frames*(double)(t*FLYBY_SPEED)-(double)s->dist;
		snprintf(txt,sizeof(txt),"%d frames (%.1f s of flight), 10 m each.\r\nEnds %.1f m past the distance.",
		    frames,(double)frames*0.1,over);
	}
	else if(s->op==FLYBY_STEP_LEAF)
	{
		snprintf(txt,sizeof(txt),"%d frames (%.1f s). Fly it from a nose-high climb: stalls,\r\nsinks swinging, ends 60 deg nose down at full speed.",
		    frames,(double)frames*0.1);
	}
	else if(s->op==FLYBY_STEP_CSPIN)
	{
		snprintf(txt,sizeof(txt),"%d frames (%.1f s). Flat spin 180 at the top (nose comes down,\r\ninverted), nose up rolling upright. Slides on, slows, sinks.",
		    frames,(double)frames*0.1);
	}
	else if(s->op==FLYBY_STEP_PIROUETTE)
	{
		snprintf(txt,sizeof(txt),"%d frames (%.1f s). Pulls up to the angle and slows; one engine\r\nidles, nose cartwheels that way and down; pulls out level.",
		    frames,(double)frames*0.1);
	}
	else if(s->op==FLYBY_STEP_BELL)
	{
		snprintf(txt,sizeof(txt),"%d frames (%.1f s). Climbs until stopped, slides back tail\r\nfirst, nose drops forward, dives, pulls out level.",
		    frames,(double)frames*0.1);
	}
	else if(s->op==FLYBY_STEP_COBRA)
	{
		snprintf(txt,sizeof(txt),"%d frames (%.1f s). Slides on along its line, slows to %g m/s,\r\nnose back down, speeds up. Ends as it started. Smoke.",
		    frames,(double)frames*0.1,(double)FLYBY_COBRA_SPEED);
	}
	else if(s->op==FLYBY_STEP_HAMMERHEAD)
	{
		snprintf(txt,sizeof(txt),"%d frames (%.1f s). Slows to %g m/s, pivots 180 deg\r\nat %g deg/s, then speeds up again. Smoke all the way.",
		    frames,(double)frames*0.1,(double)FLYBY_HAMMER_SLOWEST,
		    (double)(s->rate>0.0F ? s->rate : FlyByNormalRate(s->op)));
	}
	else
	{
		long per=FlyByUnitsPerFrame(s);
		long over=(long)frames*per-s->angle;
		if(FlyByStepIsClassic(s)!=BI_TRUE || over==0)
		{
			snprintf(txt,sizeof(txt),"%d frames (%.1f s), %.4g deg each.\r\nEnds exactly on the angle.",
			    frames,(double)frames*0.1,(double)per*360.0/65536.0);
		}
		else
		{
			snprintf(txt,sizeof(txt),"%d frames (%.1f s), %.4g deg each (1997 rate).\r\nEnds %.2f deg past the angle (whole frames only).",
			    frames,(double)frames*0.1,(double)per*360.0/65536.0,(double)over*360.0/65536.0);
		}
	}
	SetInfo(txt,BI_FALSE);
}

static void ShowRow(int a,int b,int c,int show)
{
	ShowWindow(Ctl(a),(show ? SW_SHOW : SW_HIDE));
	ShowWindow(Ctl(b),(show ? SW_SHOW : SW_HIDE));
	ShowWindow(Ctl(c),(show ? SW_SHOW : SW_HIDE));
}

static void SetAmountUnitWidth(int wide)
{
	RECT rc;
	HWND w=Ctl(IDC_AMOUNTUNIT);
	GetWindowRect(w,&rc);
	MapWindowPoints(NULL,EdWnd,(POINT *)&rc,2);
	MoveWindow(w,rc.left,rc.top,(wide ? ED_CLIENT_W-10-rc.left : 70),rc.bottom-rc.top,TRUE);
}

/* The Type, Amount, Rate and Size fields of one ordinary step. locked: a
   1997 maneuver's (shown, can't be changed); flown: by the flight model. */
static void ShowStepFields(const FLYBY_STEP *s,int locked,int flown)
{
	char txt[64];
	SendMessageA(Ctl(IDC_TYPE),CB_SETCURSEL,TypeIndex(s),0);
	if(AmountIsDist(s->op)==BI_TRUE)
	{
		snprintf(txt,sizeof(txt),"%.10g",(double)s->dist);
		SetCtlText(IDC_AMOUNT,txt);
		SetAmountUnitWidth(BI_TRUE);
		SetCtlText(IDC_AMOUNTUNIT,(s->op==FLYBY_STEP_AHEAD ? "meters" :
		                           (s->op==FLYBY_STEP_LEAF ? "swings (each way in turn)" : "meters to slow down (and speed up)")));
		ShowWindow(Ctl(IDC_UNITS),SW_HIDE);
		ShowWindow(Ctl(IDC_UNITSUNIT),SW_HIDE);
	}
	else
	{
		AngleFieldText(txt,sizeof(txt),s->angle);   /* cobra: 21845 units shows as 120 */
		SetCtlText(IDC_AMOUNT,txt);
		SetAmountUnitWidth(BI_FALSE);
		SetCtlText(IDC_AMOUNTUNIT,(s->op==FLYBY_STEP_BARREL ? "deg of roll =" : "degrees  ="));
		snprintf(txt,sizeof(txt),"%ld",s->angle);
		SetCtlText(IDC_UNITS,txt);
		ShowWindow(Ctl(IDC_UNITS),SW_SHOW);
		ShowWindow(Ctl(IDC_UNITSUNIT),SW_SHOW);
	}

	ShowRow(IDC_RATELABEL,IDC_RATE,IDC_RATEUNIT,s->op!=FLYBY_STEP_AHEAD);
	if(s->op!=FLYBY_STEP_AHEAD)
	{
		if(s->rate>0.0F)
		{
			snprintf(txt,sizeof(txt),"%.10g",(double)s->rate);
		}
		else
		{
			txt[0]=0;
		}
		SetCtlText(IDC_RATE,txt);
		snprintf(txt,sizeof(txt),"deg/s%s (blank = normal %g)",
		    (s->op==FLYBY_STEP_HAMMERHEAD ? " pivot" : (s->op==FLYBY_STEP_LEAF ? " swing" :
		     (s->op==FLYBY_STEP_COBRA || s->op==FLYBY_STEP_CSPIN || s->op==FLYBY_STEP_BELL ? " nose up" :
		      (s->op==FLYBY_STEP_PIROUETTE ? " round" : "")))),(double)FlyByNormalRate(s->op));
		SetCtlText(IDC_RATEUNIT,txt);
	}

	ShowRow(IDC_BSIZELABEL,IDC_BSIZE,IDC_BSIZEUNIT,HasSize(s->op));
	if(s->op==FLYBY_STEP_BARREL)
	{
		snprintf(txt,sizeof(txt),"%.10g",(double)(s->size>0.0F ? s->size : FLYBY_DEFAULT_BARREL_SIZE));
		SetCtlText(IDC_BSIZE,txt);
		snprintf(txt,sizeof(txt),"deg the nose swings out (normal %g)",(double)FLYBY_DEFAULT_BARREL_SIZE);
		SetCtlText(IDC_BSIZEUNIT,txt);
	}
	else if(s->op==FLYBY_STEP_LEAF)
	{
		snprintf(txt,sizeof(txt),"%.10g",(double)(s->size>0.0F ? s->size : FLYBY_DEFAULT_LEAF_SIZE));
		SetCtlText(IDC_BSIZE,txt);
		snprintf(txt,sizeof(txt),"deg swing each way (normal %g)",(double)FLYBY_DEFAULT_LEAF_SIZE);
		SetCtlText(IDC_BSIZEUNIT,txt);
	}
	else if(s->op==FLYBY_STEP_BELL)
	{
		snprintf(txt,sizeof(txt),"%.10g",(double)s->size);
		SetCtlText(IDC_BSIZE,txt);
		snprintf(txt,sizeof(txt),"m it slides back tail first (normal %g)",(double)FLYBY_DEFAULT_BELL_SLIDE);
		SetCtlText(IDC_BSIZEUNIT,txt);
	}

	/* Only the 1997-rate steps can stop past their angle. */
	EnableWindow(Ctl(IDC_FIT),FlyByStepIsClassic(s)==BI_TRUE && locked!=BI_TRUE && flown!=BI_TRUE);
	EnableWindow(Ctl(IDC_TYPE),locked!=BI_TRUE);
	EnableWindow(Ctl(IDC_AMOUNT),locked!=BI_TRUE);
	EnableWindow(Ctl(IDC_UNITS),locked!=BI_TRUE);
	EnableWindow(Ctl(IDC_RATE),locked!=BI_TRUE);
	EnableWindow(Ctl(IDC_BSIZE),locked!=BI_TRUE);
}

static void UpdateFields(void)
{
	int has=(Sel>=0 && Sel<Doc.man[Cur].nStep);

	if(Mode==ED_MODE_SCENES)
	{
		SceneUpdateFields();
		return;
	}
	EnableWindow(Ctl(IDC_TYPE),has);
	EnableWindow(Ctl(IDC_AMOUNT),has);
	EnableWindow(Ctl(IDC_UNITS),has);
	if(!has)
	{
		SendMessageA(Ctl(IDC_TYPE),CB_SETCURSEL,(WPARAM)-1,0);
		SetCtlText(IDC_AMOUNT,"");
		SetCtlText(IDC_UNITS,"");
		SetCtlText(IDC_AMOUNTUNIT,"");
		ShowWindow(Ctl(IDC_UNITS),SW_HIDE);
		ShowWindow(Ctl(IDC_UNITSUNIT),SW_HIDE);
		ShowRow(IDC_RATELABEL,IDC_RATE,IDC_RATEUNIT,BI_FALSE);
		ShowRow(IDC_BSIZELABEL,IDC_BSIZE,IDC_BSIZEUNIT,BI_FALSE);
		EnableWindow(Ctl(IDC_FIT),FALSE);
	}
	else
	{
		ShowStepFields(&Doc.man[Cur].step[Sel],Fixed(),CurFlown());
	}
	UpdateInfo();
}

static void UpdateButtons(void)
{
	const MTMAN *m=&Doc.man[Cur];
	const FLYBY_MANEUVER *org=MtOriginal(m->key);
	int canRestore=BI_FALSE;
	char txt[MT_KEY_LEN+64];

	if(Mode==ED_MODE_SCENES)
	{
		SceneUpdateButtons();
		return;
	}
	if(org!=NULL)
	{
		int i;
		canRestore=(strcmp(org->name,m->name)!=0 || org->nStep!=m->nStep || org->startHeight!=m->startHeight || !m->show);
		for(i=0; i<org->nStep && canRestore!=BI_TRUE; i++)
		{
			if(MtSameStep(&org->step[i],&m->step[i])!=BI_TRUE)
			{
				canRestore=BI_TRUE;
			}
		}
	}

	EnableWindow(Ctl(IDC_NEW),Doc.n<MT_MAX_MANEUVER);
	EnableWindow(Ctl(IDC_COPY),Doc.n<MT_MAX_MANEUVER);
	EnableWindow(Ctl(IDC_RESTORE),canRestore);
	if(EdSettings==BI_TRUE)
	{
		const MTMAN *ship=Shipped(m->key);
		EnableWindow(Ctl(IDC_DELMAN),Doc.n>1 && ship==NULL);   /* built-in: hide it instead */
		EnableWindow(Ctl(IDC_RESTORE_SHIPPED),ship!=NULL && SameMan(ship,m)!=BI_TRUE);
	}
	else
	{
		EnableWindow(Ctl(IDC_DELMAN),Doc.n>1);
	}
	EnableWindow(Ctl(IDC_ADD),m->nStep<MT_MAX_STEP && org==NULL);
	EnableWindow(Ctl(IDC_DELSTEP),Sel>=0 && org==NULL);
	EnableWindow(Ctl(IDC_STEPUP),Sel>0 && org==NULL);
	EnableWindow(Ctl(IDC_STEPDOWN),Sel>=0 && Sel<m->nStep-1 && org==NULL);
	EnableWindow(Ctl(IDC_NAME),org==NULL);
	EnableWindow(Ctl(IDC_HEIGHT),org==NULL);
	EnableWindow(Ctl(IDC_UNDO),nUndo>0);
	EnableWindow(Ctl(IDC_REDO),nRedo>0);
	if(EdSettings!=BI_TRUE)
	{
		EnableWindow(Ctl(IDC_SAVE),EdModified());
	}

	if(EdSettings==BI_TRUE)
	{
		snprintf(txt,sizeof(txt),"Key: %s%s",m->key,
		         (org!=NULL ? "   (1997, fixed: hide it or Copy it)" :
		          (Shipped(m->key)!=NULL ? "   (built-in; hide it, can't delete)" : "   (yours)")));
	}
	else
	{
		snprintf(txt,sizeof(txt),"Key: %s%s",m->key,(org!=NULL ? "   (1997, fixed: Copy it to change it)" : ""));
	}
	SetCtlText(IDC_KEY,txt);
}

static void UpdateStatus(void)
{
	const char *txt;
	if(EdSettings==BI_TRUE)
	{
		txt=(EdModified()==BI_TRUE ?
		     "Changes not kept yet. OK keeps them; OK in the Settings dialog then saves them." :
		     "No changes.");
	}
	else if(EdModified()==BI_TRUE)
	{
		txt="Unsaved changes. Save writes them to the project.";
	}
	else if(MtEqual(&Doc,&Compiled)!=BI_TRUE)
	{
		txt="Saved. Rebuild the solution so the screensaver flies this table.";
	}
	else
	{
		txt="Saved. The screensaver is built with this table.";
	}
	if(LoadNote[0]!=0)
	{
		char both[BI_PATH_LEN+256];
		snprintf(both,sizeof(both),"%s\r\n%s",LoadNote,txt);
		SetCtlText(IDC_STATUS,both);
	}
	else
	{
		SetCtlText(IDC_STATUS,txt);
	}
	if(EdSettings==BI_TRUE)
	{
		SetCtlText(IDC_PATH,WhereText);
	}
	else
	{
		SetCtlText(IDC_PATH,(TablePath[0]!=0 ? TablePath : "(no table file: Save asks where)"));
	}
}

static void RefreshAll(void)
{
	if(EdWnd==NULL)
	{
		return;
	}
	if(Mode==ED_MODE_SCENES)
	{
		SceneRefreshAll();
		return;
	}
	if(Cur>=Doc.n)
	{
		Cur=Doc.n-1;
	}
	if(Sel>=Doc.man[Cur].nStep)
	{
		Sel=Doc.man[Cur].nStep-1;
	}
	FillManList();
	SetCtlText(IDC_NAME,Doc.man[Cur].name);
	ShowHeight();
	ShowShow();
	FillStepList();
	UpdateFields();
	UpdateButtons();
	UpdateStatus();
}

static void Changed(int flags)
{
	if(Mode==ED_MODE_SCENES)
	{
		SceneMakeDef();   /* the viewer flies the scene as it is now */
	}
	if(EdWnd!=NULL)
	{
		UpdateButtons();
		UpdateStatus();
	}
	if(Notify!=NULL)
	{
		(*Notify)(flags|ED_CHANGED_STATUS);
	}
}

/***************************************************************************/
/* Actions */

static void PickManeuver(int i)
{
	if(i<0 || i>=Doc.n)
	{
		return;
	}
	TypingField=0;
	Cur=i;
	Sel=-1;
	if(EdWnd!=NULL)
	{
		SendMessageA(Ctl(IDC_MANLIST),LB_SETCURSEL,Cur,0);
		SetCtlText(IDC_NAME,Doc.man[Cur].name);
		ShowHeight();
		ShowShow();
		FillStepList();
		UpdateFields();
	}
	Changed(ED_CHANGED_CURRENT);
}

static void PickStep(int i)
{
	if(Mode==ED_MODE_SCENES)
	{
		ScenePickStep(i);
		return;
	}
	TypingField=0;
	Sel=i;
	UpdateFields();
	Changed(ED_PICKED_STEP);
}

static void NewManeuver(int copy)
{
	int at;
	char name[MT_NAME_LEN+16];
	BeginEdit(0);
	if(copy==BI_TRUE)
	{
		snprintf(name,sizeof(name),"Copy of %s",Doc.man[Cur].name);
		at=MtAdd(&Doc,(EdSettings==BI_TRUE ? -1 : Cur+1),name,Doc.man[Cur].startHeight,Doc.man[Cur].step,Doc.man[Cur].nStep);
	}
	else
	{
		FLYBY_STEP st;
		memset(&st,0,sizeof(st));
		st.op=FLYBY_STEP_AHEAD;
		st.dist=500.0;
		at=MtAdd(&Doc,(EdSettings==BI_TRUE ? -1 : Cur+1),"New maneuver",FLYBY_DEFAULT_START_HEIGHT,&st,1);   /* settings mode: at the end */
	}
	if(at<0)
	{
		return;
	}
	Cur=at;
	Sel=-1;
	RefreshAll();
	Changed(ED_CHANGED_CURRENT|ED_CHANGED_LIST);
	SetFocus(Ctl(IDC_NAME));
	SendMessageA(Ctl(IDC_NAME),EM_SETSEL,0,-1);
}

static void DeleteManeuver(void)
{
	char msg[MT_NAME_LEN+128];
	if(Doc.n<=1 || (EdSettings==BI_TRUE && Shipped(Doc.man[Cur].key)!=NULL))
	{
		return;
	}
	snprintf(msg,sizeof(msg),"Delete \"%s\"?\n\nUndo can bring it back until you close this window.",Doc.man[Cur].name);
	if(MessageBoxA(EdWnd,msg,"Delete maneuver",MB_YESNO|MB_ICONQUESTION)!=IDYES)
	{
		return;
	}
	BeginEdit(0);
	MtDelete(&Doc,Cur);
	if(Cur>=Doc.n)
	{
		Cur=Doc.n-1;
	}
	Sel=-1;
	RefreshAll();
	Changed(ED_CHANGED_CURRENT|ED_CHANGED_LIST);
}

static void RestoreOriginal(void)
{
	MTMAN *m=&Doc.man[Cur];
	const FLYBY_MANEUVER *org=MtOriginal(m->key);
	int i;
	if(org==NULL)
	{
		return;
	}
	BeginEdit(0);
	MtSetName(m,org->name);
	m->startHeight=org->startHeight;
	m->show=1;   /* all six flew in 1997 */
	m->nStep=org->nStep;
	for(i=0; i<org->nStep; i++)
	{
		m->step[i]=org->step[i];
	}
	Sel=-1;
	RefreshAll();
	Changed(ED_CHANGED_STEPS|ED_CHANGED_LIST);
}

/* Settings mode: back to the built-in version. */
static void RestoreShipped(void)
{
	const MTMAN *ship=Shipped(Doc.man[Cur].key);
	if(ship==NULL)
	{
		return;
	}
	BeginEdit(0);
	Doc.man[Cur]=*ship;
	Sel=-1;
	RefreshAll();
	Changed(ED_CHANGED_STEPS|ED_CHANGED_LIST);
}

static void AddStep(void)
{
	MTMAN *m=&Doc.man[Cur];
	FLYBY_STEP st;
	int at;
	if(Mode==ED_MODE_SCENES)
	{
		SceneAddStep();
		return;
	}
	if(Fixed()==BI_TRUE)
	{
		return;
	}
	if(Sel>=0 && Sel<m->nStep)
	{
		st=m->step[Sel];
		at=Sel+1;
	}
	else
	{
		memset(&st,0,sizeof(st));
		st.op=FLYBY_STEP_AHEAD;
		st.dist=300.0;
		at=m->nStep;
	}
	BeginEdit(0);
	at=MtInsertStep(m,at,&st);
	if(at<0)
	{
		return;
	}
	Sel=at;
	FillStepList();
	UpdateFields();
	Changed(ED_CHANGED_STEPS|ED_PICKED_STEP);
}

static void DeleteStep(void)
{
	MTMAN *m=&Doc.man[Cur];
	if(Mode==ED_MODE_SCENES)
	{
		SceneDeleteStep();
		return;
	}
	if(Sel<0 || Sel>=m->nStep || Fixed()==BI_TRUE)
	{
		return;
	}
	BeginEdit(0);
	MtDeleteStep(m,Sel);
	if(Sel>=m->nStep)
	{
		Sel=m->nStep-1;
	}
	FillStepList();
	UpdateFields();
	Changed(ED_CHANGED_STEPS|(Sel>=0 ? ED_PICKED_STEP : 0));
}

static void MoveStep(int d)
{
	MTMAN *m=&Doc.man[Cur];
	int to=Sel+d;
	if(Mode==ED_MODE_SCENES)
	{
		SceneMoveStep(d);
		return;
	}
	if(Fixed()==BI_TRUE || Sel<0 || to<0 || to>=m->nStep)
	{
		return;
	}
	BeginEdit(0);
	MtSwapSteps(m,Sel,to);
	Sel=to;
	FillStepList();
	UpdateFields();
	Changed(ED_CHANGED_STEPS|ED_PICKED_STEP);
}

static void TypeChanged(void)
{
	int idx=(int)SendMessageA(Ctl(IDC_TYPE),CB_GETCURSEL,0,0);
	FLYBY_STEP *s;
	if(Mode==ED_MODE_SCENES)
	{
		SceneTypeChanged();
		return;
	}
	if(Sel<0 || idx<0 || Fixed()==BI_TRUE)
	{
		return;
	}
	s=&Doc.man[Cur].step[Sel];
	if(idx==TypeIndex(s))
	{
		return;
	}
	BeginEdit(0);
	SetType(s,idx);
	UpdateStepLine(Sel);
	UpdateFields();
	Changed(ED_CHANGED_STEPS);
}

/* Number typed in a field: the whole text must be a number. */
static int ReadNumber(int id,double *v)
{
	char txt[64],*end;
	GetWindowTextA(Ctl(id),txt,sizeof(txt));
	*v=strtod(txt,&end);
	if(end==txt)
	{
		return BI_ERR;
	}
	while(*end==' ')
	{
		end++;
	}
	return (*end==0 ? BI_OK : BI_ERR);
}

static void AmountTyped(int id)
{
	FLYBY_STEP *s;
	double v;
	char txt[64];
	if(Mode==ED_MODE_SCENES && SceneAmountTyped()==BI_TRUE)
	{
		return;   /* a Speed step: its m/s */
	}
	s=FieldStep();
	if(s==NULL || StepsLocked()==BI_TRUE)
	{
		return;
	}
	if(ReadNumber(id,&v)!=BI_OK)
	{
		SetInfo("Type a number.",BI_TRUE);
		return;
	}
	if(AmountIsDist(s->op)==BI_TRUE)
	{
		if(s->op==FLYBY_STEP_LEAF && (!(v>=(double)FLYBY_MIN_LEAF_SWINGS && v<=(double)FLYBY_MAX_LEAF_SWINGS) || v!=floor(v)))
		{
			snprintf(txt,sizeof(txt),"Swings: a whole number, %d to %d.",FLYBY_MIN_LEAF_SWINGS,FLYBY_MAX_LEAF_SWINGS);
			SetInfo(txt,BI_TRUE);
			return;
		}
		if(s->op==FLYBY_STEP_AHEAD && !(v>0.0 && v<=MT_MAX_DIST))
		{
			snprintf(txt,sizeof(txt),"The distance must be more than 0 and at most %.0f m.",MT_MAX_DIST);
			SetInfo(txt,BI_TRUE);
			return;
		}
		if(s->op==FLYBY_STEP_HAMMERHEAD && !(v>=FLYBY_MIN_HAMMER_DIST && v<=FLYBY_MAX_HAMMER_DIST))
		{
			snprintf(txt,sizeof(txt),"The slow-down distance must be %.0f to %.0f m.",
			    (double)FLYBY_MIN_HAMMER_DIST,(double)FLYBY_MAX_HAMMER_DIST);
			SetInfo(txt,BI_TRUE);
			return;
		}
		if((double)s->dist==v)
		{
			UpdateInfo();
			return;
		}
		BeginEdit(id);
		s->dist=(real)v;
	}
	else
	{
		long units;
		if(id==IDC_AMOUNT)
		{
			units=(long)floor(v*65536.0/360.0+0.5);
		}
		else
		{
			if(v!=floor(v))
			{
				SetInfo("Units are whole numbers (65536 = 360 degrees).",BI_TRUE);
				return;
			}
			units=(long)v;
		}
		if(units<1 || units>MT_MAX_ANGLE)
		{
			SetInfo("The angle must be more than 0 and at most 3600 degrees.",BI_TRUE);
			return;
		}
		{
			double lo,hi;
			if(LimitedAngle(s->op,&lo,&hi)==BI_TRUE &&
			   ((double)units<lo*65536.0/360.0-0.5 || (double)units>hi*65536.0/360.0+0.5))
			{
				snprintf(txt,sizeof(txt),(s->op==FLYBY_STEP_PIROUETTE ? "The climb angle must be %.0f to %.0f degrees." :
				         (s->op==FLYBY_STEP_BELL ? "The bell angle must be %.0f to %.0f degrees (90 = straight up)." :
				          "The cobra angle must be %.0f to %.0f degrees (past 90 the tail leads).")),lo,hi);
				SetInfo(txt,BI_TRUE);
				return;
			}
		}
		if(units!=s->angle)
		{
			BeginEdit(id);
			s->angle=units;
		}
		/* Show the other field to match */
		if(id==IDC_AMOUNT)
		{
			snprintf(txt,sizeof(txt),"%ld",s->angle);
			SetCtlText(IDC_UNITS,txt);
		}
		else
		{
			AngleFieldText(txt,sizeof(txt),s->angle);   /* cobra: 21845 units shows as 120 */
			SetCtlText(IDC_AMOUNT,txt);
		}
	}
	StepLineChanged();
	UpdateInfo();
	Changed(ED_CHANGED_STEPS);
}

/* Round the step to a whole number of frames, so it ends exactly. */
static void FitStep(void)
{
	FLYBY_STEP *s;
	if(Mode==ED_MODE_SCENES || Fixed()==BI_TRUE || Sel<0)
	{
		return;   /* scenes are flown: nothing to round */
	}
	s=&Doc.man[Cur].step[Sel];
	BeginEdit(0);
	if(s->op==FLYBY_STEP_AHEAD)
	{
		double n=floor((double)s->dist/10.0+0.5);
		if(n<1.0)
		{
			n=1.0;
		}
		s->dist=(real)(n*10.0);
	}
	else
	{
		long per=FlyByUnitsPerFrame(s);
		long n=(s->angle+per/2)/per;
		if(n<1)
		{
			n=1;
		}
		s->angle=n*per;
	}
	UpdateStepLine(Sel);
	UpdateFields();
	Changed(ED_CHANGED_STEPS);
}

/* Rate box: blank = the normal rate. */
static void RateTyped(void)
{
	FLYBY_STEP *s;
	char txt[128];
	double v=0.0;
	s=FieldStep();
	if(s==NULL || StepsLocked()==BI_TRUE)
	{
		return;
	}
	GetWindowTextA(Ctl(IDC_RATE),txt,sizeof(txt));
	if(txt[strspn(txt," ")]!=0)
	{
		if(ReadNumber(IDC_RATE,&v)!=BI_OK || !(v>=FLYBY_MIN_RATE_DEG && v<=FLYBY_MAX_RATE_DEG))
		{
			snprintf(txt,sizeof(txt),"The rate must be %.0f to %.0f deg/s, or blank for the normal rate.",
			    (double)FLYBY_MIN_RATE_DEG,(double)FLYBY_MAX_RATE_DEG);
			SetInfo(txt,BI_TRUE);
			return;
		}
	}
	if((double)s->rate!=v)
	{
		BeginEdit(IDC_RATE);
		s->rate=(real)v;
		StepLineChanged();
		EnableWindow(Ctl(IDC_FIT),FlyByStepIsClassic(s)==BI_TRUE && StepsFlown()!=BI_TRUE);
		Changed(ED_CHANGED_STEPS);
	}
	UpdateInfo();
}

static void SizeTyped(void)
{
	FLYBY_STEP *s;
	char txt[128];
	double v;
	s=FieldStep();
	if(s==NULL || StepsLocked()==BI_TRUE)
	{
		return;
	}
	{
		real lo=(s->op==FLYBY_STEP_LEAF ? FLYBY_MIN_LEAF_SIZE : (s->op==FLYBY_STEP_BELL ? FLYBY_MIN_BELL_SLIDE : FLYBY_MIN_BARREL_SIZE));
		real hi=(s->op==FLYBY_STEP_LEAF ? FLYBY_MAX_LEAF_SIZE : (s->op==FLYBY_STEP_BELL ? FLYBY_MAX_BELL_SLIDE : FLYBY_MAX_BARREL_SIZE));
		if(ReadNumber(IDC_BSIZE,&v)!=BI_OK || !(v>=lo && v<=hi))
		{
			snprintf(txt,sizeof(txt),(s->op==FLYBY_STEP_BELL ? "The slide must be %.0f to %.0f meters." : "The size must be %.0f to %.0f degrees."),(double)lo,(double)hi);
			SetInfo(txt,BI_TRUE);
			return;
		}
	}
	if((double)s->size!=v)
	{
		BeginEdit(IDC_BSIZE);
		s->size=(real)v;
		StepLineChanged();
		Changed(ED_CHANGED_STEPS);
	}
	UpdateInfo();
}

static void HeightTyped(void)
{
	double v;
	char txt[128];
	if(Fixed()==BI_TRUE)
	{
		return;
	}
	if(ReadNumber(IDC_HEIGHT,&v)!=BI_OK)
	{
		SetInfo("Type the start height in meters.",BI_TRUE);
		return;
	}
	if(!(v>=FLYBY_MIN_START_HEIGHT && v<=FLYBY_MAX_START_HEIGHT))
	{
		snprintf(txt,sizeof(txt),"The start height must be %.0f to %.0f m.",
		    (double)FLYBY_MIN_START_HEIGHT,(double)FLYBY_MAX_START_HEIGHT);
		SetInfo(txt,BI_TRUE);
		return;
	}
	if((double)Doc.man[Cur].startHeight!=v)
	{
		BeginEdit(IDC_HEIGHT);
		Doc.man[Cur].startHeight=(real)v;
		Changed(ED_CHANGED_STEPS);
	}
	UpdateInfo();
}

static void NameTyped(void)
{
	char txt[MT_NAME_LEN+16];
	MTMAN tmp;
	if(Fixed()==BI_TRUE)
	{
		return;
	}
	GetWindowTextA(Ctl(IDC_NAME),txt,sizeof(txt));
	MtSetName(&tmp,txt);
	if(tmp.name[0]==0 || strcmp(tmp.name,Doc.man[Cur].name)==0)
	{
		return;
	}
	BeginEdit(IDC_NAME);
	MtSetName(&Doc.man[Cur],txt);
	UpdateManLine(Cur);
	Changed(ED_CHANGED_LIST);
}

/* Back to what the step holds; the window shows the list it changed. */
static void ApplySnap(EDSNAP *s)
{
	int mode=ED_MODE_MANEUVERS;
	if(s->scenes==BI_TRUE)
	{
		int i;
		SDoc.n=s->nScene;
		for(i=0; i<s->nScene; i++)
		{
			SDoc.scene[i]=s->scene[i];
		}
		SCur=s->cur;
		SSel=s->sel;
		SAir=s->air;
		mode=ED_MODE_SCENES;
	}
	else
	{
		Doc=*s->list;
		Cur=s->cur;
		Sel=s->sel;
	}
	FreeSnap(s);
	TypingField=0;
	if(mode!=Mode)
	{
		EnterMode(mode);
	}
	RefreshAll();
	Changed(ED_CHANGED_CURRENT|ED_CHANGED_LIST);
}

void EdUndo(void)
{
	if(nUndo>0)
	{
		PushSnap(RedoBuf,&nRedo,MakeSnapOf(UndoBuf[nUndo-1]->scenes));   /* the same list as it is now */
		ApplySnap(UndoBuf[--nUndo]);
	}
}

void EdRedo(void)
{
	if(nRedo>0)
	{
		PushSnap(UndoBuf,&nUndo,MakeSnapOf(RedoBuf[nRedo-1]->scenes));
		ApplySnap(RedoBuf[--nRedo]);
	}
}

/***************************************************************************/
/* Scenes (10c-3) */

static FLYBY_SCENEEDIT *Scene(void)
{
	return &SDoc.scene[SCur];
}

/* The aircraft of the scene whose place and steps are shown. */
static FLYBY_SCENEEDIT_PART *Part(void)
{
	return &Scene()->aircraft[SAir];
}

/* SCur, SAir and SSel inside what there is. */
static void SceneClamp(void)
{
	if(SCur>=SDoc.n)
	{
		SCur=SDoc.n-1;
	}
	if(SCur<0)
	{
		SCur=0;
	}
	if(SAir>=Scene()->nAircraft)
	{
		SAir=Scene()->nAircraft-1;
	}
	if(SAir<0)
	{
		SAir=0;
	}
	if(SSel>=Part()->nStep)
	{
		SSel=Part()->nStep-1;
	}
	if(SSel<-1)
	{
		SSel=-1;
	}
}

static FLYBY_SCENE_STEP *SceneStep(void)
{
	FLYBY_SCENEEDIT_PART *part=Part();
	return ((SDoc.n>0 && SSel>=0 && SSel<part->nStep) ? &part->step[SSel] : NULL);
}

static void SceneMakeDef(void)
{
	SceneClamp();
	FlyBySceneEditToDef(&SDef,Scene());
}

/* The built-in version of a scene into base (may be NULL): BI_TRUE, or
   BI_FALSE for one of yours. */
static int SceneShipped(const char *key,FLYBY_SCENEEDIT *base)
{
	const FLYBY_SCENE_DEF *def=FlyBySceneFind(key);
	if(def==NULL)
	{
		return BI_FALSE;
	}
	if(base!=NULL)
	{
		FlyBySceneEditFromDef(base,def);
	}
	return BI_TRUE;
}

static int ScenesSame(const FLYBY_SCENELIST *a,const FLYBY_SCENELIST *b)
{
	int i;
	if(a->n!=b->n)
	{
		return BI_FALSE;
	}
	for(i=0; i<a->n; i++)
	{
		if(FlyBySceneEditSame(&a->scene[i],&b->scene[i])!=BI_TRUE)
		{
			return BI_FALSE;
		}
	}
	return BI_TRUE;
}

/* Where the lineup has this aircraft, or -1 (another version's). */
static int LineupIndex(const char *key)
{
	int i;
	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		if(strcmp(FlyByAircraft[i].key,key)==0)
		{
			return i;
		}
	}
	return -1;
}

/* A number for a field: the shortest text that reads back the same. */
static void NumText(char *buf,size_t size,double v)
{
	int digits;
	for(digits=1; digits<=15; digits++)
	{
		snprintf(buf,size,"%.*g",digits,v);
		if(strchr(buf,'e')==NULL && strtod(buf,NULL)==v)
		{
			return;
		}
	}
	snprintf(buf,size,"%.10g",v);
}

/* ", 8 m above" for the list; nothing for 0. */
static void OffsetText(char *buf,size_t size,double v,const char *plus,const char *minus)
{
	char num[32];
	buf[0]=0;
	if(v!=0.0)
	{
		NumText(num,sizeof(num),(v>0.0 ? v : -v));
		snprintf(buf,size,", %s m %s",num,(v>0.0 ? plus : minus));
	}
}

/* "22 back" for a formation's line; nothing for 0. */
static void PlaceText(char *buf,size_t size,double v,const char *plus,const char *minus)
{
	char num[32];
	buf[0]=0;
	if(v!=0.0)
	{
		NumText(num,sizeof(num),(v>0.0 ? v : -v));
		snprintf(buf,size,"%s %s",num,(v>0.0 ? plus : minus));
	}
}

/* A step's line in the list. The scene's own kinds are written short
   (the viewer shows them in full). */
static void SceneStepLine(char *buf,int size,int i,const FLYBY_SCENE_STEP *st)
{
	char txt[160],a[48],b[48],c[48],t[48],num[32];
	t[0]=0;
	if(st->seconds>0.0)
	{
		NumText(num,sizeof(num),(double)st->seconds);
		snprintf(t,sizeof(t),", %s s",num);
	}
	switch(st->kind)
	{
	case FLYBY_SCENE_FOLLOW:
		NumText(num,sizeof(num),(double)st->a);
		OffsetText(b,sizeof(b),(double)st->b,"above","below");
		snprintf(txt,sizeof(txt),"Follow %d: %s m behind%s%s",st->target+1,num,b,t);
		break;
	case FLYBY_SCENE_FORM:
		/* Three places and a time: without the "m", so that the line fits the
		   list ("Formation 1: 22 back, 42 left, 2 above, 14 s"). */
		PlaceText(a,sizeof(a),(double)st->a,"back","ahead");
		PlaceText(b,sizeof(b),(double)st->b,"right","left");
		PlaceText(c,sizeof(c),(double)st->c,"above","below");
		snprintf(txt,sizeof(txt),"Formation %d: %s%s%s%s%s%s",st->target+1,
		    ((a[0]==0 && b[0]==0 && c[0]==0) ? "in its place" : a),
		    ((a[0]!=0 && b[0]!=0) ? ", " : ""),b,
		    (((a[0]!=0 || b[0]!=0) && c[0]!=0) ? ", " : ""),c,t);
		break;
	default:
		FlyBySceneStepText(txt,(int)sizeof(txt),st);
		break;
	}
	snprintf(buf,(size_t)size,"%2d   %s",i+1,txt);
}

/* A scene's line in the list: its name, "(yours)" for the ones you added,
   "(hidden)" if not shown. */
static void SceneLine(char *buf,int size,int i)
{
	snprintf(buf,(size_t)size,"%s%s%s",SDoc.scene[i].name,
	         (SceneShipped(SDoc.scene[i].key,NULL)!=BI_TRUE ? "   (yours)" : ""),
	         (SDoc.scene[i].show ? "" : "   (hidden)"));
}

static void FillSceneList(void)
{
	int i;
	char line[FLYBY_SCENELAYER_NAME_LEN+32];
	HWND lb=Ctl(IDC_SC_LIST);
	SendMessageA(lb,WM_SETREDRAW,FALSE,0);
	SendMessageA(lb,LB_RESETCONTENT,0,0);
	for(i=0; i<SDoc.n; i++)
	{
		SceneLine(line,sizeof(line),i);
		SendMessageA(lb,LB_ADDSTRING,0,(LPARAM)line);
	}
	SendMessageA(lb,LB_SETCURSEL,SCur,0);
	SendMessageA(lb,WM_SETREDRAW,TRUE,0);
	InvalidateRect(lb,NULL,TRUE);
}

static void UpdateSceneLine(int i)
{
	HWND lb=Ctl(IDC_SC_LIST);
	char line[FLYBY_SCENELAYER_NAME_LEN+32];
	SceneLine(line,sizeof(line),i);
	SendMessageA(lb,LB_DELETESTRING,i,0);
	SendMessageA(lb,LB_INSERTSTRING,i,(LPARAM)line);
	SendMessageA(lb,LB_SETCURSEL,SCur,0);
}

static void FillSceneStepList(void)
{
	int i;
	char line[200];
	HWND lb=Ctl(IDC_STEPLIST);
	const FLYBY_SCENEEDIT_PART *part=Part();
	SendMessageA(lb,WM_SETREDRAW,FALSE,0);
	SendMessageA(lb,LB_RESETCONTENT,0,0);
	for(i=0; i<part->nStep; i++)
	{
		SceneStepLine(line,sizeof(line),i,&part->step[i]);
		SendMessageA(lb,LB_ADDSTRING,0,(LPARAM)line);
	}
	SendMessageA(lb,LB_SETCURSEL,SSel,0);
	SendMessageA(lb,WM_SETREDRAW,TRUE,0);
	InvalidateRect(lb,NULL,TRUE);
}

static void SceneUpdateStepLine(int i)
{
	char line[200];
	HWND lb=Ctl(IDC_STEPLIST);
	const FLYBY_SCENEEDIT_PART *part=Part();
	if(i<0 || i>=part->nStep)
	{
		return;
	}
	SceneStepLine(line,sizeof(line),i,&part->step[i]);
	SendMessageA(lb,LB_DELETESTRING,i,0);
	SendMessageA(lb,LB_INSERTSTRING,i,(LPARAM)line);
	SendMessageA(lb,LB_SETCURSEL,SSel,0);
}

/* Name, start, camera and Show of the current scene. */
static void SceneShowFields(void)
{
	const FLYBY_SCENEEDIT *sc=Scene();
	char txt[48];
	SetCtlText(IDC_SC_NAME,sc->name);
	NumText(txt,sizeof(txt),(double)sc->startHeight);
	SetCtlText(IDC_SC_START,txt);
	NumText(txt,sizeof(txt),(double)sc->startDist);
	SetCtlText(IDC_SC_DIST,txt);
	SendMessageA(Ctl(IDC_SC_CAMERA),CB_SETCURSEL,(WPARAM)sc->camera,0);
	SendMessageA(Ctl(IDC_SC_SHOW),BM_SETCHECK,(sc->show ? BST_CHECKED : BST_UNCHECKED),0);
}

static int FliesExtra=BI_FALSE;   /* The aircraft list ends with a line for a key the lineup doesn't have */

/* The aircraft being edited: which it is, its role, where it starts. */
static void SceneShowAircraft(void)
{
	static const int placeCtl[]={IDC_SC_PLACELABEL,IDC_SC_BACK,IDC_SC_BACKUNIT,IDC_SC_RIGHT,IDC_SC_RIGHTUNIT,IDC_SC_UP,IDC_SC_UPUNIT,
	                             IDC_SC_HDGLABEL,IDC_SC_HDG,IDC_SC_HDGUNIT};
	const FLYBY_SCENEEDIT *sc=Scene();
	const FLYBY_SCENEEDIT_PART *part=Part();
	int a,idx,lead=(SAir==0);
	char txt[160];

	for(a=0; a<FLYBY_SCENE_MAX_AIRCRAFT; a++)
	{
		SendMessageA(Ctl(IDC_SC_AIR1+a),BM_SETCHECK,(a==SAir ? BST_CHECKED : BST_UNCHECKED),0);
		EnableWindow(Ctl(IDC_SC_AIR1+a),a<sc->nAircraft);
	}

	/* Which aircraft: the lineup's, and one more line if the scene names
	   an aircraft this version doesn't have */
	idx=LineupIndex(part->aircraft);
	if(FliesExtra==BI_TRUE)
	{
		SendMessageA(Ctl(IDC_SC_FLIES),CB_DELETESTRING,(WPARAM)FlyByNumAircraft,0);
		FliesExtra=BI_FALSE;
	}
	if(idx<0)
	{
		snprintf(txt,sizeof(txt),"%s (not in this version)",part->aircraft);
		SendMessageA(Ctl(IDC_SC_FLIES),CB_ADDSTRING,0,(LPARAM)txt);
		FliesExtra=BI_TRUE;
		idx=FlyByNumAircraft;
	}
	SendMessageA(Ctl(IDC_SC_FLIES),CB_SETCURSEL,(WPARAM)idx,0);

	/* Its versions (swing wings spread or swept ...) */
	SendMessageA(Ctl(IDC_SC_VERSION),CB_RESETCONTENT,0,0);
	if(idx<FlyByNumAircraft && FlyByAircraft[idx].model[1]!=NULL)
	{
		for(a=0; a<FLYBY_MODELS_PER_AIRCRAFT; a++)
		{
			snprintf(txt,sizeof(txt),"Version %d",a+1);
			SendMessageA(Ctl(IDC_SC_VERSION),CB_ADDSTRING,0,(LPARAM)(FlyByAircraft[idx].version[a]!=NULL ? FlyByAircraft[idx].version[a] : txt));
		}
		SendMessageA(Ctl(IDC_SC_VERSION),CB_SETCURSEL,(WPARAM)((part->version>=0 && part->version<FLYBY_MODELS_PER_AIRCRAFT) ? part->version : 0),0);
		EnableWindow(Ctl(IDC_SC_VERSION),TRUE);
	}
	else
	{
		EnableWindow(Ctl(IDC_SC_VERSION),FALSE);
	}

	SetCtlText(IDC_SC_ROLE,part->name);
	SendMessageA(Ctl(IDC_SC_SMOKE),BM_SETCHECK,(part->smokeAlways ? BST_CHECKED : BST_UNCHECKED),0);
	SendMessageA(Ctl(IDC_SC_ENDS),BM_SETCHECK,(sc->endOn==SAir ? BST_CHECKED : BST_UNCHECKED),0);

	/* Where it starts: aircraft 2 and 3 are placed from aircraft 1 */
	for(a=0; a<(int)(sizeof(placeCtl)/sizeof(placeCtl[0])); a++)
	{
		ShowWindow(Ctl(placeCtl[a]),(lead ? SW_HIDE : SW_SHOW));
	}
	ShowWindow(Ctl(IDC_SC_LEADNOTE),(lead ? SW_SHOW : SW_HIDE));
	if(!lead)
	{
		NumText(txt,sizeof(txt),(double)part->back);
		SetCtlText(IDC_SC_BACK,txt);
		NumText(txt,sizeof(txt),(double)part->right);
		SetCtlText(IDC_SC_RIGHT,txt);
		NumText(txt,sizeof(txt),(double)part->up);
		SetCtlText(IDC_SC_UP,txt);
		AngleFieldText(txt,sizeof(txt),part->heading);
		SetCtlText(IDC_SC_HDG,txt);
	}

	snprintf(txt,sizeof(txt),"Steps of aircraft %d, flown in order%s",SAir+1,(sc->endOn==SAir ? " (they end the scene)" : ""));
	SetCtlText(IDC_STEPSLABEL,txt);
}

/* The Type list's line for a scene step. */
static int SceneTypeIndex(const FLYBY_SCENE_STEP *st)
{
	switch(st->kind)
	{
	case FLYBY_SCENE_SPEED:  return ED_TYPE_SPEED;
	case FLYBY_SCENE_FOLLOW: return ED_TYPE_FOLLOW;
	case FLYBY_SCENE_FORM:   return ED_TYPE_FORM;
	}
	return TypeIndex(&st->step);
}

static int WhoAircraft[FLYBY_SCENE_MAX_AIRCRAFT];   /* The aircraft behind each line of the "Whom" list */

/* The fields under the Type list: an ordinary step's as for a maneuver; a
   Speed step's m/s in the Amount box; Follow and Formation have rows of
   their own (whom, where, how long). */
static void SceneUpdateFields(void)
{
	static const int whoRow[]={IDC_SC_WHOLABEL,IDC_SC_WHO};
	static const int abcRow[]={IDC_SC_ALABEL,IDC_SC_A,IDC_SC_BLABEL,IDC_SC_B,IDC_SC_CLABEL,IDC_SC_C,IDC_SC_ABCUNIT};
	static const int secRow[]={IDC_SC_SECLABEL,IDC_SC_SEC,IDC_SC_SECUNIT};
	const FLYBY_SCENEEDIT *sc=Scene();
	const FLYBY_SCENE_STEP *st=SceneStep();
	int guided=(st!=NULL && (st->kind==FLYBY_SCENE_FOLLOW || st->kind==FLYBY_SCENE_FORM));
	int i;
	char txt[96];

	EnableWindow(Ctl(IDC_TYPE),st!=NULL);
	EnableWindow(Ctl(IDC_FIT),FALSE);   /* not shown with the scenes */

	/* The rows of the scene's own kinds */
	for(i=0; i<(int)(sizeof(whoRow)/sizeof(whoRow[0])); i++)
	{
		ShowWindow(Ctl(whoRow[i]),(guided ? SW_SHOW : SW_HIDE));
	}
	for(i=0; i<(int)(sizeof(abcRow)/sizeof(abcRow[0])); i++)
	{
		ShowWindow(Ctl(abcRow[i]),(guided ? SW_SHOW : SW_HIDE));
	}
	for(i=0; i<(int)(sizeof(secRow)/sizeof(secRow[0])); i++)
	{
		ShowWindow(Ctl(secRow[i]),(guided ? SW_SHOW : SW_HIDE));
	}
	/* The Amount row: not with those */
	ShowRow(IDC_AMOUNTLABEL,IDC_AMOUNT,IDC_AMOUNTUNIT,!guided);

	if(st==NULL)
	{
		SendMessageA(Ctl(IDC_TYPE),CB_SETCURSEL,(WPARAM)-1,0);
		EnableWindow(Ctl(IDC_AMOUNT),FALSE);
		SetCtlText(IDC_AMOUNT,"");
		SetCtlText(IDC_UNITS,"");
		SetCtlText(IDC_AMOUNTUNIT,"");
		ShowWindow(Ctl(IDC_UNITS),SW_HIDE);
		ShowWindow(Ctl(IDC_UNITSUNIT),SW_HIDE);
		ShowRow(IDC_RATELABEL,IDC_RATE,IDC_RATEUNIT,BI_FALSE);
		ShowRow(IDC_BSIZELABEL,IDC_BSIZE,IDC_BSIZEUNIT,BI_FALSE);
	}
	else if(st->kind==FLYBY_SCENE_NATIVE)
	{
		ShowStepFields(&st->step,BI_FALSE,BI_TRUE);
	}
	else
	{
		SendMessageA(Ctl(IDC_TYPE),CB_SETCURSEL,(WPARAM)SceneTypeIndex(st),0);
		ShowWindow(Ctl(IDC_UNITS),SW_HIDE);
		ShowWindow(Ctl(IDC_UNITSUNIT),SW_HIDE);
		ShowRow(IDC_RATELABEL,IDC_RATE,IDC_RATEUNIT,BI_FALSE);
		ShowRow(IDC_BSIZELABEL,IDC_BSIZE,IDC_BSIZEUNIT,BI_FALSE);
		if(st->kind==FLYBY_SCENE_SPEED)
		{
			EnableWindow(Ctl(IDC_AMOUNT),TRUE);
			NumText(txt,sizeof(txt),(double)st->a);
			SetCtlText(IDC_AMOUNT,txt);
			SetAmountUnitWidth(BI_TRUE);
			snprintf(txt,sizeof(txt),"m/s (%.0f to %.0f; 100 at the start)",(double)FLYBY_SCENE_MIN_SPEED,(double)FLYBY_SCENE_MAX_SPEED);
			SetCtlText(IDC_AMOUNTUNIT,txt);
		}
		else
		{
			/* Whom: the other aircraft of the scene */
			int n=0,sel=-1,a;
			SendMessageA(Ctl(IDC_SC_WHO),CB_RESETCONTENT,0,0);
			for(a=0; a<sc->nAircraft; a++)
			{
				if(a!=SAir)
				{
					int idx=LineupIndex(sc->aircraft[a].aircraft);
					snprintf(txt,sizeof(txt),"Aircraft %d (%.60s)",a+1,(idx>=0 ? FlyByAircraft[idx].name : sc->aircraft[a].aircraft));
					SendMessageA(Ctl(IDC_SC_WHO),CB_ADDSTRING,0,(LPARAM)txt);
					if(a==st->target)
					{
						sel=n;
					}
					WhoAircraft[n++]=a;
				}
			}
			SendMessageA(Ctl(IDC_SC_WHO),CB_SETCURSEL,(WPARAM)sel,0);

			/* Where: a station behind him on his path, or a spot beside him */
			if(st->kind==FLYBY_SCENE_FOLLOW)
			{
				/* "Behind [120] m, above [8] m" */
				SetCtlText(IDC_SC_ALABEL,"Behind");
				SetCtlText(IDC_SC_BLABEL,"m, above");
				SetCtlText(IDC_SC_CLABEL,"m");
				ShowWindow(Ctl(IDC_SC_C),SW_HIDE);
				ShowWindow(Ctl(IDC_SC_ABCUNIT),SW_HIDE);
			}
			else
			{
				/* "Back [30] m, right [40] m, above [0] m" */
				SetCtlText(IDC_SC_ALABEL,"Back");
				SetCtlText(IDC_SC_BLABEL,"m, right");
				SetCtlText(IDC_SC_CLABEL,"m, above");
				NumText(txt,sizeof(txt),(double)st->c);
				SetCtlText(IDC_SC_C,txt);
			}
			NumText(txt,sizeof(txt),(double)st->a);
			SetCtlText(IDC_SC_A,txt);
			NumText(txt,sizeof(txt),(double)st->b);
			SetCtlText(IDC_SC_B,txt);
			NumText(txt,sizeof(txt),(double)st->seconds);
			SetCtlText(IDC_SC_SEC,txt);
		}
	}
	SceneUpdateInfo();
}

static void SceneUpdateButtons(void)
{
	static FLYBY_SCENEEDIT base;   /* big: not on the stack */
	const FLYBY_SCENEEDIT *sc=Scene();
	const FLYBY_SCENEEDIT_PART *part=Part();
	int builtIn=SceneShipped(sc->key,&base);
	char txt[FLYBY_SCENELAYER_KEY_LEN+64];

	EnableWindow(Ctl(IDC_SC_NEW),SDoc.n<FLYBY_SCENELAYER_MAX_SCENE);
	EnableWindow(Ctl(IDC_SC_COPY),SDoc.n<FLYBY_SCENELAYER_MAX_SCENE);
	EnableWindow(Ctl(IDC_SC_DEL),builtIn!=BI_TRUE);   /* built-in: hide it instead */
	EnableWindow(Ctl(IDC_SC_RESTORE),builtIn==BI_TRUE && FlyBySceneEditSame(sc,&base)!=BI_TRUE);
	EnableWindow(Ctl(IDC_SC_ADDAIR),sc->nAircraft<FLYBY_SCENE_MAX_AIRCRAFT);
	EnableWindow(Ctl(IDC_SC_DELAIR),sc->nAircraft>2 && SAir>0);   /* the others are placed from the first */
	EnableWindow(Ctl(IDC_ADD),part->nStep<FLYBY_SCENE_MAX_STEPS);
	EnableWindow(Ctl(IDC_DELSTEP),SSel>=0 && part->nStep>1);
	EnableWindow(Ctl(IDC_STEPUP),SSel>0);
	EnableWindow(Ctl(IDC_STEPDOWN),SSel>=0 && SSel<part->nStep-1);
	EnableWindow(Ctl(IDC_UNDO),nUndo>0);
	EnableWindow(Ctl(IDC_REDO),nRedo>0);

	snprintf(txt,sizeof(txt),"Key: %s%s",sc->key,(builtIn==BI_TRUE ? "   (built-in; hide it, can't delete)" : "   (yours)"));
	SetCtlText(IDC_SC_KEY,txt);
}

static void SceneRefreshAll(void)
{
	SceneClamp();
	FillSceneList();
	SceneShowFields();
	SceneShowAircraft();
	FillSceneStepList();
	SceneUpdateFields();
	SceneUpdateButtons();
	UpdateStatus();
}

/* ---- what flying the scene shows about each step ---- */

#define ED_END_SCENE     0   /* still flying it when the scene ended */
#define ED_END_TIME      1
#define ED_END_OVERSHOT  2   /* the other aircraft ended up behind */
#define ED_END_SWAP      3   /* the other aircraft started to follow this one */
#define ED_END_OTHER     4

typedef struct
{
	int frames;                    /* 0: never flown */
	double vMin,vMax,yMin,yMax;    /* m/s, m */
	double rMin,rMax;              /* Follow, Formation: range to the other aircraft, m */
	int overshot,swapped;          /* seen while flying it */
	int ended;                     /* ED_END_... */
} EDSTEPFLOWN;

static EDSTEPFLOWN SFlown[FLYBY_SCENE_MAX_AIRCRAFT][FLYBY_SCENE_MAX_STEPS];
static int SFlownFrames=0;

static void SceneStepLeft(EDSTEPFLOWN *f,const FLYBY_SCENE_STEP *st)
{
	if(st->kind!=FLYBY_SCENE_FOLLOW && st->kind!=FLYBY_SCENE_FORM)
	{
		return;
	}
	if(f->overshot)
	{
		f->ended=ED_END_OVERSHOT;
	}
	else if(st->seconds>0.0 && (double)f->frames*(double)FLYBY_FRAME_TIME>=(double)st->seconds-0.15)
	{
		f->ended=ED_END_TIME;
	}
	else if(f->swapped)
	{
		f->ended=ED_END_SWAP;
	}
	else
	{
		f->ended=ED_END_OTHER;
	}
}

/* Flies the current scene as the screensaver does (once per change) and
   notes, for every step of every aircraft, how long it took and what the
   aircraft did in it. */
static void SceneFly(void)
{
	static FLYBY_SCENE_FLIGHT sf;        /* big: not on the stack */
	static FLYBY_SCENEEDIT flownFor;
	static int have=BI_FALSE;
	const FLYBY_SCENEEDIT *sc=Scene();
	BIPOSATT lead;
	int a,prev[FLYBY_SCENE_MAX_AIRCRAFT];

	if(have==BI_TRUE && memcmp(&flownFor,sc,sizeof(flownFor))==0)
	{
		return;
	}
	flownFor=*sc;
	have=BI_TRUE;
	memset(SFlown,0,sizeof(SFlown));
	SFlownFrames=0;
	if(sc->nAircraft<2)
	{
		return;
	}

	SceneMakeDef();
	BiSetPoint(&lead.p,0,SDef.startHeight+FlyBySceneLift(&SDef,NULL),SDef.startDist);
	lead.a.h=0x8000;
	lead.a.p=0;
	lead.a.b=0;
	FlyBySceneFlightBegin(&sf,&SDef,&lead);
	for(a=0; a<FLYBY_SCENE_MAX_AIRCRAFT; a++)
	{
		prev[a]=-1;
	}
	while(FlyBySceneFlightActive(&sf)==BI_TRUE)
	{
		FlyBySceneFlightFrame(&sf);
		for(a=0; a<sf.n; a++)
		{
			const FLYBY_SCENEEDIT_PART *part=&sc->aircraft[a];
			int c=FlyBySceneFlightStep(&sf,a);
			if(sf.fl[a].cur>=sf.nReal[a] || c<0 || c>=part->nStep)
			{
				c=-1;   /* its steps are flown: it flies straight on */
			}
			if(prev[a]>=0 && sf.overshot[a])
			{
				SFlown[a][prev[a]].overshot=1;
			}
			if(prev[a]>=0 && prev[a]!=c)
			{
				SceneStepLeft(&SFlown[a][prev[a]],&part->step[prev[a]]);
			}
			if(c>=0)
			{
				EDSTEPFLOWN *f=&SFlown[a][c];
				const FLYBY_SCENE_STEP *st=&part->step[c];
				double v=sqrt(sf.fl[a].v[0]*sf.fl[a].v[0]+sf.fl[a].v[1]*sf.fl[a].v[1]+sf.fl[a].v[2]*sf.fl[a].v[2]);
				double y=(double)sf.pos[a].p.y,r=0.0;
				int guided=((st->kind==FLYBY_SCENE_FOLLOW || st->kind==FLYBY_SCENE_FORM) && st->target>=0 && st->target<sf.n && st->target!=a);
				if(guided)
				{
					BIPOINT d;
					BiSubPoint(&d,&sf.pos[a].p,&sf.pos[st->target].p);
					r=(double)BiLengthPoint3(&d);
					if(sf.follows[st->target]==a)
					{
						f->swapped=1;
					}
				}
				if(f->frames==0)
				{
					f->vMin=f->vMax=v;
					f->yMin=f->yMax=y;
					f->rMin=f->rMax=r;
				}
				else
				{
					f->vMin=(v<f->vMin ? v : f->vMin);
					f->vMax=(v>f->vMax ? v : f->vMax);
					f->yMin=(y<f->yMin ? y : f->yMin);
					f->yMax=(y>f->yMax ? y : f->yMax);
					f->rMin=(r<f->rMin ? r : f->rMin);
					f->rMax=(r>f->rMax ? r : f->rMax);
				}
				f->frames++;
			}
			prev[a]=c;
		}
	}
	SFlownFrames=(int)sf.frame;
}

/* The info lines: what the picked step does when the scene is flown. */
static void SceneUpdateInfo(void)
{
	const FLYBY_SCENE_STEP *st=SceneStep();
	const EDSTEPFLOWN *f;
	char txt[320],what[128],whole[128],num[32];

	if(st==NULL)
	{
		SetInfo("Pick a step in the list to change it.",BI_FALSE);
		return;
	}
	SceneFly();
	f=&SFlown[SAir][SSel];
	if(st->kind==FLYBY_SCENE_SPEED)
	{
		NumText(num,sizeof(num),(double)st->a);
		snprintf(txt,sizeof(txt),"Holds %s m/s from here on, outside stunts.\r\nUntil its first Speed step an aircraft holds 100 m/s.",num);
	}
	else if(f->frames==0)
	{
		snprintf(txt,sizeof(txt),"Not flown: the scene ends before this step,\r\nor the step ends at once.");
	}
	else if(st->kind==FLYBY_SCENE_NATIVE)
	{
		snprintf(whole,sizeof(whole),"Scene: %d frames (%.1f s), flown by the flight model.",SFlownFrames,(double)SFlownFrames*0.1);
		StepWhat(what,sizeof(what),&st->step,whole);
		snprintf(txt,sizeof(txt),"%d frames (%.1f s): %.0f-%.0f m/s, %.0f-%.0f m high.\r\n%s",
		    f->frames,(double)f->frames*0.1,f->vMin,f->vMax,f->yMin,f->yMax,what);
	}
	else
	{
		switch(f->ended)
		{
		case ED_END_TIME:
			BiStrCopy(what,sizeof(what),"Ended after its time.");
			break;
		case ED_END_OVERSHOT:
			snprintf(what,sizeof(what),"Ended when aircraft %d ended up behind (an overshoot).",st->target+1);
			break;
		case ED_END_SWAP:
			snprintf(what,sizeof(what),"Ended when aircraft %d started to follow this one.",st->target+1);
			break;
		case ED_END_OTHER:
			BiStrCopy(what,sizeof(what),"Ended before the scene did.");
			break;
		default:
			BiStrCopy(what,sizeof(what),"Flown to the end of the scene.");
			break;
		}
		snprintf(txt,sizeof(txt),"%d frames (%.1f s): %.0f to %.0f m from aircraft %d.\r\n%s",
		    f->frames,(double)f->frames*0.1,f->rMin,f->rMax,st->target+1,what);
	}
	SetInfo(txt,BI_FALSE);
}

/* ---- actions ---- */

static void PickScene(int i)
{
	if(i<0 || i>=SDoc.n)
	{
		return;
	}
	TypingField=0;
	SCur=i;
	SAir=0;
	SSel=-1;
	if(EdWnd!=NULL)
	{
		SendMessageA(Ctl(IDC_SC_LIST),LB_SETCURSEL,(WPARAM)SCur,0);
		SceneShowFields();
		SceneShowAircraft();
		FillSceneStepList();
		SceneUpdateFields();
	}
	Changed(ED_CHANGED_CURRENT);
}

static void PickAircraft(int a)
{
	if(a<0 || a>=Scene()->nAircraft || a==SAir)
	{
		SceneShowAircraft();   /* the buttons as they were */
		return;
	}
	TypingField=0;
	SAir=a;
	SSel=-1;
	SceneShowAircraft();
	FillSceneStepList();
	SceneUpdateFields();
	Changed(ED_PICKED_AIRCRAFT);
}

static void ScenePickStep(int i)
{
	TypingField=0;
	SSel=i;
	SceneClamp();
	SceneUpdateFields();
	Changed(ED_PICKED_STEP);
}

static void NewScene(int copy)
{
	int at;
	if(SDoc.n>=FLYBY_SCENELAYER_MAX_SCENE)
	{
		return;
	}
	BeginEdit(0);
	at=FlyBySceneListAdd(&SDoc,(copy==BI_TRUE ? Scene() : NULL),&SLayer);
	if(at<0)
	{
		return;
	}
	SCur=at;
	SAir=0;
	SSel=-1;
	SceneRefreshAll();
	Changed(ED_CHANGED_CURRENT|ED_CHANGED_LIST);
	SetFocus(Ctl(IDC_SC_NAME));
	SendMessageA(Ctl(IDC_SC_NAME),EM_SETSEL,0,-1);
}

static void DeleteScene(void)
{
	char msg[FLYBY_SCENELAYER_NAME_LEN+128];
	if(SDoc.n<=1 || SceneShipped(Scene()->key,NULL)==BI_TRUE)
	{
		return;
	}
	snprintf(msg,sizeof(msg),"Delete \"%s\"?\n\nUndo can bring it back until you close this window.",Scene()->name);
	if(MessageBoxA(EdWnd,msg,"Delete scene",MB_YESNO|MB_ICONQUESTION)!=IDYES)
	{
		return;
	}
	BeginEdit(0);
	FlyBySceneListDelete(&SDoc,SCur);
	SAir=0;
	SSel=-1;
	SceneRefreshAll();
	Changed(ED_CHANGED_CURRENT|ED_CHANGED_LIST);
}

/* Back to the built-in version. */
static void RestoreScene(void)
{
	static FLYBY_SCENEEDIT base;
	if(SceneShipped(Scene()->key,&base)!=BI_TRUE)
	{
		return;
	}
	BeginEdit(0);
	*Scene()=base;
	SSel=-1;
	SceneRefreshAll();
	Changed(ED_CHANGED_STEPS|ED_CHANGED_LIST);
}

static void AddAircraft(void)
{
	int a;
	if(Scene()->nAircraft>=FLYBY_SCENE_MAX_AIRCRAFT)
	{
		return;
	}
	BeginEdit(0);
	a=FlyBySceneAddAircraft(Scene());
	if(a<0)
	{
		return;
	}
	SAir=a;
	SSel=-1;
	SceneRefreshAll();
	Changed(ED_CHANGED_STEPS);
}

static void RemoveAircraft(void)
{
	FLYBY_SCENEEDIT *sc=Scene();
	char msg[400],more[160];
	int on,idx;
	if(sc->nAircraft<=2 || SAir<1)
	{
		return;
	}
	on=FlyBySceneStepsOn(sc,SAir);
	idx=LineupIndex(Part()->aircraft);
	more[0]=0;
	if(on>0)
	{
		snprintf(more,sizeof(more),"\n%d step%s of the other aircraft follow%s it: %s taken out too.",on,(on==1 ? "" : "s"),(on==1 ? "s" : ""),(on==1 ? "it is" : "they are"));
	}
	snprintf(msg,sizeof(msg),"Take aircraft %d (%.60s) out of \"%s\"?%s\n\nUndo can bring it back until you close this window.",
	         SAir+1,(idx>=0 ? FlyByAircraft[idx].name : Part()->aircraft),sc->name,more);
	if(MessageBoxA(EdWnd,msg,"Remove aircraft",MB_YESNO|MB_ICONQUESTION)!=IDYES)
	{
		return;
	}
	BeginEdit(0);
	if(FlyBySceneRemoveAircraft(sc,SAir)!=BI_OK)
	{
		return;
	}
	SSel=-1;
	SceneRefreshAll();   /* SAir: the aircraft that moved up, or the last one */
	Changed(ED_CHANGED_STEPS);
}

static void SceneAddStep(void)
{
	FLYBY_SCENEEDIT_PART *part=Part();
	FLYBY_SCENE_STEP st;
	int at,i;
	if(part->nStep>=FLYBY_SCENE_MAX_STEPS)
	{
		return;
	}
	if(SSel>=0 && SSel<part->nStep)
	{
		st=part->step[SSel];
		at=SSel+1;
	}
	else
	{
		FlyBySceneStepDefault(&st,FLYBY_SCENE_NATIVE,-1);
		at=part->nStep;
	}
	BeginEdit(0);
	for(i=part->nStep; i>at; i--)
	{
		part->step[i]=part->step[i-1];
	}
	part->step[at]=st;
	part->nStep++;
	SSel=at;
	FillSceneStepList();
	SceneUpdateFields();
	Changed(ED_CHANGED_STEPS|ED_PICKED_STEP);
}

static void SceneDeleteStep(void)
{
	FLYBY_SCENEEDIT_PART *part=Part();
	int i;
	if(SSel<0 || SSel>=part->nStep || part->nStep<=1)
	{
		return;   /* an aircraft keeps at least one step */
	}
	BeginEdit(0);
	for(i=SSel; i<part->nStep-1; i++)
	{
		part->step[i]=part->step[i+1];
	}
	part->nStep--;
	if(SSel>=part->nStep)
	{
		SSel=part->nStep-1;
	}
	FillSceneStepList();
	SceneUpdateFields();
	Changed(ED_CHANGED_STEPS|(SSel>=0 ? ED_PICKED_STEP : 0));
}

static void SceneMoveStep(int d)
{
	FLYBY_SCENEEDIT_PART *part=Part();
	FLYBY_SCENE_STEP tmp;
	int to=SSel+d;
	if(SSel<0 || SSel>=part->nStep || to<0 || to>=part->nStep)
	{
		return;
	}
	BeginEdit(0);
	tmp=part->step[SSel];
	part->step[SSel]=part->step[to];
	part->step[to]=tmp;
	SSel=to;
	FillSceneStepList();
	SceneUpdateFields();
	Changed(ED_CHANGED_STEPS|ED_PICKED_STEP);
}

static void SceneTypeChanged(void)
{
	int idx=(int)SendMessageA(Ctl(IDC_TYPE),CB_GETCURSEL,0,0);
	FLYBY_SCENE_STEP *st=SceneStep();
	FLYBY_SCENE_STEP was;
	if(st==NULL || idx<0 || idx>=ED_NTYPE+ED_NSCENETYPE || idx==SceneTypeIndex(st))
	{
		return;
	}
	BeginEdit(0);
	was=*st;
	if(idx<ED_NTYPE)
	{
		if(st->kind!=FLYBY_SCENE_NATIVE)
		{
			FlyBySceneStepDefault(st,FLYBY_SCENE_NATIVE,-1);   /* straight ahead, then the kind picked */
		}
		SetType(&st->step,idx);
	}
	else
	{
		int kind=(idx==ED_TYPE_SPEED ? FLYBY_SCENE_SPEED : (idx==ED_TYPE_FOLLOW ? FLYBY_SCENE_FOLLOW : FLYBY_SCENE_FORM));
		FlyBySceneStepDefault(st,kind,(SAir==0 ? 1 : 0));
		if(kind!=FLYBY_SCENE_SPEED && (was.kind==FLYBY_SCENE_FOLLOW || was.kind==FLYBY_SCENE_FORM))
		{
			/* From one to the other: the same aircraft, as far back, as high, for as long */
			st->target=was.target;
			st->seconds=was.seconds;
			if(kind==FLYBY_SCENE_FORM)
			{
				st->a=was.a;
				st->b=0.0;
				st->c=was.b;
			}
			else
			{
				st->a=(was.a>0.0 ? was.a : 0.0);
				st->b=was.c;
			}
		}
	}
	SceneUpdateStepLine(SSel);
	SceneUpdateFields();
	Changed(ED_CHANGED_STEPS);
}

/* A number field of the scene, of the aircraft or of the picked step:
   where it is kept and what it may hold. */
typedef struct
{
	real *v;
	double lo,hi;
	char bad[160];        /* what to say when the number is outside them */
	int line;             /* the step's line in the list shows it */
} EDSCFIELD;

static int SceneField(int id,EDSCFIELD *f)
{
	FLYBY_SCENEEDIT *sc=Scene();
	FLYBY_SCENEEDIT_PART *part=Part();
	FLYBY_SCENE_STEP *st=SceneStep();
	int follow=(st!=NULL && st->kind==FLYBY_SCENE_FOLLOW),form=(st!=NULL && st->kind==FLYBY_SCENE_FORM);
	f->line=BI_FALSE;
	switch(id)
	{
	case IDC_SC_START:
		f->v=&sc->startHeight;
		f->lo=FLYBY_MIN_START_HEIGHT;
		f->hi=FLYBY_MAX_START_HEIGHT;
		snprintf(f->bad,sizeof(f->bad),"The start height must be %.0f to %.0f m.",f->lo,f->hi);
		return BI_TRUE;
	case IDC_SC_DIST:
		f->v=&sc->startDist;
		f->lo=FLYBY_SCENE_MIN_DIST;
		f->hi=FLYBY_SCENE_MAX_DIST;
		snprintf(f->bad,sizeof(f->bad),"Aircraft 1 starts %.0f to %.0f m from the field center.",f->lo,f->hi);
		return BI_TRUE;
	case IDC_SC_BACK:
	case IDC_SC_RIGHT:
	case IDC_SC_UP:
		if(SAir==0)
		{
			return BI_FALSE;
		}
		f->v=(id==IDC_SC_BACK ? &part->back : (id==IDC_SC_RIGHT ? &part->right : &part->up));
		f->lo=-FLYBY_SCENE_MAX_PLACE;
		f->hi=FLYBY_SCENE_MAX_PLACE;
		snprintf(f->bad,sizeof(f->bad),"The start place: %.0f to %.0f m each way (minus = ahead, left, below).",f->lo,f->hi);
		return BI_TRUE;
	case IDC_AMOUNT:
		if(st==NULL || st->kind!=FLYBY_SCENE_SPEED)
		{
			return BI_FALSE;
		}
		f->v=&st->a;
		f->lo=FLYBY_SCENE_MIN_SPEED;
		f->hi=FLYBY_SCENE_MAX_SPEED;
		snprintf(f->bad,sizeof(f->bad),"The speed must be %.0f to %.0f m/s.",f->lo,f->hi);
		f->line=BI_TRUE;
		return BI_TRUE;
	case IDC_SC_A:
		if(!follow && !form)
		{
			return BI_FALSE;
		}
		f->v=&st->a;
		f->lo=(follow ? 0.0 : -FLYBY_SCENE_MAX_OFFSET);
		f->hi=(follow ? FLYBY_SCENE_MAX_BEHIND : FLYBY_SCENE_MAX_OFFSET);
		if(follow)
		{
			snprintf(f->bad,sizeof(f->bad),"Behind: %.0f to %.0f m.",f->lo,f->hi);
		}
		else
		{
			snprintf(f->bad,sizeof(f->bad),"Back: %.0f to %.0f m (minus = ahead).",f->lo,f->hi);
		}
		f->line=BI_TRUE;
		return BI_TRUE;
	case IDC_SC_B:
		if(!follow && !form)
		{
			return BI_FALSE;
		}
		f->v=&st->b;
		f->lo=-FLYBY_SCENE_MAX_OFFSET;
		f->hi=FLYBY_SCENE_MAX_OFFSET;
		if(follow)
		{
			snprintf(f->bad,sizeof(f->bad),"Above: %.0f to %.0f m (minus = below).",f->lo,f->hi);
		}
		else
		{
			snprintf(f->bad,sizeof(f->bad),"Right: %.0f to %.0f m (minus = left).",f->lo,f->hi);
		}
		f->line=BI_TRUE;
		return BI_TRUE;
	case IDC_SC_C:
		if(!form)
		{
			return BI_FALSE;
		}
		f->v=&st->c;
		f->lo=-FLYBY_SCENE_MAX_OFFSET;
		f->hi=FLYBY_SCENE_MAX_OFFSET;
		snprintf(f->bad,sizeof(f->bad),"Above: %.0f to %.0f m (minus = below).",f->lo,f->hi);
		f->line=BI_TRUE;
		return BI_TRUE;
	case IDC_SC_SEC:
		if(!follow && !form)
		{
			return BI_FALSE;
		}
		f->v=&st->seconds;
		f->lo=0.0;
		f->hi=FLYBY_SCENE_MAX_SECONDS;
		snprintf(f->bad,sizeof(f->bad),"The time must be %.0f to %.0f s (0 = to the end of the scene).",f->lo,f->hi);
		f->line=BI_TRUE;
		return BI_TRUE;
	}
	return BI_FALSE;
}

static void SceneNumberTyped(int id)
{
	EDSCFIELD f;
	double v;
	if(SceneField(id,&f)!=BI_TRUE)
	{
		return;
	}
	if(ReadNumber(id,&v)!=BI_OK)
	{
		SetInfo("Type a number.",BI_TRUE);
		return;
	}
	if(!(v>=f.lo && v<=f.hi))
	{
		SetInfo(f.bad,BI_TRUE);
		return;
	}
	if((double)*f.v!=v)
	{
		BeginEdit(id);
		*f.v=(real)v;
		if(f.line==BI_TRUE)
		{
			SceneUpdateStepLine(SSel);
		}
		Changed(ED_CHANGED_STEPS);
	}
	SceneUpdateInfo();
}

/* The Amount box of a Speed step. BI_FALSE: not a Speed step. */
static int SceneAmountTyped(void)
{
	const FLYBY_SCENE_STEP *st=SceneStep();
	if(st==NULL || st->kind!=FLYBY_SCENE_SPEED)
	{
		return BI_FALSE;
	}
	SceneNumberTyped(IDC_AMOUNT);
	return BI_TRUE;
}

/* Start heading of aircraft 2 or 3, in degrees to the left of aircraft 1's. */
static void SceneHeadingTyped(void)
{
	FLYBY_SCENEEDIT_PART *part=Part();
	double v;
	long units;
	if(SAir==0)
	{
		return;
	}
	if(ReadNumber(IDC_SC_HDG,&v)!=BI_OK)
	{
		SetInfo("Type a number.",BI_TRUE);
		return;
	}
	if(!(v>=-360.0 && v<=360.0))
	{
		SetInfo("The heading: -360 to 360 degrees (180 = the opposite way to aircraft 1).",BI_TRUE);
		return;
	}
	units=(long)floor(v*65536.0/360.0+0.5);
	if(units!=part->heading)
	{
		BeginEdit(IDC_SC_HDG);
		part->heading=units;
		Changed(ED_CHANGED_STEPS);
	}
	SceneUpdateInfo();
}

static void SceneNameTyped(void)
{
	char txt[FLYBY_SCENELAYER_NAME_LEN+16],name[FLYBY_SCENELAYER_NAME_LEN];
	GetWindowTextA(Ctl(IDC_SC_NAME),txt,sizeof(txt));
	FlyBySceneSetText(name,(int)sizeof(name),txt);
	if(name[0]==0 || strcmp(name,Scene()->name)==0)
	{
		return;
	}
	BeginEdit(IDC_SC_NAME);
	BiStrCopy(Scene()->name,sizeof(Scene()->name),name);
	UpdateSceneLine(SCur);
	Changed(ED_CHANGED_LIST);
}

/* What the aircraft is in the scene ("Defender"); may be left empty. */
static void SceneRoleTyped(void)
{
	char txt[FLYBY_SCENELAYER_NAME_LEN+16],name[FLYBY_SCENELAYER_NAME_LEN];
	GetWindowTextA(Ctl(IDC_SC_ROLE),txt,sizeof(txt));
	FlyBySceneSetText(name,(int)sizeof(name),txt);
	if(strcmp(name,Part()->name)==0)
	{
		return;
	}
	BeginEdit(IDC_SC_ROLE);
	BiStrCopy(Part()->name,sizeof(Part()->name),name);
	Changed(ED_CHANGED_LIST);
}

/* Another aircraft of the lineup flies in this place. */
static void SceneFliesChanged(void)
{
	FLYBY_SCENEEDIT_PART *part=Part();
	int idx=(int)SendMessageA(Ctl(IDC_SC_FLIES),CB_GETCURSEL,0,0);
	if(idx<0 || idx>=FlyByNumAircraft || strcmp(part->aircraft,FlyByAircraft[idx].key)==0)
	{
		return;
	}
	BeginEdit(0);
	BiStrCopy(part->aircraft,sizeof(part->aircraft),FlyByAircraft[idx].key);
	if(part->version<0 || part->version>=FLYBY_MODELS_PER_AIRCRAFT || FlyByAircraft[idx].model[part->version]==NULL)
	{
		part->version=0;
	}
	SceneShowAircraft();
	SceneUpdateFields();
	Changed(ED_CHANGED_STEPS);
}

static void SceneVersionChanged(void)
{
	FLYBY_SCENEEDIT_PART *part=Part();
	int idx=LineupIndex(part->aircraft);
	int v=(int)SendMessageA(Ctl(IDC_SC_VERSION),CB_GETCURSEL,0,0);
	if(idx<0 || v<0 || v>=FLYBY_MODELS_PER_AIRCRAFT || FlyByAircraft[idx].model[v]==NULL || v==part->version)
	{
		return;
	}
	BeginEdit(0);
	part->version=v;
	Changed(ED_CHANGED_STEPS);
}

static void SceneCameraChanged(void)
{
	int c=(int)SendMessageA(Ctl(IDC_SC_CAMERA),CB_GETCURSEL,0,0);
	if(c<0 || c>=FLYBY_SCENE_NUM_CAMERA || c==Scene()->camera)
	{
		return;
	}
	BeginEdit(0);
	Scene()->camera=c;
	Changed(ED_CHANGED_STEPS);
}

/* Follow / Formation: another aircraft to fly on. */
static void SceneWhoChanged(void)
{
	FLYBY_SCENE_STEP *st=SceneStep();
	int i=(int)SendMessageA(Ctl(IDC_SC_WHO),CB_GETCURSEL,0,0);
	int n=Scene()->nAircraft-1;
	if(st==NULL || (st->kind!=FLYBY_SCENE_FOLLOW && st->kind!=FLYBY_SCENE_FORM) || i<0 || i>=n || WhoAircraft[i]==st->target || WhoAircraft[i]==SAir)
	{
		return;
	}
	BeginEdit(0);
	st->target=WhoAircraft[i];
	SceneUpdateStepLine(SSel);
	Changed(ED_CHANGED_STEPS);
	SceneUpdateInfo();
}

/* A scene control's message: BI_TRUE if it was one. */
static int SceneCommand(int id,int code)
{
	switch(id)
	{
	case IDC_SC_LIST:
		if(code==LBN_SELCHANGE)
		{
			int i=(int)SendMessageA(Ctl(IDC_SC_LIST),LB_GETCURSEL,0,0);
			if(i>=0 && i!=SCur)
			{
				PickScene(i);
			}
		}
		return BI_TRUE;
	case IDC_SC_SHOW:
		if(code==BN_CLICKED)
		{
			int on=(SendMessageA(Ctl(IDC_SC_SHOW),BM_GETCHECK,0,0)==BST_CHECKED);
			if((Scene()->show!=0)!=on)
			{
				BeginEdit(0);
				Scene()->show=on;
				UpdateSceneLine(SCur);
				Changed(ED_CHANGED_LIST);
			}
		}
		return BI_TRUE;
	case IDC_SC_SMOKE:
		if(code==BN_CLICKED)
		{
			int on=(SendMessageA(Ctl(IDC_SC_SMOKE),BM_GETCHECK,0,0)==BST_CHECKED);
			if((Part()->smokeAlways!=0)!=on)
			{
				BeginEdit(0);
				Part()->smokeAlways=on;
				Changed(ED_CHANGED_STEPS);
			}
		}
		return BI_TRUE;
	case IDC_SC_ENDS:
		if(code==BN_CLICKED)
		{
			/* One aircraft ends the scene: ticking another one moves it;
			   unticking does nothing. */
			if(Scene()->endOn!=SAir)
			{
				BeginEdit(0);
				Scene()->endOn=SAir;
				Changed(ED_CHANGED_STEPS);
			}
			SceneShowAircraft();
			SceneUpdateInfo();
		}
		return BI_TRUE;
	case IDC_SC_NAME:
		if(code==EN_CHANGE && Updating!=BI_TRUE)
		{
			SceneNameTyped();
		}
		else if(code==EN_KILLFOCUS)
		{
			SetCtlText(IDC_SC_NAME,Scene()->name);   /* the name as kept */
			TypingField=0;
		}
		return BI_TRUE;
	case IDC_SC_ROLE:
		if(code==EN_CHANGE && Updating!=BI_TRUE)
		{
			SceneRoleTyped();
		}
		else if(code==EN_KILLFOCUS)
		{
			SetCtlText(IDC_SC_ROLE,Part()->name);
			TypingField=0;
		}
		return BI_TRUE;
	case IDC_SC_START:
	case IDC_SC_DIST:
		if(code==EN_CHANGE && Updating!=BI_TRUE)
		{
			SceneNumberTyped(id);
		}
		else if(code==EN_KILLFOCUS)
		{
			TypingField=0;
			SceneShowFields();   /* drop anything that was not valid */
			SceneUpdateInfo();
		}
		return BI_TRUE;
	case IDC_SC_BACK:
	case IDC_SC_RIGHT:
	case IDC_SC_UP:
	case IDC_SC_HDG:
		if(code==EN_CHANGE && Updating!=BI_TRUE)
		{
			if(id==IDC_SC_HDG)
			{
				SceneHeadingTyped();
			}
			else
			{
				SceneNumberTyped(id);
			}
		}
		else if(code==EN_KILLFOCUS)
		{
			TypingField=0;
			SceneShowAircraft();
			SceneUpdateInfo();
		}
		return BI_TRUE;
	case IDC_SC_A:
	case IDC_SC_B:
	case IDC_SC_C:
	case IDC_SC_SEC:
		if(code==EN_CHANGE && Updating!=BI_TRUE)
		{
			SceneNumberTyped(id);
		}
		else if(code==EN_KILLFOCUS)
		{
			TypingField=0;
			SceneUpdateFields();
		}
		return BI_TRUE;
	case IDC_SC_CAMERA:
		if(code==CBN_SELCHANGE)
		{
			SceneCameraChanged();
		}
		return BI_TRUE;
	case IDC_SC_FLIES:
		if(code==CBN_SELCHANGE)
		{
			SceneFliesChanged();
		}
		return BI_TRUE;
	case IDC_SC_VERSION:
		if(code==CBN_SELCHANGE)
		{
			SceneVersionChanged();
		}
		return BI_TRUE;
	case IDC_SC_WHO:
		if(code==CBN_SELCHANGE)
		{
			SceneWhoChanged();
		}
		return BI_TRUE;
	case IDC_SC_AIR1:
	case IDC_SC_AIR2:
	case IDC_SC_AIR3:
		if(code==BN_CLICKED)
		{
			PickAircraft(id-IDC_SC_AIR1);
		}
		return BI_TRUE;
	case IDC_SC_NEW:     NewScene(BI_FALSE);  return BI_TRUE;
	case IDC_SC_COPY:    NewScene(BI_TRUE);   return BI_TRUE;
	case IDC_SC_DEL:     DeleteScene();       return BI_TRUE;
	case IDC_SC_RESTORE: RestoreScene();      return BI_TRUE;
	case IDC_SC_ADDAIR:  AddAircraft();       return BI_TRUE;
	case IDC_SC_DELAIR:  RemoveAircraft();    return BI_TRUE;
	}
	return BI_FALSE;
}

/***************************************************************************/
/* Saving and loading */

static int AskTablePath(HWND parent)
{
	OPENFILENAMEA ofn;
	char fn[BI_PATH_LEN]="maneuver_table.h";
	memset(&ofn,0,sizeof(ofn));
	ofn.lStructSize=sizeof(ofn);
	ofn.hwndOwner=parent;
	ofn.lpstrFilter="Maneuver table (maneuver_table.h)\0*.h\0All files\0*.*\0";
	ofn.lpstrFile=fn;
	ofn.nMaxFile=sizeof(fn);
	ofn.lpstrTitle="Save the maneuver table (flyby2_s\\maneuver_table.h)";
	ofn.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
	ofn.lpstrDefExt="h";
	if(GetSaveFileNameA(&ofn)!=TRUE)
	{
		return BI_ERR;
	}
	BiStrCopy(TablePath,sizeof(TablePath),fn);
	return BI_OK;
}

int EdSave(void)
{
	char err[BI_PATH_LEN+256];
	HWND parent=(EdWnd!=NULL ? EdWnd : NULL);
	if(TablePath[0]==0 && AskTablePath(parent)!=BI_OK)
	{
		return BI_ERR;
	}
	if(MtSaveFile(&Doc,TablePath,err,sizeof(err))!=BI_OK)
	{
		MessageBoxA(parent,err,"Could not save",MB_OK|MB_ICONERROR);
		return BI_ERR;
	}
	SavedDoc=Doc;
	LoadNote[0]=0;
	if(EdWnd!=NULL)
	{
		UpdateButtons();
		UpdateStatus();
	}
	if(Notify!=NULL)
	{
		(*Notify)(ED_CHANGED_STATUS);
	}
	return BI_OK;
}

void EdReload(void)
{
	MTLIST *tmp;
	char err[BI_PATH_LEN+256];
	if(TablePath[0]==0)
	{
		return;
	}
	if(EdModified()==BI_TRUE &&
	   MessageBoxA(EdWnd,"Throw away the unsaved changes and read the file again?\n\n(Undo can bring them back.)",
	               "Reload",MB_YESNO|MB_ICONQUESTION)!=IDYES)
	{
		return;
	}
	tmp=(MTLIST *)malloc(sizeof(MTLIST));
	if(tmp==NULL)
	{
		return;
	}
	if(MtLoadFile(tmp,TablePath,err,sizeof(err))!=BI_OK)
	{
		MessageBoxA(EdWnd,err,"Could not read the table",MB_OK|MB_ICONERROR);
		free(tmp);
		return;
	}
	BeginEdit(0);
	Doc=*tmp;
	SavedDoc=*tmp;
	free(tmp);
	LoadNote[0]=0;
	Sel=-1;
	RefreshAll();
	Changed(ED_CHANGED_CURRENT|ED_CHANGED_LIST);
}

static int ManeuversModified(void)
{
	return (MtEqual(&Doc,&SavedDoc)==BI_TRUE ? BI_FALSE : BI_TRUE);
}

int EdScenesModified(void)
{
	return ((HaveScenes==BI_TRUE && ScenesSame(&SDoc,&SSaved)!=BI_TRUE) ? BI_TRUE : BI_FALSE);
}

int EdModified(void)
{
	return ((ManeuversModified()==BI_TRUE || EdScenesModified()==BI_TRUE) ? BI_TRUE : BI_FALSE);
}

int EdOkToQuit(HWND parent)
{
	int r;
	if(EdModified()!=BI_TRUE)
	{
		return BI_TRUE;
	}
	r=MessageBoxA(parent,"Save the changes to the maneuver table?","FLYBY2 Flight Path Viewer",MB_YESNOCANCEL|MB_ICONQUESTION);
	if(r==IDCANCEL)
	{
		return BI_FALSE;
	}
	if(r==IDYES)
	{
		return (EdSave()==BI_OK ? BI_TRUE : BI_FALSE);
	}
	return BI_TRUE;
}

/***************************************************************************/
/* Window */

static HWND MakeCtl(const char *cls,const char *txt,DWORD style,DWORD exStyle,int x,int y,int w,int h,int id)
{
	HWND c=CreateWindowExA(exStyle,cls,txt,WS_CHILD|WS_VISIBLE|style,x,y,w,h,EdWnd,(HMENU)(INT_PTR)id,
	                       (HINSTANCE)GetWindowLongPtrA(EdWnd,GWLP_HINSTANCE),NULL);
	SendMessageA(c,WM_SETFONT,(WPARAM)EdFont,TRUE);
	return c;
}

/* Where the controls are. With the scenes there are two layouts in the
   one window: the lists and fields of the maneuvers, or those of the
   scenes; the step list, the fields of the picked step and the buttons at
   the bottom are the same controls in both, at their own places. */
#define ED_MAX_CTL   (IDC_ED_END-IDC_MANLIST)
#define ED_STYLE     (WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN)
#define ED_EXSTYLE   (WS_EX_TOOLWINDOW|WS_EX_CONTROLPARENT)
#define ED_BOTTOM_H  94   /* Undo ... Cancel, the status lines, the path line and a margin */
#define ED_LINE_H    15   /* a line of text in the status */
#define ED_NOTE_CHARS 44  /* a note's line, counted in characters before the font exists
                             (a line of the window holds more of the dialog font's) */

/* The lines the note above the status takes (what the host said when it
   opened the window, or why the table file wasn't read). The status is
   that much taller, so a note never pushes the status out of sight. */
static int NoteLines(void)
{
	int len=(int)strlen(LoadNote);
	return (len>0 ? (len+ED_NOTE_CHARS-1)/ED_NOTE_CHARS : 0);
}

typedef struct
{
	int on;            /* the control is there in this mode */
	int x,y,w,h;
} EDPLACE;

static EDPLACE Lay[2][ED_MAX_CTL];
static unsigned char Made[ED_MAX_CTL];
static int LayMode=ED_MODE_MANEUVERS;   /* the layout being made */
static int LayDry=BI_FALSE;             /* only measuring */

/* What PlanLayout works out for this screen */
static int LayTop=8;                    /* y of the first row under the switch */
static int LayContent=0;                /* height from there to the bottom buttons */
static int LayListH=ED_LIST_H,LayStepsH=ED_STEPS_H;
static int LaySceneListH=ED_SCENES_H,LaySceneStepsH=ED_SCSTEPS_H_MIN;
static int ClientH=0;

/* A control's place in the layout being made; the control is created the
   first time it is placed. */
static void Put(const char *cls,const char *txt,DWORD style,DWORD exStyle,int x,int y,int w,int h,int id)
{
	int k=id-IDC_MANLIST;
	EDPLACE *p;
	if(LayDry==BI_TRUE || k<0 || k>=ED_MAX_CTL)
	{
		return;
	}
	p=&Lay[LayMode][k];
	p->on=1;
	p->x=x;
	p->y=y;
	p->w=w;
	p->h=h;
	if(Made[k]==0)
	{
		MakeCtl(cls,txt,style,exStyle,x,y,w,h,id);
		Made[k]=1;
	}
}

static void Label(const char *txt,int x,int y,int w,int id)
{
	Put("STATIC",txt,SS_LEFT,0,x,y,w,18,id);
}

static void Button(const char *txt,int x,int y,int w,int id)
{
	Put("BUTTON",txt,BS_PUSHBUTTON|WS_TABSTOP,0,x,y,w,26,id);
}

static void Field(int x,int y,int w,int id)
{
	Put("EDIT","",ES_AUTOHSCROLL|WS_TABSTOP,WS_EX_CLIENTEDGE,x,y,w,22,id);
}

/* Four buttons across the window, 6 apart. */
static void Four(int y,const char *t0,int id0,const char *t1,int id1,const char *t2,int id2,const char *t3,int id3)
{
	const int L=10,W=ED_CLIENT_W-20;
	const int bw=(W-18)/4;

	Button(t0,L,y,bw,id0);
	Button(t1,L+(bw+6),y,bw,id1);
	Button(t2,L+2*(bw+6),y,bw,id2);
	Button(t3,L+3*(bw+6),y,W-3*(bw+6),id3);
}

/* The step list and the fields of the picked step, from y down. fit: with
   the "end exactly" button (maneuvers). Returns the y below them. */
static int LayoutSteps(int y,int stepsH,int fit)
{
	const int L=10,W=ED_CLIENT_W-20;

	Label("Steps, flown in order",L,y,W,IDC_STEPSLABEL);
	y+=20;
	Put("LISTBOX","",LBS_NOTIFY|WS_VSCROLL|WS_TABSTOP|LBS_NOINTEGRALHEIGHT,WS_EX_CLIENTEDGE,L,y,W,stepsH,IDC_STEPLIST);
	y+=stepsH+6;
	Four(y,"Add step",IDC_ADD,"Delete",IDC_DELSTEP,"Move up",IDC_STEPUP,"Move down",IDC_STEPDOWN);
	y+=36;

	Label("Type",L,y+4,44,IDC_TYPELABEL);
	Put("COMBOBOX","",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,0,L+48,y,W-48,200,IDC_TYPE);
	y+=30;
	Label("Amount",L,y+3,46,IDC_AMOUNTLABEL);
	Field(L+48,y,74,IDC_AMOUNT);
	Label("",L+128,y+3,70,IDC_AMOUNTUNIT);
	Put("EDIT","",ES_AUTOHSCROLL|ES_NUMBER|WS_TABSTOP,WS_EX_CLIENTEDGE,L+198,y,64,22,IDC_UNITS);
	Label("units",L+268,y+3,W-268,IDC_UNITSUNIT);
	if(fit!=BI_TRUE)
	{
		/* Scenes, a Follow or Formation step: whom */
		Label("Whom",L,y+4,46,IDC_SC_WHOLABEL);
		Put("COMBOBOX","",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,0,L+48,y,W-48,120,IDC_SC_WHO);
	}
	y+=28;
	Label("Rate",L,y+3,46,IDC_RATELABEL);
	Field(L+48,y,74,IDC_RATE);
	Label("",L+128,y+3,W-128,IDC_RATEUNIT);
	if(fit!=BI_TRUE)
	{
		/* ... where: "Behind [ ] m, above [ ] m" or "Back [ ] m, right [ ] m, above [ ] m" */
		Label("Behind",L,y+3,46,IDC_SC_ALABEL);
		Field(L+48,y,42,IDC_SC_A);
		Label("m, above",L+93,y+3,52,IDC_SC_BLABEL);
		Field(L+146,y,42,IDC_SC_B);
		Label("m, above",L+191,y+3,52,IDC_SC_CLABEL);
		Field(L+244,y,42,IDC_SC_C);
		Label("m",L+289,y+3,W-289,IDC_SC_ABCUNIT);
	}
	y+=28;
	Label("Size",L,y+3,46,IDC_BSIZELABEL);
	Field(L+48,y,74,IDC_BSIZE);
	Label("deg the nose swings out (normal 30)",L+128,y+3,W-128,IDC_BSIZEUNIT);
	if(fit!=BI_TRUE)
	{
		/* ... and for how long */
		Label("For",L,y+3,46,IDC_SC_SECLABEL);
		Field(L+48,y,60,IDC_SC_SEC);
		Label("s (0 = to the end of the scene)",L+114,y+3,W-114,IDC_SC_SECUNIT);
	}
	y+=28;
	Put("STATIC","",SS_LEFT,0,L,y,W,34,IDC_INFO);
	y+=36;
	if(fit==BI_TRUE)
	{
		Button("Make this step end exactly (whole frames)",L,y,W,IDC_FIT);
		y+=40;
	}
	return y;
}

/* The maneuvers, from y down to above the bottom buttons. Returns the y below. */
static int LayoutManeuvers(int y,int listH,int stepsH)
{
	const int L=10,W=ED_CLIENT_W-20;

	Label("Maneuvers (the screensaver picks one at random)",L,y,W,IDC_MANLABEL);
	y+=20;
	Put("LISTBOX","",LBS_NOTIFY|WS_VSCROLL|WS_TABSTOP|LBS_NOINTEGRALHEIGHT,WS_EX_CLIENTEDGE,L,y,W,listH,IDC_MANLIST);
	y+=listH+6;
	if(EdSettings==BI_TRUE)
	{
		int bw=(W-12)/3,hw=(W-6)/2;
		Button("New",L,y,bw,IDC_NEW);
		Button("Copy",L+bw+6,y,bw,IDC_COPY);
		Button("Delete",L+2*(bw+6),y,W-2*(bw+6),IDC_DELMAN);
		y+=32;
		Button("Restore 1997",L,y,hw,IDC_RESTORE);
		Button("Restore shipped",L+hw+6,y,W-hw-6,IDC_RESTORE_SHIPPED);
	}
	else
	{
		Button("New",L,y,72,IDC_NEW);
		Button("Copy",L+78,y,72,IDC_COPY);
		Button("Delete",L+156,y,72,IDC_DELMAN);
		Button("Restore 1997",L+234,y,W-234,IDC_RESTORE);
	}
	y+=34;
	Label("Name",L,y+3,44,IDC_NAMELABEL);
	Field(L+48,y,W-48,IDC_NAME);
	y+=26;
	Label("",L+48,y,W-48,IDC_KEY);
	y+=24;
	Label("Start",L,y+3,44,IDC_HEIGHTLABEL);
	Field(L+48,y,60,IDC_HEIGHT);
	Label("m high (normal 120; camera stays low)",L+114,y+3,W-114,IDC_HEIGHTUNIT);
	y+=26;
	Put("BUTTON","Show (untick: kept, but never flown)",BS_AUTOCHECKBOX|WS_TABSTOP,0,L+48,y,W-48,20,IDC_SHOW);
	y+=30;

	return LayoutSteps(y,stepsH,BI_TRUE);
}

/* The scenes, likewise. */
static int LayoutScenes(int y,int listH,int stepsH)
{
	const int L=10,W=ED_CLIENT_W-20;

	Label("Scenes (two or three aircraft flying together)",L,y,W,IDC_SC_LABEL);
	y+=20;
	Put("LISTBOX","",LBS_NOTIFY|WS_VSCROLL|WS_TABSTOP|LBS_NOINTEGRALHEIGHT,WS_EX_CLIENTEDGE,L,y,W,listH,IDC_SC_LIST);
	y+=listH+6;
	Four(y,"New",IDC_SC_NEW,"Copy",IDC_SC_COPY,"Delete",IDC_SC_DEL,"Restore",IDC_SC_RESTORE);
	y+=34;
	Label("Name",L,y+3,44,IDC_SC_NAMELABEL);
	Field(L+48,y,W-48,IDC_SC_NAME);
	y+=26;
	Label("",L+48,y,W-48,IDC_SC_KEY);
	y+=22;
	Label("Start",L,y+3,44,IDC_SC_STARTLABEL);
	Field(L+48,y,52,IDC_SC_START);
	Label("m high,",L+104,y+3,48,IDC_SC_STARTUNIT);
	Field(L+154,y,52,IDC_SC_DIST);
	Label("m from the field",L+210,y+3,W-210,IDC_SC_DISTUNIT);
	y+=26;
	Label("Camera",L,y+4,46,IDC_SC_CAMLABEL);
	Put("COMBOBOX","",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,0,L+48,y,W-48,120,IDC_SC_CAMERA);
	y+=28;
	Put("BUTTON","Show (untick: kept, but never flown)",BS_AUTOCHECKBOX|WS_TABSTOP,0,L+48,y,W-48,20,IDC_SC_SHOW);
	y+=28;

	/* The aircraft: one of them at a time */
	Label("Aircraft",L,y+5,46,IDC_SC_AIRLABEL);
	Put("BUTTON","1",BS_CHECKBOX|BS_PUSHLIKE|WS_TABSTOP,0,L+48,y,40,26,IDC_SC_AIR1);
	Put("BUTTON","2",BS_CHECKBOX|BS_PUSHLIKE|WS_TABSTOP,0,L+92,y,40,26,IDC_SC_AIR2);
	Put("BUTTON","3",BS_CHECKBOX|BS_PUSHLIKE|WS_TABSTOP,0,L+136,y,40,26,IDC_SC_AIR3);
	Button("Add",L+W-144,y,60,IDC_SC_ADDAIR);
	Button("Remove",L+W-78,y,78,IDC_SC_DELAIR);
	y+=32;
	Label("Flies",L,y+4,46,IDC_SC_FLIESLABEL);
	Put("COMBOBOX","",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,0,L+48,y,168,300,IDC_SC_FLIES);
	Put("COMBOBOX","",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,0,L+220,y,W-220,120,IDC_SC_VERSION);
	y+=28;
	Label("Role",L,y+3,46,IDC_SC_ROLELABEL);
	Field(L+48,y,W-48,IDC_SC_ROLE);
	y+=26;
	Put("BUTTON","Smoke always on",BS_AUTOCHECKBOX|WS_TABSTOP,0,L+48,y,124,20,IDC_SC_SMOKE);
	Put("BUTTON","Ends the scene",BS_AUTOCHECKBOX|WS_TABSTOP,0,L+176,y,W-176,20,IDC_SC_ENDS);
	y+=24;
	/* "Starts [200] m back, [0] right, [10] above / of aircraft 1, turned [0] deg to its left" */
	Label("Starts",L,y+3,46,IDC_SC_PLACELABEL);
	Field(L+48,y,46,IDC_SC_BACK);
	Label("m back,",L+97,y+3,44,IDC_SC_BACKUNIT);
	Field(L+142,y,46,IDC_SC_RIGHT);
	Label("right,",L+191,y+3,32,IDC_SC_RIGHTUNIT);
	Field(L+224,y,46,IDC_SC_UP);
	Label("above",L+273,y+3,W-273,IDC_SC_UPUNIT);
	Label("Leads the scene: the others start from where it is.",L+48,y+3,W-48,IDC_SC_LEADNOTE);
	y+=26;
	Label("of aircraft 1, turned",L+48,y+3,112,IDC_SC_HDGLABEL);
	Field(L+162,y,50,IDC_SC_HDG);
	Label("deg to its left",L+216,y+3,W-216,IDC_SC_HDGUNIT);
	y+=28;

	return LayoutSteps(y,stepsH,BI_FALSE);
}

/* Undo ... Cancel, the status and the path line, from y. */
static void LayoutBottom(int y)
{
	const int L=10,W=ED_CLIENT_W-20;

	if(EdSettings==BI_TRUE)
	{
		Four(y,"Undo",IDC_UNDO,"Redo",IDC_REDO,"OK",IDC_OKBTN,"Cancel",IDC_CANCELBTN);
	}
	else
	{
		Four(y,"Undo",IDC_UNDO,"Redo",IDC_REDO,"Save",IDC_SAVE,"Reload",IDC_RELOAD);
	}
	y+=34;
	Put("STATIC","",SS_LEFT,0,L,y,W,34+NoteLines()*ED_LINE_H,IDC_STATUS);
	y+=36+NoteLines()*ED_LINE_H;
	Put("STATIC","",SS_LEFT|SS_PATHELLIPSIS|SS_NOPREFIX,0,L,y,W,18,IDC_PATH);
}

/* How tall the window is on this screen, and how tall its lists are. With
   room every list has its full height; on a low screen the lists give way
   (the step list first) so the buttons at the bottom stay on the screen. */
static void PlanLayout(void)
{
	RECT work,frame;
	int fixM,fixS=0,content,least,room=100000,spare;
	const int bottom=ED_BOTTOM_H+NoteLines()*ED_LINE_H;

	LayTop=(HaveScenes==BI_TRUE ? 40 : 8);   /* the switch takes the first row */
	LayDry=BI_TRUE;
	fixM=LayoutManeuvers(0,0,0);
	if(HaveScenes==BI_TRUE)
	{
		fixS=LayoutScenes(0,0,0);
	}
	LayDry=BI_FALSE;

	content=fixM+ED_LIST_H+ED_STEPS_H;
	least=fixM+ED_LIST_H_MIN+ED_STEPS_H_MIN;
	if(HaveScenes==BI_TRUE && least<fixS+ED_SCENES_H_MIN+ED_SCSTEPS_H_MIN)
	{
		least=fixS+ED_SCENES_H_MIN+ED_SCSTEPS_H_MIN;
	}
	if(SystemParametersInfoA(SPI_GETWORKAREA,0,&work,0)!=0)
	{
		frame.left=0;
		frame.top=0;
		frame.right=ED_CLIENT_W;
		frame.bottom=0;
		AdjustWindowRectEx(&frame,ED_STYLE,FALSE,ED_EXSTYLE);
		room=(int)(work.bottom-work.top)-(int)(frame.bottom-frame.top)-LayTop-bottom;
	}
	if(content>room)
	{
		content=room;
	}
	if(content<least)
	{
		content=least;
	}
	LayContent=content;

	spare=content-fixM;
	LayStepsH=(spare-ED_LIST_H>ED_STEPS_H_MIN ? spare-ED_LIST_H : ED_STEPS_H_MIN);
	LayListH=spare-LayStepsH;
	spare=content-fixS;
	LaySceneStepsH=(spare-ED_SCENES_H>ED_SCSTEPS_H_MIN ? spare-ED_SCENES_H : ED_SCSTEPS_H_MIN);
	LaySceneListH=spare-LaySceneStepsH;
	ClientH=LayTop+content+bottom;
}

/* The Type list: the steps of a maneuver, and with the scenes showing the
   scene's own three after them. */
static void FillTypeList(void)
{
	int i;
	SendMessageA(Ctl(IDC_TYPE),CB_RESETCONTENT,0,0);
	for(i=0; i<ED_NTYPE; i++)
	{
		SendMessageA(Ctl(IDC_TYPE),CB_ADDSTRING,0,(LPARAM)TypeName[i]);
	}
	if(Mode==ED_MODE_SCENES)
	{
		for(i=0; i<ED_NSCENETYPE; i++)
		{
			SendMessageA(Ctl(IDC_TYPE),CB_ADDSTRING,0,(LPARAM)SceneTypeName[i]);
		}
	}
}

/* Every control to its place for the list the window shows now. */
static void ApplyLayout(void)
{
	int k;
	for(k=0; k<ED_MAX_CTL; k++)
	{
		if(Made[k]!=0)
		{
			const EDPLACE *p=&Lay[Mode][k];
			HWND c=Ctl(IDC_MANLIST+k);
			if(p->on!=0)
			{
				MoveWindow(c,p->x,p->y,p->w,p->h,TRUE);
				ShowWindow(c,SW_SHOW);
			}
			else
			{
				ShowWindow(c,SW_HIDE);
			}
		}
	}
	if(HaveScenes==BI_TRUE)
	{
		SendMessageA(Ctl(IDC_MODE_MAN),BM_SETCHECK,(Mode==ED_MODE_MANEUVERS ? BST_CHECKED : BST_UNCHECKED),0);
		SendMessageA(Ctl(IDC_MODE_SCENE),BM_SETCHECK,(Mode==ED_MODE_SCENES ? BST_CHECKED : BST_UNCHECKED),0);
	}
}

static void CreateControls(void)
{
	const int L=10,W=ED_CLIENT_W-20;
	int i,mode;

	memset(Lay,0,sizeof(Lay));
	memset(Made,0,sizeof(Made));
	FliesExtra=BI_FALSE;

	for(mode=ED_MODE_MANEUVERS; mode<=(HaveScenes==BI_TRUE ? ED_MODE_SCENES : ED_MODE_MANEUVERS); mode++)
	{
		LayMode=mode;
		if(HaveScenes==BI_TRUE)
		{
			/* The switch: what the window edits */
			Put("BUTTON","Maneuvers",BS_CHECKBOX|BS_PUSHLIKE|WS_TABSTOP,0,L,8,(W-6)/2,24,IDC_MODE_MAN);
			Put("BUTTON","Scenes",BS_CHECKBOX|BS_PUSHLIKE|WS_TABSTOP,0,L+(W-6)/2+6,8,W-(W-6)/2-6,24,IDC_MODE_SCENE);
		}
		if(mode==ED_MODE_SCENES)
		{
			LayoutScenes(LayTop,LaySceneListH,LaySceneStepsH);
		}
		else
		{
			LayoutManeuvers(LayTop,LayListH,LayStepsH);
		}
		LayoutBottom(LayTop+LayContent);
	}

	SendMessageA(Ctl(IDC_NAME),EM_LIMITTEXT,MT_NAME_LEN-1,0);
	if(HaveScenes==BI_TRUE)
	{
		SendMessageA(Ctl(IDC_SC_NAME),EM_LIMITTEXT,FLYBY_SCENELAYER_NAME_LEN-1,0);
		SendMessageA(Ctl(IDC_SC_ROLE),EM_LIMITTEXT,FLYBY_SCENELAYER_NAME_LEN-1,0);
		SendMessageA(Ctl(IDC_SC_CAMERA),CB_ADDSTRING,0,(LPARAM)"As in 1997: 50 to 199 m from the field");
		SendMessageA(Ctl(IDC_SC_CAMERA),CB_ADDSTRING,0,(LPARAM)"Middle: 150 to 300 m");
		SendMessageA(Ctl(IDC_SC_CAMERA),CB_ADDSTRING,0,(LPARAM)"Back: 250 to 400 m");
		for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
		{
			SendMessageA(Ctl(IDC_SC_FLIES),CB_ADDSTRING,0,(LPARAM)FlyByAircraft[i].name);
		}
	}
	FillTypeList();
	ApplyLayout();
}

/* The window shows the other list. Nobody is told: the caller does that. */
static void EnterMode(int mode)
{
	if(HaveScenes!=BI_TRUE || mode==Mode || (mode!=ED_MODE_MANEUVERS && mode!=ED_MODE_SCENES))
	{
		return;
	}
	TypingField=0;
	Mode=mode;
	if(EdWnd!=NULL)
	{
		FillTypeList();
		SetCtlText(IDC_STEPSLABEL,"Steps, flown in order");   /* the scenes name the aircraft there */
		ApplyLayout();
		RefreshAll();
	}
}

static LRESULT CALLBACK EdWndProc(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
	int id,code;
	switch(msg)
	{
	case WM_COMMAND:
		id=LOWORD(wp);
		code=HIWORD(wp);
		if(id==IDC_MODE_MAN || id==IDC_MODE_SCENE)
		{
			if(code==BN_CLICKED)
			{
				EdSetMode(id==IDC_MODE_SCENE ? ED_MODE_SCENES : ED_MODE_MANEUVERS);
			}
			return 0;
		}
		if(Mode==ED_MODE_SCENES && SceneCommand(id,code)==BI_TRUE)
		{
			return 0;
		}
		switch(id)
		{
		case IDC_MANLIST:
			if(code==LBN_SELCHANGE)
			{
				int i=(int)SendMessageA(Ctl(IDC_MANLIST),LB_GETCURSEL,0,0);
				if(i>=0 && i!=Cur)
				{
					PickManeuver(i);
				}
				else if(i==Cur && Notify!=NULL)
				{
					(*Notify)(ED_PICKED_CURRENT);   /* the viewer may be showing something else */
				}
			}
			break;
		case IDC_SHOW:
			if(code==BN_CLICKED)
			{
				int on=(SendMessageA(Ctl(IDC_SHOW),BM_GETCHECK,0,0)==BST_CHECKED);
				if((Doc.man[Cur].show!=0)!=on)
				{
					BeginEdit(0);
					Doc.man[Cur].show=on;
					UpdateManLine(Cur);
					Changed(ED_CHANGED_LIST);
				}
			}
			break;
		case IDC_STEPLIST:
			if(code==LBN_SELCHANGE)
			{
				PickStep((int)SendMessageA(Ctl(IDC_STEPLIST),LB_GETCURSEL,0,0));
			}
			break;
		case IDC_NAME:
			if(code==EN_CHANGE && Updating!=BI_TRUE)
			{
				NameTyped();
			}
			else if(code==EN_KILLFOCUS)
			{
				SetCtlText(IDC_NAME,Doc.man[Cur].name);   /* show the name as stored */
				TypingField=0;
			}
			break;
		case IDC_HEIGHT:
			if(code==EN_CHANGE && Updating!=BI_TRUE)
			{
				HeightTyped();
			}
			else if(code==EN_KILLFOCUS)
			{
				TypingField=0;
				ShowHeight();   /* drop anything that was not a valid height */
				UpdateInfo();
			}
			break;
		case IDC_RATE:
		case IDC_BSIZE:
			if(code==EN_CHANGE && Updating!=BI_TRUE)
			{
				if(id==IDC_RATE)
				{
					RateTyped();
				}
				else
				{
					SizeTyped();
				}
			}
			else if(code==EN_KILLFOCUS)
			{
				TypingField=0;
				UpdateFields();   /* drop anything that was not valid */
			}
			break;
		case IDC_AMOUNT:
		case IDC_UNITS:
			if(code==EN_CHANGE && Updating!=BI_TRUE)
			{
				AmountTyped(id);
			}
			else if(code==EN_KILLFOCUS)
			{
				TypingField=0;
				UpdateFields();   /* drop anything that was not a valid number */
			}
			break;
		case IDC_TYPE:
			if(code==CBN_SELCHANGE)
			{
				TypeChanged();
			}
			break;
		case IDC_NEW:     NewManeuver(BI_FALSE); break;
		case IDC_COPY:    NewManeuver(BI_TRUE);  break;
		case IDC_DELMAN:  DeleteManeuver();      break;
		case IDC_RESTORE: RestoreOriginal();     break;
		case IDC_ADD:     AddStep();             break;
		case IDC_DELSTEP: DeleteStep();          break;
		case IDC_STEPUP:  MoveStep(-1);          break;
		case IDC_STEPDOWN:MoveStep(1);           break;
		case IDC_FIT:     FitStep();             break;
		case IDC_UNDO:    EdUndo();              break;
		case IDC_REDO:    EdRedo();              break;
		case IDC_SAVE:    EdSave();              break;
		case IDC_RELOAD:  EdReload();            break;
		case IDC_RESTORE_SHIPPED: RestoreShipped(); break;
		case IDC_OKBTN:   EdFinish(BI_TRUE);     break;
		case IDC_CANCELBTN: EdFinish(BI_FALSE);  break;
		case IDCANCEL:    /* Esc (the host's IsDialogMessage) */
			if(EdSettings==BI_TRUE)
			{
				EdFinish(BI_FALSE);
			}
			break;
		}
		return 0;
	case WM_CTLCOLORSTATIC:
		if((HWND)lp==Ctl(IDC_INFO) && InfoIsError==BI_TRUE)
		{
			HDC dc=(HDC)wp;
			SetTextColor(dc,RGB(200,0,0));
			SetBkColor(dc,GetSysColor(COLOR_BTNFACE));
			return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
		}
		break;
	case WM_CLOSE:
		ShowWindow(w,SW_HIDE);
		return 0;
	}
	return DefWindowProcA(w,msg,wp,lp);
}

void EdPlaceBeside(HWND main)
{
	RECT mr,er,work;
	int ew,eh,x,y;
	if(EdWnd==NULL)
	{
		return;
	}
	GetWindowRect(main,&mr);
	GetWindowRect(EdWnd,&er);
	SystemParametersInfoA(SPI_GETWORKAREA,0,&work,0);
	ew=er.right-er.left;
	eh=er.bottom-er.top;
	x=mr.right+4;
	if(x+ew>work.right)
	{
		x=work.right-ew;
	}
	y=mr.top;
	if(y+eh>work.bottom)
	{
		y=work.bottom-eh;
	}
	if(y<work.top)
	{
		y=work.top;
	}
	SetWindowPos(EdWnd,NULL,x,y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
}

static int MakeWindow(HWND owner);

int EdInitialize(HWND owner,const char *tablePath,void (*notify)(int flags))
{
	EdSettings=BI_FALSE;
	HaveScenes=BI_FALSE;
	Mode=ED_MODE_MANEUVERS;
	SDoc.n=0;
	SSaved.n=0;
	Done=NULL;
	Notify=notify;
	MtFromCompiled(&Compiled);
	Doc=Compiled;
	SavedDoc=Compiled;

	if(tablePath!=NULL && tablePath[0]!=0)
	{
		MTLIST *tmp=(MTLIST *)malloc(sizeof(MTLIST));
		char err[BI_PATH_LEN+256];
		BiStrCopy(TablePath,sizeof(TablePath),tablePath);
		if(tmp!=NULL)
		{
			if(MtLoadFile(tmp,TablePath,err,sizeof(err))==BI_OK)
			{
				Doc=*tmp;
				SavedDoc=*tmp;
			}
			else
			{
				/* File missing or broken: start from the built-in table.
				   Saving writes a good file again. The file's path stands
				   on the bottom line: here it is "the file below" (a path
				   has no place to wrap). */
				const char *at=(TablePath[0]!=0 ? strstr(err,TablePath) : NULL);
				if(at!=NULL)
				{
					snprintf(LoadNote,sizeof(LoadNote),"Showing the built-in table (%.*sthe file below%s).",
					         (int)(at-err),err,at+strlen(TablePath));
				}
				else
				{
					snprintf(LoadNote,sizeof(LoadNote),"Showing the built-in table (%s).",err);
				}
				SavedDoc.n=0;   /* counts as unsaved */
			}
			free(tmp);
		}
	}
	Cur=0;
	Sel=-1;
	return MakeWindow(owner);
}

int EdInitializeSettings(HWND owner,const MTLIST *start,const FLYBY_SCENELIST *scenes,const FLYBY_SCENELAYER_INFO *sceneInfo,
                         void (*notify)(int flags),void (*done)(int ok),const char *note,const char *where)
{
	EdSettings=BI_TRUE;
	Done=done;
	Notify=notify;
	MtFromCompiled(&Compiled);
	Doc=*start;
	SavedDoc=*start;

	/* The scenes, if the host edits them here */
	HaveScenes=((scenes!=NULL && scenes->n>0) ? BI_TRUE : BI_FALSE);
	Mode=ED_MODE_MANEUVERS;
	SDoc.n=0;
	SSaved.n=0;
	memset(&SLayer,0,sizeof(SLayer));
	if(HaveScenes==BI_TRUE)
	{
		SDoc=*scenes;
		SSaved=*scenes;
		if(sceneInfo!=NULL)
		{
			SLayer=*sceneInfo;
		}
	}
	SCur=0;
	SAir=0;
	SSel=-1;
	SceneMakeDef();
	TablePath[0]=0;
	BiStrCopy(LoadNote,sizeof(LoadNote),(note!=NULL ? note : ""));
	BiStrCopy(WhereText,sizeof(WhereText),(where!=NULL ? where : ""));
	Cur=0;
	Sel=-1;
	return MakeWindow(owner);
}

static int MakeWindow(HWND owner)
{
	WNDCLASSA wc;
	RECT rc;
	DWORD style=ED_STYLE;
	DWORD exStyle=ED_EXSTYLE;
	HINSTANCE inst=GetModuleHandleA(NULL);
	NONCLIENTMETRICSA ncm;

	TypingField=0;
	InfoIsError=BI_FALSE;

	memset(&wc,0,sizeof(wc));
	wc.lpfnWndProc=EdWndProc;
	wc.hInstance=inst;
	wc.hCursor=LoadCursor(NULL,IDC_ARROW);
	wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
	wc.lpszClassName="Flyby2ManeuverEditor";
	RegisterClassA(&wc);

	PlanLayout();   /* how tall: every control fits, down to the last line */
	rc.left=0;
	rc.top=0;
	rc.right=ED_CLIENT_W;
	rc.bottom=ClientH;
	AdjustWindowRectEx(&rc,style,FALSE,exStyle);
	EdWnd=CreateWindowExA(exStyle,wc.lpszClassName,(HaveScenes==BI_TRUE ? "Maneuvers and scenes" : "Maneuver editor"),style,
	                      CW_USEDEFAULT,CW_USEDEFAULT,rc.right-rc.left,rc.bottom-rc.top,
	                      owner,NULL,inst,NULL);
	if(EdWnd==NULL)
	{
		return BI_ERR;
	}

	memset(&ncm,0,sizeof(ncm));
	ncm.cbSize=sizeof(ncm);
	if(SystemParametersInfoA(SPI_GETNONCLIENTMETRICS,sizeof(ncm),&ncm,0)==TRUE)
	{
		EdFont=CreateFontIndirectA(&ncm.lfMessageFont);
	}
	if(EdFont==NULL)
	{
		EdFont=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
	}

	CreateControls();
	RefreshAll();
	EdPlaceBeside(owner);
	return BI_OK;
}

HWND EdWindow(void)
{
	return EdWnd;
}

const MTLIST *EdDocument(void)
{
	return &Doc;
}

const FLYBY_SCENELIST *EdSceneDocument(void)
{
	return &SDoc;
}

int EdHasScenes(void)
{
	return HaveScenes;
}

int EdMode(void)
{
	return Mode;
}

void EdSetMode(int mode)
{
	if(HaveScenes!=BI_TRUE || mode==Mode || (mode!=ED_MODE_MANEUVERS && mode!=ED_MODE_SCENES))
	{
		return;
	}
	EnterMode(mode);
	Changed(ED_CHANGED_CURRENT|ED_CHANGED_LIST);
}

int EdNumScene(void)
{
	return (HaveScenes==BI_TRUE ? SDoc.n : 0);
}

const FLYBY_SCENEEDIT *EdScene(int i)
{
	return &SDoc.scene[i];
}

int EdCurrentSceneIndex(void)
{
	return SCur;
}

void EdSetCurrentScene(int i)
{
	int n=SDoc.n;
	if(HaveScenes!=BI_TRUE || n<=0)
	{
		return;
	}
	EnterMode(ED_MODE_SCENES);
	PickScene(((i%n)+n)%n);
}

const FLYBY_SCENE_DEF *EdSceneDef(void)
{
	SceneMakeDef();
	return &SDef;
}

int EdSceneAircraft(void)
{
	return SAir;
}

void EdFinish(int ok)
{
	if(EdSettings!=BI_TRUE || Done==NULL)
	{
		return;
	}
	if(ok!=BI_TRUE && EdModified()==BI_TRUE)
	{
		/* Closing with changes: the usual Windows question (user, 2026-11-26).
		   Yes = OK (keep them), No = close without them, Cancel = keep editing. */
		int r=MessageBoxA((EdWnd!=NULL && IsWindowVisible(EdWnd) ? EdWnd : GetWindow(EdWnd,GW_OWNER)),
		                  (EdScenesModified()!=BI_TRUE ? "Do you want to save changes to the maneuvers?" :
		                   (ManeuversModified()==BI_TRUE ? "Do you want to save changes to the maneuvers and scenes?" :
		                    "Do you want to save changes to the scenes?")),"FLYBY2 Edit Maneuvers",
		                  MB_YESNOCANCEL|MB_ICONQUESTION);
		if(r==IDCANCEL)
		{
			return;
		}
		ok=(r==IDYES ? BI_TRUE : BI_FALSE);
	}
	(*Done)(ok);
}

void EdClose(void)
{
	while(nUndo>0)
	{
		FreeSnap(UndoBuf[--nUndo]);
	}
	ClearRedo();
	if(EdWnd!=NULL)
	{
		DestroyWindow(EdWnd);
		EdWnd=NULL;
	}
	Mode=ED_MODE_MANEUVERS;
	HaveScenes=BI_FALSE;
	if(EdFont!=NULL && EdFont!=(HFONT)GetStockObject(DEFAULT_GUI_FONT))
	{
		DeleteObject(EdFont);
	}
	EdFont=NULL;
	Notify=NULL;
	Done=NULL;
}

void EdShowWindow(int show)
{
	if(EdWnd!=NULL)
	{
		ShowWindow(EdWnd,(show==BI_TRUE ? SW_SHOWNOACTIVATE : SW_HIDE));
	}
}

int EdWindowVisible(void)
{
	return (EdWnd!=NULL && IsWindowVisible(EdWnd) ? BI_TRUE : BI_FALSE);
}

int EdNumManeuver(void)
{
	return Doc.n;
}

const MTMAN *EdManeuver(int i)
{
	return &Doc.man[i];
}

int EdCurrentIndex(void)
{
	return Cur;
}

const MTMAN *EdCurrent(void)
{
	return &Doc.man[Cur];
}

void EdSetCurrent(int i)
{
	int n=Doc.n;
	EnterMode(ED_MODE_MANEUVERS);
	PickManeuver(((i%n)+n)%n);
}

int EdSelectedStep(void)
{
	return (Mode==ED_MODE_SCENES ? SSel : Sel);
}
