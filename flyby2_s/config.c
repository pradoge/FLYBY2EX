/* Settings dialog for the FLYBY2 screensaver ("Settings" button in Windows'
   Screen Saver Settings). Called by scrnsave.lib.

   The settings live in one text file (settings.h): Documents\FLYBY2\FLYBY2
   Settings.txt plus a copy on this PC. The first time this dialog opens
   without that file, the old registry values are moved into it. Export...
   and Import... save or load a copy anywhere (USB stick, new PC, a friend);
   Import replaces every setting and is kept only if OK is pressed.
   Configure aircraft... (configurator.c) sets each aircraft's own exhaust
   glow flicker; those changes are also kept only if OK is pressed. So are
   the changes made in Edit maneuvers... (maneditor.c). */

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <scrnsave.h>
#include <string.h>
#include <wchar.h>

#include "lineup.h"
#include "settings.h"
#include "configurator.h"
#include "maneditor.h"
#include "flyby2_s_res.h"

static FLYBY_SETTINGS DlgSettings;     /* what OK saves */
static FLYBY_SETTINGS_INFO DlgInfo;
static int DlgRegistryLeft=0;          /* registry values still there (not yet moved) */

#define DLG_TEXT_LEN 1200

static void DlgAppend(wchar_t *dst,size_t size,const wchar_t *src)
{
	size_t n=wcslen(dst),m=wcslen(src);
	if(n+m>=size)
	{
		m=(n<size ? size-1-n : 0);
	}
	memmove(dst+n,src,m*sizeof(wchar_t));
	dst[n+m]=0;
}

static void FillAircraftList(HWND lv)
{
	int i;
	RECT rc;
	LVCOLUMNA col;

	ListView_SetExtendedListViewStyle(lv,LVS_EX_CHECKBOXES|LVS_EX_FULLROWSELECT);

	GetClientRect(lv,&rc);
	ZeroMemory(&col,sizeof(col));
	col.mask=LVCF_WIDTH;
	col.cx=rc.right-rc.left-GetSystemMetrics(SM_CXVSCROLL);
	SendMessageA(lv,LVM_INSERTCOLUMNA,0,(LPARAM)&col);

	for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
	{
		LVITEMA item;
		ZeroMemory(&item,sizeof(item));
		item.mask=LVIF_TEXT|LVIF_PARAM;
		item.iItem=i;
		item.pszText=(LPSTR)FlyByAircraft[i].name;
		item.lParam=i;
		SendMessageA(lv,LVM_INSERTITEMA,0,(LPARAM)&item);
	}
}

/* Lineup index of list row i, or -1. */
static int RowAircraft(HWND lv,int i)
{
	LVITEMA item;
	ZeroMemory(&item,sizeof(item));
	item.mask=LVIF_PARAM;
	item.iItem=i;
	if(SendMessageA(lv,LVM_GETITEMA,0,(LPARAM)&item) && 0<=item.lParam && item.lParam<FLYBY_MAX_AIRCRAFT)
	{
		return (int)item.lParam;
	}
	return -1;
}

static void SetAllChecks(HWND lv,BOOL check)
{
	int i,n=ListView_GetItemCount(lv);
	for(i=0; i<n; i++)
	{
		ListView_SetCheckState(lv,i,check);
	}
}

/* Settings -> controls. */
static void ShowSettings(HWND w,HWND lv,const FLYBY_SETTINGS *s)
{
	int i,n=ListView_GetItemCount(lv);
	for(i=0; i<n; i++)
	{
		int a=RowAircraft(lv,i);
		if(a>=0)
		{
			ListView_SetCheckState(lv,i,s->aircraft[a] ? TRUE : FALSE);
		}
	}
	CheckDlgButton(w,IDC_STEADY_TIMING,s->steadyTiming ? BST_CHECKED : BST_UNCHECKED);
	CheckDlgButton(w,IDC_GLOW_FLICKER,s->glowFlicker ? BST_CHECKED : BST_UNCHECKED);
	CheckDlgButton(w,IDC_WIDE_VIEW,s->wideView ? BST_CHECKED : BST_UNCHECKED);
}

/* Controls -> settings. Returns the number of aircraft ticked. */
static int ReadSettings(HWND w,HWND lv,FLYBY_SETTINGS *s)
{
	int i,n=ListView_GetItemCount(lv),nOn=0;
	for(i=0; i<n; i++)
	{
		int a=RowAircraft(lv,i);
		if(a>=0)
		{
			s->aircraft[a]=(ListView_GetCheckState(lv,i) ? 1 : 0);
			nOn+=s->aircraft[a];
		}
	}
	s->steadyTiming=(IsDlgButtonChecked(w,IDC_STEADY_TIMING)==BST_CHECKED);
	s->glowFlicker=(IsDlgButtonChecked(w,IDC_GLOW_FLICKER)==BST_CHECKED);
	s->wideView=(IsDlgButtonChecked(w,IDC_WIDE_VIEW)==BST_CHECKED);
	return nOn;
}

/* The line under the checkboxes: where the settings live, plus a note. */
static void ShowInfo(HWND w,const wchar_t *note)
{
	wchar_t text[DLG_TEXT_LEN];
	text[0]=0;
	if(note!=NULL && note[0]!=0)
	{
		DlgAppend(text,DLG_TEXT_LEN,note);
	}
	else if(DlgInfo.nConflicts>0)
	{
		DlgAppend(text,DLG_TEXT_LEN,L"OneDrive left a conflict copy beside the settings file: \"");
		DlgAppend(text,DLG_TEXT_LEN,DlgInfo.conflict);
		DlgAppend(text,DLG_TEXT_LEN,L"\". Use Import... to use it, then delete it.");
	}
	else
	{
		DlgAppend(text,DLG_TEXT_LEN,L"Settings file: ");
		DlgAppend(text,DLG_TEXT_LEN,DlgInfo.documentsFile[0]!=0 ? DlgInfo.documentsFile : DlgInfo.mirrorFile);
	}
	SetDlgItemTextW(w,IDC_SETTINGS_INFO,text);
}

/* First run with the new file: the registry values go into it. They are
   removed only once the Documents copy is written and read back. */
static void MoveFromRegistry(HWND w)
{
	int r;
	if(DlgInfo.source!=FLYBY_SETTINGS_FROM_REGISTRY)
	{
		return;
	}
	DlgRegistryLeft=1;
	r=FlyBySettingsSave(&DlgSettings);
	if((r&FLYBY_SETTINGS_SAVED_DOCUMENTS)!=0)
	{
		FlyBySettingsDeleteRegistry();
		DlgRegistryLeft=0;
		ShowInfo(w,L"Your settings were moved from the registry into Documents\\FLYBY2\\FLYBY2 Settings.txt.");
	}
}

static int PickFile(HWND w,int save,wchar_t *path,DWORD pathLen)
{
	OPENFILENAMEW ofn;
	ZeroMemory(&ofn,sizeof(ofn));
	ofn.lStructSize=sizeof(ofn);
	ofn.hwndOwner=w;
	ofn.lpstrFilter=L"Text files (*.txt)\0*.txt\0All files (*.*)\0*.*\0";
	ofn.lpstrFile=path;
	ofn.nMaxFile=pathLen;
	ofn.lpstrDefExt=L"txt";
	if(save!=0)
	{
		ofn.lpstrTitle=L"Export FLYBY2 settings";
		ofn.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;
		return GetSaveFileNameW(&ofn)!=0;
	}
	ofn.lpstrTitle=L"Import FLYBY2 settings";
	ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_HIDEREADONLY;
	return GetOpenFileNameW(&ofn)!=0;
}

static void Export(HWND w,HWND lv)
{
	static FLYBY_SETTINGS out;
	wchar_t path[MAX_PATH],note[DLG_TEXT_LEN];
	path[0]=0;
	DlgAppend(path,MAX_PATH,L"FLYBY2 Settings.txt");
	if(!PickFile(w,1,path,MAX_PATH))
	{
		return;
	}
	out=DlgSettings;
	ReadSettings(w,lv,&out);   /* what the dialog shows now, saved or not */
	if(!FlyBySettingsExport(&out,path))
	{
		MessageBoxW(w,L"The settings could not be written to that file.",L"FLYBY2 Settings",MB_OK|MB_ICONWARNING);
		return;
	}
	note[0]=0;
	DlgAppend(note,DLG_TEXT_LEN,L"Exported to ");
	DlgAppend(note,DLG_TEXT_LEN,path);
	ShowInfo(w,note);
}

static void Import(HWND w,HWND lv)
{
	static FLYBY_SETTINGS in;
	wchar_t path[MAX_PATH],note[DLG_TEXT_LEN];
	path[0]=0;
	if(!PickFile(w,0,path,MAX_PATH))
	{
		return;
	}
	if(!FlyBySettingsImport(&in,path))
	{
		MessageBoxW(w,L"That file is not a FLYBY2 settings file (it has no [File] Version= line).\n"
		              L"Nothing was changed.",L"FLYBY2 Settings",MB_OK|MB_ICONINFORMATION);
		return;
	}
	DlgSettings=in;
	ShowSettings(w,lv,&DlgSettings);
	note[0]=0;
	DlgAppend(note,DLG_TEXT_LEN,L"Imported ");
	DlgAppend(note,DLG_TEXT_LEN,path);
	DlgAppend(note,DLG_TEXT_LEN,L". Press OK to keep these settings, or Cancel to go back.");
	ShowInfo(w,note);
}

static int Save(HWND w)
{
	int r=FlyBySettingsSave(&DlgSettings);
	if(r==0)
	{
		wchar_t msg[DLG_TEXT_LEN];
		msg[0]=0;
		DlgAppend(msg,DLG_TEXT_LEN,L"The settings could not be saved to\n");
		DlgAppend(msg,DLG_TEXT_LEN,DlgInfo.documentsFile);
		DlgAppend(msg,DLG_TEXT_LEN,L"\nor\n");
		DlgAppend(msg,DLG_TEXT_LEN,DlgInfo.mirrorFile);
		MessageBoxW(w,msg,L"FLYBY2 Settings",MB_OK|MB_ICONWARNING);
		return 0;
	}
	if((r&FLYBY_SETTINGS_SAVED_DOCUMENTS)==0)
	{
		wchar_t msg[DLG_TEXT_LEN];
		msg[0]=0;
		DlgAppend(msg,DLG_TEXT_LEN,L"The settings were saved on this PC, but not to\n");
		DlgAppend(msg,DLG_TEXT_LEN,DlgInfo.documentsFile);
		DlgAppend(msg,DLG_TEXT_LEN,L"\nThe screensaver will use them; use Export... to keep a copy elsewhere.");
		MessageBoxW(w,msg,L"FLYBY2 Settings",MB_OK|MB_ICONINFORMATION);
	}
	else if(DlgRegistryLeft!=0)
	{
		FlyBySettingsDeleteRegistry();
		DlgRegistryLeft=0;
	}
	return 1;
}

BOOL WINAPI ScreenSaverConfigureDialog(HWND w,UINT msg,WPARAM wp,LPARAM lp)
{
	HWND lv=GetDlgItem(w,IDC_AIRCRAFT_LIST);

	switch(msg)
	{
	case WM_INITDIALOG:
		FlyBySettingsLoad(&DlgSettings,1,&DlgInfo);   /* may download the OneDrive copy */
		FillAircraftList(lv);
		ShowSettings(w,lv,&DlgSettings);
		ShowInfo(w,NULL);
		MoveFromRegistry(w);
#ifdef FLYBY_NO_CONFIGURATOR
		ShowWindow(GetDlgItem(w,IDC_CONFIGURE),SW_HIDE);   /* OpenGL build: no Configure aircraft window */
		ShowWindow(GetDlgItem(w,IDC_EDIT_MANEUVERS),SW_HIDE);   /* ... and no Edit maneuvers window */
#endif
		return TRUE;

	case WM_COMMAND:
		switch(LOWORD(wp))
		{
		case IDC_SELECT_ALL:
			SetAllChecks(lv,TRUE);
			return TRUE;
		case IDC_SELECT_NONE:
			SetAllChecks(lv,FALSE);
			return TRUE;
		case IDC_EXPORT:
			Export(w,lv);
			return TRUE;
		case IDC_IMPORT:
			Import(w,lv);
			return TRUE;
#ifndef FLYBY_NO_CONFIGURATOR
		case IDC_CONFIGURE:
			/* Changes join the dialog's settings; OK saves them, Cancel drops them.
			   The aircraft ticks go both ways (Include in the flyby). */
			ReadSettings(w,lv,&DlgSettings);
			if(FlyByConfigureAircraft(w,&DlgSettings,IsDlgButtonChecked(w,IDC_GLOW_FLICKER)==BST_CHECKED))
			{
				ShowSettings(w,lv,&DlgSettings);
			}
			return TRUE;
		case IDC_EDIT_MANEUVERS:
			/* Changes join the dialog's settings; OK saves them, Cancel drops them. */
			ReadSettings(w,lv,&DlgSettings);
			FlyByEditManeuvers(w,&DlgSettings);
			return TRUE;
#endif
		case IDOK:
			if(ReadSettings(w,lv,&DlgSettings)==0)
			{
				MessageBoxA(w,"Please select at least one aircraft.","FLYBY2 Settings",MB_OK|MB_ICONINFORMATION);
				return TRUE;
			}
			if(Save(w))
			{
				EndDialog(w,TRUE);
			}
			return TRUE;
		case IDCANCEL:
			EndDialog(w,FALSE);
			return TRUE;
		}
		break;
	}
	return FALSE;
}

/* scrnsave.lib only shows the Settings dialog if this returns TRUE. */
BOOL WINAPI RegisterDialogClasses(HANDLE hinst)
{
	INITCOMMONCONTROLSEX icc;
	icc.dwSize=sizeof(icc);
	icc.dwICC=ICC_LISTVIEW_CLASSES|ICC_BAR_CLASSES;   /* BAR: the trackbars in Configure aircraft */
	InitCommonControlsEx(&icc);
#ifndef FLYBY_NO_CONFIGURATOR
	FlyByConfiguratorRegister((HINSTANCE)hinst);
	FlyByManeuverEditorRegister((HINSTANCE)hinst);
#endif
	return TRUE;
}
