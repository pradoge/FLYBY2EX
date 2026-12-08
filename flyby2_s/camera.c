#include <stddef.h>
#include <math.h>

#include <impulse.h>

#include "camera.h"

/* The camera layer: see camera.h. */

/* Scene rule. s = how far the main jet would be from the middle of the
   screen if the eye looked at the middle of the aircraft (1 = at the edge).
   Up to KEEP_INSIDE the eye looks at the middle. From there to the edge the
   main jet is held at KEEP_INSIDE. Beyond the edge the main jet moves in by
   up to PULL_IN more (reached when s is 1 + PULL_SPAN), which leaves room on
   the side the other aircraft are on.
   That places the main jet by the screen axes of the first view. When the
   eye looks steeply up, the axes turn as the eye turns and the main jet can
   land farther out than meant, so the result is checked with the axes the
   eye will really have: the main jet is never farther out than EDGE_LIMIT
   (the eye turns toward it until it is inside). */
#define FLYBY_CAM_KEEP_INSIDE  0.8
#define FLYBY_CAM_PULL_IN      0.45
#define FLYBY_CAM_PULL_SPAN    1.0
#define FLYBY_CAM_EDGE_LIMIT   0.9
#define FLYBY_CAM_EDGE_STEPS   16     /* Halvings when turning toward the main jet */

void FlyByCameraInit(FLYBY_CAMERA *cam,int lens)
{
	cam->mode=FLYBY_CAM_GROUND;
	cam->lens=lens;
	cam->lensScale=2.0F;
	cam->nearz=0.0F;
	cam->subject=0;
}

void FlyByCameraProjection(const FLYBY_CAMERA *cam,BIPROJ *prj)
{
	if(cam->lens==FLYBY_LENS_WIDE_VIEW && prj->lx*3>prj->ly*4)
	{
		/* Wider than 4:3: the lens of a 4:3 screen of the same height
		   (BiGetStdProjection: magnification = width / sqrt(2)). */
		prj->magx=((real)prj->ly*4.0F/3.0F)/(real)1.41421356;
		prj->magy=prj->magx;
	}
	prj->magx*=cam->lensScale;
	prj->magy*=cam->lensScale;
	if(cam->nearz>0.0F)
	{
		prj->nearz=cam->nearz;
	}
}

static double FlyByCameraNormalize(double v[3])
{
	double l=sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
	if(l>1.0e-12)
	{
		v[0]/=l;
		v[1]/=l;
		v[2]/=l;
	}
	return l;
}

static double FlyByCameraDot(const double a[3],const double b[3])
{
	return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

/* look = the direction a share k of the way from the main jet to the middle. */
static void FlyByCameraBlend(double look[3],const double toMain[3],const double toMid[3],double k)
{
	int i;
	for(i=0; i<3; i++)
	{
		look[i]=toMain[i]+k*(toMid[i]-toMain[i]);
	}
	FlyByCameraNormalize(look);
}

/* How far from the middle of the screen the main jet is when the eye looks
   along look (1 = at an edge). The eye has no bank: its right is level. */
static double FlyByCameraMainAt(const double look[3],const double toMain[3],double tanX,double tanY)
{
	double right[3],up[3],x,y,z,sx,sy;
	z=FlyByCameraDot(toMain,look);
	if(z<=1.0e-6)
	{
		return 1.0e9;
	}
	right[0]=look[2];
	right[1]=0.0;
	right[2]=-look[0];
	if(FlyByCameraNormalize(right)<=1.0e-9)
	{
		return (z>0.999999 ? 0.0 : 1.0e9);   /* Looking straight up or down */
	}
	up[0]=look[1]*right[2]-look[2]*right[1];
	up[1]=look[2]*right[0]-look[0]*right[2];
	up[2]=look[0]*right[1]-look[1]*right[0];
	x=FlyByCameraDot(toMain,right);
	y=FlyByCameraDot(toMain,up);
	sx=fabs(x/z)/tanX;
	sy=fabs(y/z)/tanY;
	return (sx>sy ? sx : sy);
}

void FlyByCameraAimDirection(BIVECTOR *dir,const BIPOINT *eye,real tanX,real tanY,int n,const BIPOINT pos[],const BIPOINT *mainPt)
{
	double mid[3],toMid[3],toMain[3],right[3],up[3],look[3];
	double x,y,z,s,sx,sy,keep,u,k;
	int i;

	mid[0]=0.0;
	mid[1]=0.0;
	mid[2]=0.0;
	for(i=0; i<n; i++)
	{
		mid[0]+=(double)pos[i].x/(double)n;
		mid[1]+=(double)pos[i].y/(double)n;
		mid[2]+=(double)pos[i].z/(double)n;
	}
	toMid[0]=mid[0]-(double)eye->x;
	toMid[1]=mid[1]-(double)eye->y;
	toMid[2]=mid[2]-(double)eye->z;
	toMain[0]=(double)mainPt->x-(double)eye->x;
	toMain[1]=(double)mainPt->y-(double)eye->y;
	toMain[2]=(double)mainPt->z-(double)eye->z;
	FlyByCameraNormalize(toMid);
	FlyByCameraNormalize(toMain);

	/* Screen axes when looking at the middle: right is level, up = look x right
	   (x right, y up, z ahead, as everywhere in this program). */
	right[0]=toMid[2];
	right[1]=0.0;
	right[2]=-toMid[0];
	k=1.0;
	if(FlyByCameraNormalize(right)>1.0e-9)
	{
		up[0]=toMid[1]*right[2]-toMid[2]*right[1];
		up[1]=toMid[2]*right[0]-toMid[0]*right[2];
		up[2]=toMid[0]*right[1]-toMid[1]*right[0];
		x=FlyByCameraDot(toMain,right);
		y=FlyByCameraDot(toMain,up);
		z=FlyByCameraDot(toMain,toMid);
		if(z<=1.0e-6)
		{
			k=0.0;   /* The main jet is behind that view: look straight at it */
		}
		else
		{
			sx=fabs(x/z)/(double)tanX;
			sy=fabs(y/z)/(double)tanY;
			s=(sx>sy ? sx : sy);
			if(s>FLYBY_CAM_KEEP_INSIDE)
			{
				keep=FLYBY_CAM_KEEP_INSIDE;
				if(s>1.0)
				{
					u=(s-1.0)/FLYBY_CAM_PULL_SPAN;
					if(u>1.0)
					{
						u=1.0;
					}
					keep-=FLYBY_CAM_PULL_IN*u*u*(3.0-2.0*u);
				}
				k=keep/s;
			}
		}
	}
	/* k = 1 looks at the middle, k = 0 at the main jet. */
	FlyByCameraBlend(look,toMain,toMid,k);
	if(k>0.0 && FlyByCameraMainAt(look,toMain,(double)tanX,(double)tanY)>FLYBY_CAM_EDGE_LIMIT)
	{
		/* Never lose the main jet: turn toward it until it is inside. */
		double lo=0.0,hi=k;
		for(i=0; i<FLYBY_CAM_EDGE_STEPS; i++)
		{
			double half=(lo+hi)/2.0;
			FlyByCameraBlend(look,toMain,toMid,half);
			if(FlyByCameraMainAt(look,toMain,(double)tanX,(double)tanY)<=FLYBY_CAM_EDGE_LIMIT)
			{
				lo=half;
			}
			else
			{
				hi=half;
			}
		}
		FlyByCameraBlend(look,toMain,toMid,lo);
	}
	dir->x=(real)look[0];
	dir->y=(real)look[1];
	dir->z=(real)look[2];
}

void FlyByCameraAim(const FLYBY_CAMERA *cam,BIPOSATT *eye,const BIPROJ *prj,int n,const BIPOINT pos[],const BIPOINT *mainPt)
{
	BIVECTOR vec;
	(void)cam;   /* one mode so far */
	if(n<=1)
	{
		/* The 1997 camera: look exactly at the aircraft. */
		BiSubPoint(&vec,&pos[0],&eye->p);
	}
	else
	{
		FlyByCameraAimDirection(&vec,&eye->p,
		                        (real)prj->lx/(2.0F*prj->magx),
		                        (real)prj->ly/(2.0F*prj->magy),
		                        n,pos,mainPt);
	}
	BiVectorToHeadPitch(&eye->a,&vec);
}

real FlyByCameraEase(long frames)
{
	real u=(real)(frames+1)/(real)FLYBY_CAM_EASE_FRAMES;
	if(u<=0.0F)
	{
		return 0.0F;
	}
	if(u>=1.0F)
	{
		return 1.0F;
	}
	return u*u*(3.0F-2.0F*u);
}

void FlyByCameraAimEased(const FLYBY_CAMERA *cam,BIPOSATT *eye,const BIPROJ *prj,int n,const BIPOINT pos[],int mainNow,int mainBefore,real weight)
{
	BIVECTOR now,before,vec;
	real tanX,tanY,len;

	if(n<=1 || weight>=1.0F || mainBefore==mainNow || mainBefore<0 || mainBefore>=n)
	{
		FlyByCameraAim(cam,eye,prj,n,pos,&pos[mainNow]);
		return;
	}
	if(weight<0.0F)
	{
		weight=0.0F;
	}
	tanX=(real)prj->lx/(2.0F*prj->magx);
	tanY=(real)prj->ly/(2.0F*prj->magy);
	FlyByCameraAimDirection(&now,&eye->p,tanX,tanY,n,pos,&pos[mainNow]);
	FlyByCameraAimDirection(&before,&eye->p,tanX,tanY,n,pos,&pos[mainBefore]);
	vec.x=before.x+weight*(now.x-before.x);
	vec.y=before.y+weight*(now.y-before.y);
	vec.z=before.z+weight*(now.z-before.z);
	len=(real)sqrt((double)(vec.x*vec.x+vec.y*vec.y+vec.z*vec.z));
	if(len<1.0e-6F)
	{
		vec=now;   /* the two views are opposite: no way between them */
	}
	BiVectorToHeadPitch(&eye->a,&vec);
}
