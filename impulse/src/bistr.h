#ifndef BISTR_H_IS_INCLUDED
#define BISTR_H_IS_INCLUDED

/* Bounded string copies and file opening (FLYBY2, 2026-11).

   These replace strcpy, strcat, strncpy and fopen, which Microsoft's
   compiler reports as unsafe (warning C4996). Text is formatted with
   snprintf, which takes the buffer size.

   BiStrCopy / BiStrAppend never write past the destination size and always
   end the result with a terminating zero; a source that is too long is cut
   short instead of overrunning memory. */

#include <stdio.h>
#include <string.h>

#ifdef _MSC_VER
#include <share.h>
#define BISTR_INLINE static __inline
#else
#define BISTR_INLINE static inline
#endif

BISTR_INLINE void BiStrCopy(char *dst,size_t size,const char *src)
{
	size_t n;
	if(dst==NULL || size==0)
	{
		return;
	}
	n=strlen(src);
	if(n>=size)
	{
		n=size-1;
	}
	memmove(dst,src,n);
	dst[n]=0;
}

BISTR_INLINE void BiStrAppend(char *dst,size_t size,const char *src)
{
	size_t n;
	if(dst==NULL || size==0)
	{
		return;
	}
	n=strlen(dst);
	if(n<size)
	{
		BiStrCopy(dst+n,size-n,src);
	}
}

/* Same as fopen: other programs may still open the file while it is open. */
BISTR_INLINE FILE *BiFileOpen(const char *fn,const char *mode)
{
#ifdef _MSC_VER
	return _fsopen(fn,mode,_SH_DENYNO);
#else
	return fopen(fn,mode);
#endif
}

/* Size of a char array. Passing a pointer by mistake would give the size of
   the pointer; GCC and Clang refuse to compile that. */
#if defined(__GNUC__)
#define BI_ARRAY_SIZE(a) (sizeof(a)+0*sizeof(char[1-2*__builtin_types_compatible_p(__typeof__(a),__typeof__(&(a)[0]))]))
#else
#define BI_ARRAY_SIZE(a) sizeof(a)
#endif

/* Buffer sizes the 1997 library functions expect from their callers. */
#define BI_PATH_LEN 256      /* file names and paths (every caller uses char x[256]) */

#endif
