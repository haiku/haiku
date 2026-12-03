#ifndef _HAIKU_BUILD_COMPATIBILITY_DARWIN_ENDIAN
#define _HAIKU_BUILD_COMPATIBILITY_DARWIN_ENDIAN


#include <machine/endian.h>

#include <libkern/OSByteOrder.h>


#define	__LITTLE_ENDIAN	LITTLE_ENDIAN
#define	__BIG_ENDIAN	BIG_ENDIAN
#define	__PDP_ENDIAN	PDP_ENDIAN
#define	__BYTE_ORDER	BYTE_ORDER


#define	htobe16(x)	OSSwapHostToBigInt16(x)
#define	htole16(x)	OSSwapHostToLittleInt16(x)
#define	be16toh(x)	OSSwapBigToHostInt16(x)
#define	le16toh(x)	OSSwapLittleToHostInt16(x)

#define	htobe32(x)	OSSwapHostToBigInt32(x)
#define	htole32(x)	OSSwapHostToLittleInt32(x)
#define	be32toh(x)	OSSwapBigToHostInt32(x)
#define	le32toh(x)	OSSwapLittleToHostInt32(x)

#define	htobe64(x)	OSSwapHostToBigInt64(x)
#define	htole64(x)	OSSwapHostToLittleInt64(x)
#define	be64toh(x)	OSSwapBigToHostInt64(x)
#define	le64toh(x)	OSSwapLittleToHostInt64(x)


#endif	// _HAIKU_BUILD_COMPATIBILITY_DARWIN_ENDIAN
