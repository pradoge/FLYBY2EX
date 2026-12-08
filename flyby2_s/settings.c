/* FLYBY2 settings file: folders, OneDrive, saving, Export/Import, the old
   registry values, and the startup timing log. The text format itself is in
   settingsfmt.c. See settings.h. */

#include <windows.h>
#include <initguid.h>
#include <knownfolders.h>
#include <shlobj.h>

#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include <bistr.h>

#include "lineup.h"
#include "settings.h"

/* Cloud-file attributes (OneDrive "Files On-Demand"); older SDKs lack some. */
#ifndef FILE_ATTRIBUTE_RECALL_ON_OPEN
#define FILE_ATTRIBUTE_RECALL_ON_OPEN        0x00040000
#endif
#ifndef FILE_ATTRIBUTE_PINNED
#define FILE_ATTRIBUTE_PINNED                0x00080000
#endif
#ifndef FILE_ATTRIBUTE_UNPINNED
#define FILE_ATTRIBUTE_UNPINNED              0x00100000
#endif
#ifndef FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS
#define FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS 0x00400000
#endif
#define FLYBY_CLOUD_ONLY (FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_OFFLINE)

#define FLYBY_PATH_LEN 520

/* Old registry locations (Buckets 2, 5c, 12a). */
#define FLYBY_REG_AIRCRAFT "Software\\FLYBY2\\Aircraft"
#define FLYBY_REG_OPTIONS  "Software\\FLYBY2"


/* ---- paths ---- */

static void FlyByWCopy(wchar_t *dst,size_t size,const wchar_t *src)
{
	size_t n=wcslen(src);
	if(size==0)
	{
		return;
	}
	if(n>=size)
	{
		n=size-1;
	}
	memmove(dst,src,n*sizeof(wchar_t));
	dst[n]=0;
}

static void FlyByWAppend(wchar_t *dst,size_t size,const wchar_t *src)
{
	size_t n=wcslen(dst);
	if(n<size)
	{
		FlyByWCopy(dst+n,size-n,src);
	}
}

/* <known folder>\FLYBY2, or "" if Windows can't say where the folder is. */
static void FlyBySettingsDir(const KNOWNFOLDERID *id,wchar_t dir[FLYBY_PATH_LEN])
{
	PWSTR p=NULL;
	dir[0]=0;
	if(SUCCEEDED(SHGetKnownFolderPath(id,0,NULL,&p)) && p!=NULL &&
	   wcslen(p)+16<FLYBY_PATH_LEN)
	{
		FlyByWCopy(dir,FLYBY_PATH_LEN,p);
		FlyByWAppend(dir,FLYBY_PATH_LEN,L"\\FLYBY2");
	}
	if(p!=NULL)
	{
		CoTaskMemFree(p);
	}
}

/* dir\FLYBY2 Settings<ext>, or "" if dir is "". */
static void FlyBySettingsFile(wchar_t file[FLYBY_PATH_LEN],const wchar_t *dir,const wchar_t *ext)
{
	file[0]=0;
	if(dir[0]!=0)
	{
		FlyByWCopy(file,FLYBY_PATH_LEN,dir);
		FlyByWAppend(file,FLYBY_PATH_LEN,L"\\FLYBY2 Settings");
		FlyByWAppend(file,FLYBY_PATH_LEN,ext);
	}
}

/* Documents can be a OneDrive folder (folder backup); the mirror is in
   %LOCALAPPDATA%, which OneDrive never touches. */
static void FlyBySettingsDirs(wchar_t docDir[FLYBY_PATH_LEN],wchar_t mirDir[FLYBY_PATH_LEN])
{
	FlyBySettingsDir(&FOLDERID_Documents,docDir);
	FlyBySettingsDir(&FOLDERID_LocalAppData,mirDir);
}


/* ---- reading ---- */

static char FlyBySettingsText[FLYBY_SETTINGS_MAX_TEXT];

/* The whole file into FlyBySettingsText. Returns its length, or -1.
   allowDownload 0: an online-only (OneDrive) file is not opened (*cloudOnly=1). */
static int FlyBySettingsReadRaw(const wchar_t *path,int allowDownload,int *cloudOnly)
{
	DWORD attr,size,got=0;
	HANDLE h;
	BOOL ok;

	if(path[0]==0)
	{
		return -1;
	}
	attr=GetFileAttributesW(path);
	if(attr==INVALID_FILE_ATTRIBUTES || (attr&FILE_ATTRIBUTE_DIRECTORY)!=0)
	{
		return -1;
	}
	if(allowDownload==0 && (attr&FLYBY_CLOUD_ONLY)!=0)
	{
		if(cloudOnly!=NULL)
		{
			*cloudOnly=1;
		}
		return -1;
	}
	h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,
	              OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return -1;
	}
	size=GetFileSize(h,NULL);
	if(size==INVALID_FILE_SIZE || size>FLYBY_SETTINGS_MAX_TEXT)
	{
		CloseHandle(h);
		return -1;
	}
	ok=ReadFile(h,FlyBySettingsText,size,&got,NULL);
	CloseHandle(h);
	return (ok && got==size ? (int)got : -1);
}

static int FlyBySettingsReadPath(const wchar_t *path,int allowDownload,FLYBY_SETTINGS *s,int *cloudOnly)
{
	int n=FlyBySettingsReadRaw(path,allowDownload,cloudOnly);
	return (n>=0 && FlyBySettingsParse(s,FlyBySettingsText,n));
}

/* OneDrive conflict copies sit beside the file, e.g. "FLYBY2 Settings-PCNAME.txt". */
static void FlyBySettingsFindConflicts(const wchar_t *docDir,FLYBY_SETTINGS_INFO *info)
{
	wchar_t pattern[FLYBY_PATH_LEN];
	WIN32_FIND_DATAW fd;
	HANDLE h;

	if(docDir[0]==0)
	{
		return;
	}
	FlyBySettingsFile(pattern,docDir,L"*.txt");
	h=FindFirstFileW(pattern,&fd);
	if(h==INVALID_HANDLE_VALUE)
	{
		return;
	}
	do
	{
		if((fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==0 &&
		   CompareStringOrdinal(fd.cFileName,-1,L"FLYBY2 Settings.txt",-1,TRUE)!=CSTR_EQUAL)
		{
			if(info->nConflicts==0)
			{
				FlyByWCopy(info->conflict,sizeof(info->conflict)/sizeof(info->conflict[0]),fd.cFileName);
			}
			info->nConflicts++;
		}
	} while(FindNextFileW(h,&fd));
	FindClose(h);
}

void FlyBySettingsLoad(FLYBY_SETTINGS *s,int allowDownload,FLYBY_SETTINGS_INFO *infoOut)
{
	static FLYBY_SETTINGS doc,mir;
	FLYBY_SETTINGS_INFO tmp,*info=(infoOut!=NULL ? infoOut : &tmp);
	wchar_t docDir[FLYBY_PATH_LEN],mirDir[FLYBY_PATH_LEN],bak[FLYBY_PATH_LEN];
	int docOk,mirOk;

	memset(info,0,sizeof(*info));
	FlyBySettingsDirs(docDir,mirDir);
	FlyBySettingsFile(info->documentsFile,docDir,L".txt");
	FlyBySettingsFile(info->mirrorFile,mirDir,L".txt");

	docOk=FlyBySettingsReadPath(info->documentsFile,allowDownload,&doc,&info->documentsCloudOnly);
	mirOk=FlyBySettingsReadPath(info->mirrorFile,1,&mir,NULL);

	/* The newer copy wins (Saved= inside the file; file times change when
	   OneDrive syncs). Same age: the Documents copy. */
	if(docOk && (!mirOk || FlyBySettingsCompareSaved(&doc,&mir)>=0))
	{
		*s=doc;
		info->source=FLYBY_SETTINGS_FROM_DOCUMENTS;
	}
	else if(mirOk)
	{
		*s=mir;
		info->source=FLYBY_SETTINGS_FROM_MIRROR;
	}
	else
	{
		/* Both missing or damaged: the backups, then the old registry values. */
		FlyBySettingsFile(bak,docDir,L".bak");
		if(FlyBySettingsReadPath(bak,allowDownload,&doc,NULL))
		{
			*s=doc;
			info->source=FLYBY_SETTINGS_FROM_DOCUMENTS_BAK;
		}
		else
		{
			FlyBySettingsFile(bak,mirDir,L".bak");
			if(FlyBySettingsReadPath(bak,1,&mir,NULL))
			{
				*s=mir;
				info->source=FLYBY_SETTINGS_FROM_MIRROR_BAK;
			}
			else
			{
				FlyBySettingsDefaults(s);
				info->source=(FlyBySettingsReadRegistry(s) ? FLYBY_SETTINGS_FROM_REGISTRY : FLYBY_SETTINGS_FROM_DEFAULTS);
			}
		}
	}

	if(allowDownload!=0)   /* Settings dialog only: keep the screensaver's start short */
	{
		FlyBySettingsFindConflicts(docDir,info);
	}
}


/* ---- writing ---- */

/* "Always keep on this device" for a folder inside OneDrive, so its files
   are never made online-only. Does nothing elsewhere. */
static void FlyBySettingsPin(const wchar_t *dir)
{
	static const wchar_t * const var[]={L"OneDrive",L"OneDriveConsumer",L"OneDriveCommercial"};
	wchar_t root[FLYBY_PATH_LEN];
	int i,inside=0;
	DWORD attr;

	for(i=0; i<3 && inside==0; i++)
	{
		DWORD n=GetEnvironmentVariableW(var[i],root,FLYBY_PATH_LEN);
		if(0<n && n<FLYBY_PATH_LEN && wcslen(dir)>n && (dir[n]==L'\\' || dir[n]==L'/') &&
		   CompareStringOrdinal(dir,(int)n,root,(int)n,TRUE)==CSTR_EQUAL)
		{
			inside=1;
		}
	}
	if(inside==0)
	{
		return;
	}
	attr=GetFileAttributesW(dir);
	if(attr!=INVALID_FILE_ATTRIBUTES && (attr&FILE_ATTRIBUTE_PINNED)==0)
	{
		DWORD keep=attr&(FILE_ATTRIBUTE_ARCHIVE|FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_NOT_CONTENT_INDEXED|
		                 FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_SYSTEM);
		SetFileAttributesW(dir,keep|FILE_ATTRIBUTE_PINNED);   /* best effort */
	}
}

static int FlyBySettingsWriteRaw(const wchar_t *path,const char *text,int len)
{
	HANDLE h;
	DWORD put=0;
	BOOL ok;
	h=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
	if(h==INVALID_HANDLE_VALUE)
	{
		return 0;
	}
	ok=WriteFile(h,text,(DWORD)len,&put,NULL);
	if(ok)
	{
		ok=FlushFileBuffers(h);
	}
	CloseHandle(h);
	return (ok && put==(DWORD)len);
}

/* Writes dir\FLYBY2 Settings.txt without ever leaving it half written: the
   text goes to a .tmp file, the old file is copied to .bak, and the .tmp
   replaces the file in one step. Then the file is read back and compared. */
static int FlyBySettingsWriteOne(const wchar_t *dir,const char *text,int len)
{
	wchar_t file[FLYBY_PATH_LEN],tmp[FLYBY_PATH_LEN],bak[FLYBY_PATH_LEN];
	int n;

	if(dir[0]==0)
	{
		return 0;
	}
	CreateDirectoryW(dir,NULL);   /* fails harmlessly if it exists */
	FlyBySettingsFile(file,dir,L".txt");
	FlyBySettingsFile(tmp,dir,L".tmp");
	FlyBySettingsFile(bak,dir,L".bak");

	if(!FlyBySettingsWriteRaw(tmp,text,len))
	{
		DeleteFileW(tmp);
		return 0;
	}
	if(GetFileAttributesW(file)!=INVALID_FILE_ATTRIBUTES)
	{
		CopyFileW(file,bak,FALSE);
	}
	if(!MoveFileExW(tmp,file,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
	{
		DeleteFileW(tmp);
		return 0;
	}
	n=FlyBySettingsReadRaw(file,1,NULL);
	return (n==len && memcmp(FlyBySettingsText,text,(size_t)len)==0);
}

static void FlyBySettingsStampNow(FLYBY_SETTINGS *s)
{
	SYSTEMTIME st;
	GetSystemTime(&st);   /* UTC */
	snprintf(s->saved,sizeof(s->saved),"%04u-%02u-%02uT%02u:%02u:%02uZ",
	         (unsigned)st.wYear,(unsigned)st.wMonth,(unsigned)st.wDay,
	         (unsigned)st.wHour,(unsigned)st.wMinute,(unsigned)st.wSecond);
}

static char FlyBySettingsOut[FLYBY_SETTINGS_MAX_TEXT];

int FlyBySettingsSave(FLYBY_SETTINGS *s)
{
	wchar_t docDir[FLYBY_PATH_LEN],mirDir[FLYBY_PATH_LEN];
	int n,result=0;

	FlyBySettingsStampNow(s);
	s->valid=1;
	s->version=FLYBY_SETTINGS_VERSION;
	n=FlyBySettingsFormat(s,FlyBySettingsOut,sizeof(FlyBySettingsOut));
	if(n<0)
	{
		return 0;
	}
	FlyBySettingsDirs(docDir,mirDir);
	if(docDir[0]!=0)
	{
		CreateDirectoryW(docDir,NULL);
		FlyBySettingsPin(docDir);
		if(FlyBySettingsWriteOne(docDir,FlyBySettingsOut,n))
		{
			result|=FLYBY_SETTINGS_SAVED_DOCUMENTS;
		}
	}
	if(FlyBySettingsWriteOne(mirDir,FlyBySettingsOut,n))
	{
		result|=FLYBY_SETTINGS_SAVED_MIRROR;
	}
	return result;
}

int FlyBySettingsExport(const FLYBY_SETTINGS *s,const wchar_t *path)
{
	static FLYBY_SETTINGS copy;
	int n;
	copy=*s;
	FlyBySettingsStampNow(&copy);
	copy.valid=1;
	copy.version=FLYBY_SETTINGS_VERSION;
	n=FlyBySettingsFormat(&copy,FlyBySettingsOut,sizeof(FlyBySettingsOut));
	return (n>=0 && FlyBySettingsWriteRaw(path,FlyBySettingsOut,n));
}

int FlyBySettingsImport(FLYBY_SETTINGS *s,const wchar_t *path)
{
	static FLYBY_SETTINGS in;
	if(!FlyBySettingsReadPath(path,1,&in,NULL))
	{
		return 0;
	}
	*s=in;   /* replace all: anything the file doesn't mention is now its default */
	return 1;
}


/* ---- the old registry values ---- */

static int FlyBySettingsRegBool(HKEY key,const char *name,int *v)
{
	DWORD value=0,type=0,size=sizeof(value);
	if(RegQueryValueExA(key,name,NULL,&type,(BYTE *)&value,&size)==ERROR_SUCCESS && type==REG_DWORD)
	{
		*v=(value!=0 ? 1 : 0);
		return 1;
	}
	return 0;
}

int FlyBySettingsReadRegistry(FLYBY_SETTINGS *s)
{
	int i,found=0;
	HKEY key;

	if(RegOpenKeyExA(HKEY_CURRENT_USER,FLYBY_REG_AIRCRAFT,0,KEY_READ,&key)==ERROR_SUCCESS)
	{
		for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
		{
			found|=FlyBySettingsRegBool(key,FlyByAircraft[i].key,&s->aircraft[i]);
		}
		RegCloseKey(key);
	}
	if(RegOpenKeyExA(HKEY_CURRENT_USER,FLYBY_REG_OPTIONS,0,KEY_READ,&key)==ERROR_SUCCESS)
	{
		found|=FlyBySettingsRegBool(key,"SteadyTiming",&s->steadyTiming);
		found|=FlyBySettingsRegBool(key,"GlowFlicker",&s->glowFlicker);
		RegCloseKey(key);
	}
	return found;
}

/* Deletes the key only when nothing else is left in it. */
static void FlyBySettingsRegDeleteIfEmpty(const char *path)
{
	HKEY key;
	DWORD nSub=1,nVal=1;
	if(RegOpenKeyExA(HKEY_CURRENT_USER,path,0,KEY_READ,&key)==ERROR_SUCCESS)
	{
		LONG r=RegQueryInfoKeyA(key,NULL,NULL,NULL,&nSub,NULL,NULL,&nVal,NULL,NULL,NULL,NULL);
		RegCloseKey(key);
		if(r==ERROR_SUCCESS && nSub==0 && nVal==0)
		{
			RegDeleteKeyA(HKEY_CURRENT_USER,path);
		}
	}
}

void FlyBySettingsDeleteRegistry(void)
{
	int i;
	HKEY key;
	if(RegOpenKeyExA(HKEY_CURRENT_USER,FLYBY_REG_AIRCRAFT,0,KEY_SET_VALUE,&key)==ERROR_SUCCESS)
	{
		for(i=0; i<FlyByNumAircraft && i<FLYBY_MAX_AIRCRAFT; i++)
		{
			RegDeleteValueA(key,FlyByAircraft[i].key);
		}
		RegCloseKey(key);
	}
	FlyBySettingsRegDeleteIfEmpty(FLYBY_REG_AIRCRAFT);
	if(RegOpenKeyExA(HKEY_CURRENT_USER,FLYBY_REG_OPTIONS,0,KEY_SET_VALUE,&key)==ERROR_SUCCESS)
	{
		RegDeleteValueA(key,"SteadyTiming");
		RegDeleteValueA(key,"GlowFlicker");
		RegCloseKey(key);
	}
	FlyBySettingsRegDeleteIfEmpty(FLYBY_REG_OPTIONS);
}


/* ---- the settings the screensaver uses ---- */

static FLYBY_SETTINGS_INFO FlyBySettingsGetInfo;

const FLYBY_SETTINGS *FlyBySettingsGet(void)
{
	static FLYBY_SETTINGS cache;
	static int loaded=0;
	if(loaded==0)
	{
		FlyByTimingMark(FLYBY_TIMING_SETTINGS_START);
		FlyBySettingsLoad(&cache,0,&FlyBySettingsGetInfo);
		loaded=1;
		FlyByTimingMark(FLYBY_TIMING_SETTINGS);
	}
	return &cache;
}

void FlyByLoadSelection(int sel[FLYBY_MAX_AIRCRAFT])
{
	int i;
	const FLYBY_SETTINGS *s=FlyBySettingsGet();
	for(i=0; i<FLYBY_MAX_AIRCRAFT; i++)
	{
		sel[i]=(s->aircraft[i]!=0 ? 1 : 0);
	}
}

int FlyByLoadSteadyTiming(void)
{
	return (FlyBySettingsGet()->steadyTiming!=0 ? 1 : 0);
}

int FlyByLoadGlowFlicker(void)
{
	return (FlyBySettingsGet()->glowFlicker!=0 ? 1 : 0);
}

int FlyByLoadWideView(void)
{
	return (FlyBySettingsGet()->wideView!=0 ? 1 : 0);
}

/* [Debug] Scenes: 1-100 = that percent of the passes fly a scene (testing);
   0 = one pass in five is a scene while any scene is shown. */
int FlyByLoadScenes(void)
{
	int n=FlyBySettingsGet()->scenes;
	return ((n>=0 && n<=100) ? n : 0);
}

/* [Debug] TestScene: 0, or the number of aircraft (2 or 3) every pass flies in trail. */
int FlyByLoadTestScene(void)
{
	int n=FlyBySettingsGet()->testScene;
	return ((n==2 || n==3) ? n : 0);
}


/* ---- startup timing log ---- */

static ULONGLONG FlyByTimingAt[FLYBY_TIMING_NUM];

static ULONGLONG FlyByTimingNow(void)
{
	FILETIME ft;
	ULARGE_INTEGER u;
	GetSystemTimePreciseAsFileTime(&ft);
	u.LowPart=ft.dwLowDateTime;
	u.HighPart=ft.dwHighDateTime;
	return u.QuadPart;   /* 100 ns units */
}

static double FlyByTimingMs(ULONGLONG from,ULONGLONG to)
{
	return (from!=0 && to>=from ? (double)(to-from)/10000.0 : -1.0);
}

/* "/s", "/p" or "/c" from the command line ("?" if none). */
static char FlyByTimingMode(void)
{
	const wchar_t *p=GetCommandLineW();
	for(; p!=NULL && *p!=0; p++)
	{
		if((*p==L'/' || *p==L'-') && p[1]!=0)
		{
			wchar_t c=p[1];
			if(c==L's' || c==L'S' || c==L'p' || c==L'P' || c==L'c' || c==L'C')
			{
				return (char)(c|0x20);
			}
		}
	}
	return '?';
}

static void FlyByTimingWrite(void)
{
	static const char * const from[]={"defaults","registry","Documents","mirror","Documents backup","mirror backup"};
	wchar_t docDir[FLYBY_PATH_LEN],mirDir[FLYBY_PATH_LEN],path[FLYBY_PATH_LEN];
	FILETIME created,exited,kernel,user;
	ULONGLONG launch=0;
	SYSTEMTIME st;
	char line[512];
	HANDLE h;
	DWORD put;
	int src=FlyBySettingsGetInfo.source;

	if(GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user))
	{
		ULARGE_INTEGER u;
		u.LowPart=created.dwLowDateTime;
		u.HighPart=created.dwHighDateTime;
		launch=u.QuadPart;
	}
	GetLocalTime(&st);
	snprintf(line,sizeof(line),
	         "%04u-%02u-%02u %02u:%02u:%02u  /%c  launch to init %.1f ms | settings read %.2f ms (%s%s) | "
	         "models %.1f ms | first frame %.1f ms after launch\r\n",
	         (unsigned)st.wYear,(unsigned)st.wMonth,(unsigned)st.wDay,(unsigned)st.wHour,(unsigned)st.wMinute,(unsigned)st.wSecond,
	         FlyByTimingMode(),
	         FlyByTimingMs(launch,FlyByTimingAt[FLYBY_TIMING_INIT]),
	         FlyByTimingMs(FlyByTimingAt[FLYBY_TIMING_SETTINGS_START],FlyByTimingAt[FLYBY_TIMING_SETTINGS]),
	         (0<=src && src<6 ? from[src] : "?"),
	         (FlyBySettingsGetInfo.documentsCloudOnly ? ", Documents copy online-only" : ""),
	         FlyByTimingMs(FlyByTimingAt[FLYBY_TIMING_SETTINGS],FlyByTimingAt[FLYBY_TIMING_MODELS]),
	         FlyByTimingMs(launch,FlyByTimingAt[FLYBY_TIMING_FIRST_FRAME]));

	FlyBySettingsDirs(docDir,mirDir);
	if(mirDir[0]==0)
	{
		return;
	}
	CreateDirectoryW(mirDir,NULL);
	FlyByWCopy(path,FLYBY_PATH_LEN,mirDir);
	FlyByWAppend(path,FLYBY_PATH_LEN,L"\\timing.txt");
	h=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
	if(h!=INVALID_HANDLE_VALUE)
	{
		WriteFile(h,line,(DWORD)strlen(line),&put,NULL);
		CloseHandle(h);
	}
}

void FlyByTimingMark(int point)
{
	static int written=0;
	if(point<0 || FLYBY_TIMING_NUM<=point)
	{
		return;
	}
	FlyByTimingAt[point]=FlyByTimingNow();
	if(point==FLYBY_TIMING_FIRST_FRAME && written==0)
	{
		written=1;
		if(FlyBySettingsGet()->timingLog!=0)
		{
			FlyByTimingWrite();
		}
	}
}
