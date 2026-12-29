#ifndef _HAIKU_BUILD_COMPATIBILITY_DARWIN_STDLIB
#define _HAIKU_BUILD_COMPATIBILITY_DARWIN_STDLIB


#include_next <stdlib.h>


extern void		*reallocarray(void *ptr, size_t nelem, size_t elsize);


#endif	// _HAIKU_BUILD_COMPATIBILITY_DARWIN_STDLIB
