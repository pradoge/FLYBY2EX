/* FLYBY2 model viewer: mouse handling. See viewinput.h. */

#include <windows.h>
#include <windowsx.h>
#include <stdlib.h>

#include <impulse.h>

#include "viewcore.h"
#include "viewinput.h"

void ViewInputInit(VIEWINPUT *in)
{
	in->drag=VIEWINPUT_DRAG_NONE;
	in->middleMoved=BI_FALSE;
	in->lastX=0;
	in->lastY=0;
	in->startX=0;
	in->startY=0;
}

int ViewInputDragging(const VIEWINPUT *in)
{
	return (in->drag!=VIEWINPUT_DRAG_NONE ? BI_TRUE : BI_FALSE);
}

int ViewInputMessage(VIEWINPUT *in,VIEWCAMERA *cam,VIEWMODELINFO *info,BISRF *(*getSrf)(void),
                     HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
	int x,y;
	switch(msg)
	{
	case WM_LBUTTONDOWN:
		if(in->drag==VIEWINPUT_DRAG_NONE)
		{
			in->drag=VIEWINPUT_DRAG_ORBIT;
			in->lastX=GET_X_LPARAM(lp);
			in->lastY=GET_Y_LPARAM(lp);
			cam->showPivot=-1;
			SetCapture(w);
			return VIEWINPUT_USED|VIEWINPUT_REDRAW;
		}
		return VIEWINPUT_USED;
	case WM_MBUTTONDOWN:
		if(in->drag==VIEWINPUT_DRAG_NONE)
		{
			in->drag=VIEWINPUT_DRAG_MIDDLE;
			in->middleMoved=BI_FALSE;
			in->startX=in->lastX=GET_X_LPARAM(lp);
			in->startY=in->lastY=GET_Y_LPARAM(lp);
			SetCapture(w);
		}
		return VIEWINPUT_USED;
	case WM_MOUSEMOVE:
		{
			int flags=VIEWINPUT_USED;
			x=GET_X_LPARAM(lp);
			y=GET_Y_LPARAM(lp);
			if(in->drag==VIEWINPUT_DRAG_ORBIT)
			{
				ViewOrbit(cam,x-in->lastX,y-in->lastY);
				flags|=VIEWINPUT_REDRAW;
			}
			else if(in->drag==VIEWINPUT_DRAG_MIDDLE)
			{
				if(in->middleMoved!=BI_TRUE &&
				   (abs(x-in->startX)>VIEWINPUT_CLICK_TOLERANCE || abs(y-in->startY)>VIEWINPUT_CLICK_TOLERANCE))
				{
					in->middleMoved=BI_TRUE;
					cam->showPivot=-1;
				}
				if(in->middleMoved==BI_TRUE)
				{
					ViewPan(cam,x-in->lastX,y-in->lastY);
					flags|=VIEWINPUT_REDRAW;
				}
			}
			if(in->drag!=VIEWINPUT_DRAG_MIDDLE || in->middleMoved==BI_TRUE)
			{
				in->lastX=x;
				in->lastY=y;
			}
			return flags;
		}
	case WM_LBUTTONUP:
		if(in->drag==VIEWINPUT_DRAG_ORBIT)
		{
			in->drag=VIEWINPUT_DRAG_NONE;
			ReleaseCapture();
		}
		return VIEWINPUT_USED;
	case WM_MBUTTONUP:
		if(in->drag==VIEWINPUT_DRAG_MIDDLE)
		{
			int flags=VIEWINPUT_USED|VIEWINPUT_REDRAW;
			int wasClick=(in->middleMoved!=BI_TRUE);
			in->drag=VIEWINPUT_DRAG_NONE;
			ReleaseCapture();
			if(wasClick)
			{
				BISRF *srf=(getSrf!=NULL ? getSrf() : NULL);
				if(srf==NULL || ViewPickPivot(cam,srf,GET_X_LPARAM(lp),GET_Y_LPARAM(lp))!=BI_OK)
				{
					flags|=VIEWINPUT_MISS;
				}
			}
			return flags;
		}
		return VIEWINPUT_USED;
	case WM_RBUTTONUP:
		if(in->drag==VIEWINPUT_DRAG_NONE)
		{
			return VIEWINPUT_USED|VIEWINPUT_RESET;
		}
		return VIEWINPUT_USED;
	case WM_CAPTURECHANGED:
		if(in->drag!=VIEWINPUT_DRAG_NONE)
		{
			in->drag=VIEWINPUT_DRAG_NONE;
			return VIEWINPUT_DEFAULT|VIEWINPUT_REDRAW;
		}
		return VIEWINPUT_DEFAULT;
	case WM_MOUSEWHEEL:
		ViewZoom(cam,(real)GET_WHEEL_DELTA_WPARAM(wp)/(real)WHEEL_DELTA,info);
		return VIEWINPUT_USED|VIEWINPUT_REDRAW;
	}
	return 0;
}
