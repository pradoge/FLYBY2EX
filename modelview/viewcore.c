/* FLYBY2 model viewer: camera, picking and drawing.
   Platform-independent part (Blue Impulse calls only). */

#include <stdio.h>
#include <string.h>
#include <math.h>

#include <impulse.h>

#include "viewcore.h"
#include <bistr.h>

#define VIEW_MIN_DIST     0.3
#define VIEW_ZOOM_STEP    0.85     /* Distance factor per wheel notch. */
#define VIEW_ORBIT_SPEED  64       /* Angle units per pixel (0x10000 = 360 deg). */
#define VIEW_FIT_MARGIN   1.03     /* "Fit" stands this much further back than the bounding sphere needs. */

static BICOLOR ViewEdgeColor={255,0,0};      /* g,r,b: bright green */
static BICOLOR ViewPivotColor={255,255,0};   /* yellow */
static BICOLOR ViewTextColor={255,255,255};
static BICOLOR ViewDimColor={160,160,160};

/***************************************************************************/

void ViewGetModelInfo(VIEWMODELINFO *info,BISRF *srf)
{
	int i;
	real r;
	BIVECTOR v;

	memset(info,0,sizeof(*info));
	info->nv=srf->nv;
	info->np=srf->np;
	if(srf->nv<=0)
	{
		info->radius=1.0;
		return;
	}

	info->min=srf->v[0].p;
	info->max=srf->v[0].p;
	for(i=1; i<srf->nv; i++)
	{
		BIPOINT *p=&srf->v[i].p;
		info->min.x=BiSmaller(info->min.x,p->x);
		info->min.y=BiSmaller(info->min.y,p->y);
		info->min.z=BiSmaller(info->min.z,p->z);
		info->max.x=BiLarger(info->max.x,p->x);
		info->max.y=BiLarger(info->max.y,p->y);
		info->max.z=BiLarger(info->max.z,p->z);
	}
	info->cen.x=(info->min.x+info->max.x)/2.0;
	info->cen.y=(info->min.y+info->max.y)/2.0;
	info->cen.z=(info->min.z+info->max.z)/2.0;

	info->radius=0.0;
	for(i=0; i<srf->nv; i++)
	{
		BiSubPoint(&v,&srf->v[i].p,&info->cen);
		r=BiLengthPoint3(&v);
		info->radius=BiLarger(info->radius,r);
	}
	if(info->radius<YSEPS)
	{
		info->radius=1.0;
	}
}

void ViewGetProjection(BIPROJ *prj)
{
	BiGetStdProjection(prj);
	prj->magx*=2.0;   /* Same zoom as the screensaver (flyby2_s.c DrawScreen). */
	prj->magy*=2.0;
	prj->nearz=0.05;  /* Default 2.5 would cut into the model on close-ups. */
	prj->farz=1000000.0;
}

static long ViewWrapAngle(long a)
{
	a&=0xffff;
	if(a>=0x8000)
	{
		a-=0x10000;
	}
	return a;
}

static void ViewGetAngle(BIANGLE *a,VIEWCAMERA *cam)
{
	a->h=cam->h;
	a->p=cam->p;
	a->b=0;
}

static void ViewGetAxes(BIVECTOR *fwd,BIVECTOR *rgt,BIVECTOR *upv,VIEWCAMERA *cam)
{
	BIANGLE a;
	BIVECTOR x;
	ViewGetAngle(&a,cam);
	BiSetPoint(fwd,0,0,1);
	BiRotLtoG(fwd,fwd,&a);
	BiSetPoint(&x,1,0,0);
	BiRotLtoG(rgt,&x,&a);
	BiSetPoint(&x,0,1,0);
	BiRotLtoG(upv,&x,&a);
}

/* Eye distance from the pivot. In ortho mode the eye is put behind the
   whole model (the projection scale comes from BiSetOrthoDist instead). */
static real ViewEyeDistance(VIEWCAMERA *cam,VIEWMODELINFO *info)
{
	if(cam->ortho==BI_ON)
	{
		BIVECTOR v;
		BiSubPoint(&v,&cam->pivot,&info->cen);
		return BiLengthPoint3(&v)+info->radius*2.0+10.0;
	}
	return cam->dist;
}

void ViewGetEye(BIPOSATT *eye,VIEWCAMERA *cam,VIEWMODELINFO *info)
{
	BIVECTOR fwd,rgt,upv;
	real d;
	ViewGetAxes(&fwd,&rgt,&upv,cam);
	d=ViewEyeDistance(cam,info);
	eye->p.x=cam->pivot.x-fwd.x*d;
	eye->p.y=cam->pivot.y-fwd.y*d;
	eye->p.z=cam->pivot.z-fwd.z*d;
	ViewGetAngle(&eye->a,cam);
}

/***************************************************************************/

static real ViewFitDistance(VIEWMODELINFO *info)
{
	BIPROJ prj;
	real fx,fy,f;
	ViewGetProjection(&prj);
	fx=((real)prj.lx/2.0)/prj.magx;   /* tan(half field of view) */
	fy=((real)prj.ly/2.0)/prj.magy;
	f=BiSmaller(fx,fy);
	/* The whole bounding sphere fits, with a little room around it: its
	   outline is seen under the angle whose sine is radius/distance (until
	   Bucket 14b radius/tan was used, which let a part near the eye, such
	   as a fin tip seen from above, reach over the edge of a wide view). */
	return VIEW_FIT_MARGIN*info->radius*sqrt(1.0+f*f)/f;
}

void ViewReset(VIEWCAMERA *cam,VIEWMODELINFO *info)
{
	cam->pivot=info->cen;
	cam->h=-0x6000;   /* From front-left ... */
	cam->p=-0x0c00;   /* ... and a little above. */
	cam->dist=ViewFitDistance(info);
	cam->showPivot=0;
}

void ViewPreset(VIEWCAMERA *cam,int view)
{
	/* Models fly nose +z, up +y; the pilot's right is +x. */
	switch(view)
	{
	case 1: cam->h= 0x8000; cam->p=0;       break;   /* Front: looking at the nose */
	case 2: cam->h= 0;      cam->p=0;       break;   /* Rear */
	case 3: cam->h= 0x4000; cam->p=0;       break;   /* Right side (nose to the right) */
	case 4: cam->h=-0x4000; cam->p=0;       break;   /* Left side (nose to the left) */
	case 5: cam->h= 0;      cam->p=-0x4000; break;   /* Top: nose up the screen */
	case 6: cam->h= 0x8000; cam->p= 0x4000; break;   /* Bottom: nose up the screen */
	default: return;
	}
	cam->h=ViewWrapAngle(cam->h);
}

void ViewOrbit(VIEWCAMERA *cam,long dx,long dy)
{
	/* "Grab and turn": dragging right turns the near side of the model to
	   the right, dragging down tips its top towards you.
	   Pitch is not limited: keep dragging to go over the top or underneath
	   and turn the model upside down.
	   Once the view is upside down (pitch beyond +/-90 deg) the screen's
	   left and right are mirrored relative to the heading, so the
	   horizontal direction is flipped to keep "grab and turn" feeling the
	   same. */
	long p=ViewWrapAngle(cam->p);
	int upsideDown=(p>0x4000 || p<-0x4000);
	cam->h=ViewWrapAngle(cam->h+(upsideDown ? dx : -dx)*VIEW_ORBIT_SPEED);
	cam->p=ViewWrapAngle(p-dy*VIEW_ORBIT_SPEED);
}

void ViewPan(VIEWCAMERA *cam,long dx,long dy)
{
	/* The point under the cursor follows the cursor (at pivot depth). */
	BIPROJ prj;
	BIVECTOR fwd,rgt,upv;
	real sx,sy;

	ViewGetProjection(&prj);
	ViewGetAxes(&fwd,&rgt,&upv,cam);
	sx=cam->dist/prj.magx;
	sy=cam->dist/prj.magy;

	cam->pivot.x+=-rgt.x*dx*sx+upv.x*dy*sy;
	cam->pivot.y+=-rgt.y*dx*sx+upv.y*dy*sy;
	cam->pivot.z+=-rgt.z*dx*sx+upv.z*dy*sy;
}

void ViewZoom(VIEWCAMERA *cam,real notches,VIEWMODELINFO *info)
{
	/* notches>0: zoom in (wheel pushed away from you). */
	cam->dist*=pow(VIEW_ZOOM_STEP,notches);
	cam->dist=BiLarger(VIEW_MIN_DIST,cam->dist);
	cam->dist=BiSmaller(info->radius*60.0+100.0,cam->dist);
}

/***************************************************************************/

/* Plane normal by Newell's method (robust for any planar polygon). */
static int ViewPolygonNormal(BIVECTOR *n,BISRF *srf,BISRFPOLYGON *plg)
{
	int i;
	real l;
	BiSetPoint(n,0,0,0);
	for(i=0; i<plg->nVt; i++)
	{
		BIPOINT *a=&srf->v[plg->vt[i]].p;
		BIPOINT *b=&srf->v[plg->vt[(i+1)%plg->nVt]].p;
		n->x+=(a->y-b->y)*(a->z+b->z);
		n->y+=(a->z-b->z)*(a->x+b->x);
		n->z+=(a->x-b->x)*(a->y+b->y);
	}
	l=BiLengthPoint3(n);
	if(l<1e-12)
	{
		return BI_ERR;
	}
	BiDivPoint(n,n,l);
	return BI_OK;
}

/* Is p (on the polygon's plane) inside the polygon? Even-odd test in the
   2D projection that drops the normal's largest axis. */
static int ViewInsidePolygon(BIPOINT *p,BISRF *srf,BISRFPOLYGON *plg,BIVECTOR *n)
{
	int i,j,inside,ax;
	real px,py;
	real ax_=BiAbs(n->x),ay_=BiAbs(n->y),az_=BiAbs(n->z);

	ax=(ax_>=ay_ && ax_>=az_ ? 0 : (ay_>=az_ ? 1 : 2));
	px=(ax==0 ? p->y : p->x);
	py=(ax==2 ? p->y : p->z);

	inside=BI_FALSE;
	for(i=0,j=plg->nVt-1; i<plg->nVt; j=i++)
	{
		BIPOINT *a=&srf->v[plg->vt[i]].p;
		BIPOINT *b=&srf->v[plg->vt[j]].p;
		real ax1=(ax==0 ? a->y : a->x),ay1=(ax==2 ? a->y : a->z);
		real ax2=(ax==0 ? b->y : b->x),ay2=(ax==2 ? b->y : b->z);
		if((ay1>py)!=(ay2>py))
		{
			real x=ax1+(py-ay1)*(ax2-ax1)/(ay2-ay1);
			if(px<x)
			{
				inside=!inside;
			}
		}
	}
	return inside;
}

int ViewPickPivot(VIEWCAMERA *cam,BISRF *srf,long sx,long sy)
{
	int i,found;
	real best,t,den;
	BIPROJ prj;
	BIPOSATT eye;
	BIPOINT org,hit,bestHit;
	BIVECTOR dir,fwd,rgt,upv,n,v;
	VIEWMODELINFO info;

	ViewGetModelInfo(&info,srf);
	ViewGetProjection(&prj);
	ViewGetEye(&eye,cam,&info);
	ViewGetAxes(&fwd,&rgt,&upv,cam);

	/* Ray through the pixel. Screen: x=cx+magx*X/Z, y=cy-magy*Y/Z. */
	if(cam->ortho==BI_ON)
	{
		real ux=(real)(sx-prj.cx)*cam->dist/prj.magx;
		real uy=(real)(prj.cy-sy)*cam->dist/prj.magy;
		org.x=eye.p.x+rgt.x*ux+upv.x*uy;
		org.y=eye.p.y+rgt.y*ux+upv.y*uy;
		org.z=eye.p.z+rgt.z*ux+upv.z*uy;
		dir=fwd;
	}
	else
	{
		org=eye.p;
		BiSetPoint(&dir,(real)(sx-prj.cx)/prj.magx,(real)(prj.cy-sy)/prj.magy,1.0);
		BiRotLtoG(&dir,&dir,&eye.a);
	}

	found=BI_FALSE;
	best=0.0;
	for(i=0; i<srf->np; i++)
	{
		BISRFPOLYGON *plg=&srf->p[i];
		if(plg->nVt<3)
		{
			continue;
		}

		/* Skip faces the renderer culls (one-sided, facing away). */
		BiSubPoint(&v,&plg->center,&eye.p);
		if(plg->backFaceRemove==BI_ON && BiInnerPoint(&v,&plg->normal)>0)
		{
			continue;
		}

		if(ViewPolygonNormal(&n,srf,plg)!=BI_OK)
		{
			continue;
		}
		den=BiInnerPoint(&dir,&n);
		if(BiAbs(den)<1e-9)
		{
			continue;
		}
		BiSubPoint(&v,&srf->v[plg->vt[0]].p,&org);
		t=BiInnerPoint(&v,&n)/den;
		if(t<=0.0 || (found==BI_TRUE && t>=best))
		{
			continue;
		}
		hit.x=org.x+dir.x*t;
		hit.y=org.y+dir.y*t;
		hit.z=org.z+dir.z*t;
		if(ViewInsidePolygon(&hit,srf,plg,&n)==BI_TRUE)
		{
			found=BI_TRUE;
			best=t;
			bestHit=hit;
		}
	}

	if(found!=BI_TRUE)
	{
		return BI_ERR;
	}

	/* New pivot; keep the viewing direction, move so the point is centered. */
	if(cam->ortho!=BI_ON)
	{
		BiSubPoint(&v,&bestHit,&eye.p);
		cam->dist=BiLarger(VIEW_MIN_DIST,BiInnerPoint(&v,&fwd));
	}
	cam->pivot=bestHit;
	cam->showPivot=20;
	return BI_OK;
}

/***************************************************************************/

static void ViewText(int line,const char *str,BICOLOR *col)
{
	BIPOINTS s;
	/* The Win32 draw buffer uses TA_BASELINE: y is the text baseline. */
	BiSetPointS(&s,8,22+16*line);
	BiDrawString2(&s,(char *)str,col);
}

static void ViewTextBottom(int lineFromBottom,const char *str,BICOLOR *col)
{
	long wid,hei;
	BIPOINTS s;
	BiGetWindowSize(&wid,&hei);
	BiSetPointS(&s,8,hei-10-16*lineFromBottom);
	BiDrawString2(&s,(char *)str,col);
}

void ViewDraw(VIEWCAMERA *cam,BISRF *srf,VIEWMODELINFO *info,const char *title,const char *sub)
{
	int i,j;
	char str[256];
	BIPROJ prj;
	BIPOSATT eye;
	BIPOINT light;

	ViewGetProjection(&prj);
	BiSetProjection(&prj);
	if(cam->ortho==BI_ON)
	{
		BiSetProjectionMode(BIPRJ_ORTHO);
		BiSetOrthoDist(cam->dist);
	}
	else
	{
		BiSetProjectionMode(BIPRJ_PERS);
	}

	ViewGetEye(&eye,cam,info);

	/* Light 1000 above the viewer's head, measured along the screen's up
	   direction. With a level view this is the screensaver's light (1000
	   above the eye); when the model is turned over, the light turns with
	   the view, so the underside is lit when it faces the top of the screen. */
	{
		BIVECTOR fwd,rgt,upv;
		ViewGetAxes(&fwd,&rgt,&upv,cam);
		light.x=eye.p.x+upv.x*1000.0;
		light.y=eye.p.y+upv.y*1000.0;
		light.z=eye.p.z+upv.z*1000.0;
	}
	BiSetLightPosition(&light);

	BiClearScreen();
	BiStartBuffer(&eye);
	if(srf!=NULL)
	{
		BiInsSrf(srf,&BiOrgPA);
	}
	if(cam->drawMore!=NULL)
	{
		cam->drawMore(&eye);   /* as the screensaver: the model, then its smoke */
	}
	BiFlushBuffer();

	if(srf!=NULL && cam->edges==BI_ON)
	{
		for(i=0; i<srf->np; i++)
		{
			BISRFPOLYGON *plg=&srf->p[i];
			for(j=0; j<plg->nVt; j++)
			{
				BiOvwLine(&srf->v[plg->vt[j]].p,&srf->v[plg->vt[(j+1)%plg->nVt]].p,&ViewEdgeColor);
			}
		}
	}

	if(cam->showPivot!=0)
	{
		BiOvwMarker(&cam->pivot,&ViewPivotColor,BIMK_CROSS);
		if(cam->showPivot>0)
		{
			cam->showPivot--;
		}
	}

	if(title!=NULL)
	{
		ViewText(0,title,&ViewTextColor);
	}
	if(sub!=NULL)
	{
		ViewText(1,sub,&ViewDimColor);
	}
	if(cam->compact==BI_ON)
	{
		return;
	}
	if(srf!=NULL)
	{
		snprintf(str,BI_ARRAY_SIZE(str),"%d faces, %d vertices   span %.2f  height %.2f  length %.2f",
		    info->np,info->nv,
		    info->max.x-info->min.x,info->max.y-info->min.y,info->max.z-info->min.z);
		ViewText(2,str,&ViewDimColor);
	}
	snprintf(str,BI_ARRAY_SIZE(str),"%s%s%s%s",(cam->ortho==BI_ON ? "Orthographic" : "Perspective"),(cam->edges==BI_ON ? "  +edges" : ""),
	    (BiZBufferMode==BI_ON ? "" : "  depth test OFF (1997 drawing)"),
	    (cam->glow==BI_ON || cam->hasGlow!=BI_TRUE ? "" : "  glow flicker OFF"));
	ViewText(3,str,&ViewDimColor);

	if(cam->help==BI_ON)
	{
		ViewTextBottom(4,"Left drag: rotate    Wheel: zoom    Middle drag: pan",&ViewDimColor);
		ViewTextBottom(3,"Middle click: set rotation center    Right click: reset view",&ViewDimColor);
		ViewTextBottom(2,"Left/Right, PgUp/PgDn: previous/next model    Ctrl+O: open .srf    F5: reload",&ViewDimColor);
		ViewTextBottom(1,"1-6: front/rear/right/left/top/bottom    O: ortho    E: edges    C: center mark    Z: depth test",&ViewDimColor);
		ViewTextBottom(0,"G: glow flicker    H: hide this help    Esc: quit",&ViewDimColor);
	}
}
