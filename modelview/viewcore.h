#ifndef VIEWCORE_H_IS_INCLUDED
#define VIEWCORE_H_IS_INCLUDED

/* FLYBY2 model viewer: camera, picking and drawing.
   Uses only the Blue Impulse library, so it draws every model with exactly
   the same software renderer as the screensaver. Window handling lives in
   modelview.c, mouse handling in viewinput.c. Also used by the
   screensaver's Configure aircraft window (flyby2_s/configurator.c). */

#include <impulse.h>

typedef struct
{
	BIPOINT pivot;      /* Center of rotation (model coordinates). */
	real dist;          /* Eye-to-pivot distance (perspective) / zoom (ortho). */
	long h,p;           /* Camera heading and pitch (0x10000 = 360 deg). */
	int ortho;          /* BI_ON: orthographic projection. */
	int edges;          /* BI_ON: draw all edges on top (X-ray). */
	int help;           /* BI_ON: show the key/mouse help. */
	int showPivot;      /* Frames left to show the pivot marker (-1: always). */
	int glow;           /* BI_ON: exhaust glow flicker (as in the screensaver). */
	int hasGlow;        /* BI_TRUE: the model shown has glow faces. */
	int compact;        /* BI_ON: title lines only (the screensaver's Configure
	                       aircraft window); 0 in the model viewer. */
	void (*drawMore)(BIPOSATT *eye);
	                    /* NULL, or called by ViewDraw after the model is on
	                       the draw list and before it is drawn, to add more
	                       (the Configure aircraft window's smoke, Bucket 14b);
	                       eye = the camera. NULL in the model viewer. */
} VIEWCAMERA;

typedef struct
{
	BIPOINT min,max,cen;
	real radius;
	int nv,np;
} VIEWMODELINFO;

void ViewGetModelInfo(VIEWMODELINFO *info,BISRF *srf);

/* Projection used by the viewer: the screensaver's (standard x2 zoom),
   for the current window size, with a near plane suitable for close-ups. */
void ViewGetProjection(BIPROJ *prj);

/* Frame the whole model, 3/4 view from front-left-above. */
void ViewReset(VIEWCAMERA *cam,VIEWMODELINFO *info);

/* Preset views: 1 front, 2 rear, 3 right side, 4 left side, 5 top, 6 bottom.
   Keeps the current pivot and zoom. */
void ViewPreset(VIEWCAMERA *cam,int view);

/* Mouse operations. dx,dy in pixels (screen y down). */
void ViewOrbit(VIEWCAMERA *cam,long dx,long dy);
void ViewPan(VIEWCAMERA *cam,long dx,long dy);
void ViewZoom(VIEWCAMERA *cam,real notches,VIEWMODELINFO *info);

/* Cast a ray through screen pixel (sx,sy). If it hits a visible face, the
   hit point becomes the pivot and the camera moves so that it is centered.
   Returns BI_OK on hit, BI_ERR otherwise. */
int ViewPickPivot(VIEWCAMERA *cam,BISRF *srf,long sx,long sy);

/* Eye position/attitude for the current camera. */
void ViewGetEye(BIPOSATT *eye,VIEWCAMERA *cam,VIEWMODELINFO *info);

/* Draw one frame into the back buffer (caller calls BiSwapBuffers).
   title/sub: text lines shown at the top-left. */
void ViewDraw(VIEWCAMERA *cam,BISRF *srf,VIEWMODELINFO *info,const char *title,const char *sub);

#endif
