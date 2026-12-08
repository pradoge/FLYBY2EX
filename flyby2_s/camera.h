#ifndef FLYBY_CAMERA_H_IS_INCLUDED
#define FLYBY_CAMERA_H_IS_INCLUDED

/* The camera layer (Bucket 10a): each frame it turns what is flying into the
   lens and the direction the eye looks. The screensaver's DrawScreen uses it
   every frame.

   Ground camera (the only mode so far): the eye stands where FlyByMain put
   it, as in 1997, and turns to look at the aircraft.
   - One aircraft: it looks exactly at the aircraft, as the 1997 code does.
   - Several aircraft (a scene): it looks at the middle of them while they
     all fit with room to spare. When they do not, it turns toward the main
     jet, so the main jet never leaves the screen (dogfights.md).

   Lens: the 1997 code fixes the WIDTH of the view (about 39 degrees across
   on every screen), so a screen wider than 4:3 loses the top and the bottom
   of the picture and everything looks bigger. FLYBY_LENS_WIDE_VIEW keeps the
   HEIGHT of the 4:3 view on such screens and shows more at the sides: the
   4:3 picture in the middle, at the same size (user, 2026-11-27).
   FLYBY_LENS_1997 is the original lens. On 4:3 and narrower screens the two
   are the same.

   Bucket 11 (pilot's-eye and chase cameras) adds modes that are tied to one
   aircraft and set their own lens and near clip: lensScale, nearz and
   subject are here for them. */

#define FLYBY_CAM_GROUND      0

#define FLYBY_LENS_1997       0
#define FLYBY_LENS_WIDE_VIEW  1

typedef struct
{
	int mode;         /* FLYBY_CAM_... */
	int lens;         /* FLYBY_LENS_... */
	real lensScale;   /* The standard projection is multiplied by this (2.0, as DrawScreen always did) */
	real nearz;       /* Near clip in meters; 0 = leave the standard one */
	int subject;      /* Aircraft a mode is tied to (not used by the ground camera) */
} FLYBY_CAMERA;

/* The 1997 ground camera with the given lens (FLYBY_LENS_...). */
void FlyByCameraInit(FLYBY_CAMERA *cam,int lens);

/* prj: the window's standard projection (BiGetStdProjection) on the way in,
   this camera's lens on the way out. */
void FlyByCameraProjection(const FLYBY_CAMERA *cam,BIPROJ *prj);

/* Turns the eye (heading and pitch; its position and bank are left alone)
   toward the n aircraft at pos[]. mainPt is the main jet's point: the
   aircraft the camera must not lose (only used when n is more than 1). prj
   is the projection FlyByCameraProjection made. */
void FlyByCameraAim(const FLYBY_CAMERA *cam,BIPOSATT *eye,const BIPROJ *prj,int n,const BIPOINT pos[],const BIPOINT *mainPt);

/* The same, while the main jet changes from aircraft mainBefore to aircraft
   mainNow: the eye turns from the view that kept the old main jet to the
   view that keeps the new one. weight = how far it has turned, 0 to 1
   (FlyByCameraEase). */
void FlyByCameraAimEased(const FLYBY_CAMERA *cam,BIPOSATT *eye,const BIPROJ *prj,int n,const BIPOINT pos[],int mainNow,int mainBefore,real weight);

/* weight for FlyByCameraAimEased, frames after the main jet changed: a smooth
   turn over FLYBY_CAM_EASE_FRAMES frames (2 s of flight). */
#define FLYBY_CAM_EASE_FRAMES 20
real FlyByCameraEase(long frames);

/* The scene rule by itself: the direction to look in from eye, for a screen
   that shows tanX to each side and tanY up and down. */
void FlyByCameraAimDirection(BIVECTOR *dir,const BIPOINT *eye,real tanX,real tanY,int n,const BIPOINT pos[],const BIPOINT *mainPt);

#endif
