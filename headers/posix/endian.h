/*
 * Copyright 2003-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef _ENDIAN_H_
#define _ENDIAN_H_

#include <config/HaikuConfig.h>
#include <stdint.h>


/* Defines architecture independent endian constants.
 * The constant reflects the byte order, "4" is the most significant byte,
 * "1" the least significant one.
 */
#define LITTLE_ENDIAN	1234
#define BIG_ENDIAN		4321

#if defined(__HAIKU_LITTLE_ENDIAN)
#	define BYTE_ORDER		LITTLE_ENDIAN
#elif defined(__HAIKU_BIG_ENDIAN)
#	define BYTE_ORDER		BIG_ENDIAN
#endif

#define __BIG_ENDIAN		BIG_ENDIAN
#define __LITTLE_ENDIAN		LITTLE_ENDIAN
#define __BYTE_ORDER		BYTE_ORDER


#if __GNUC__ >= 4
#define __swap_int16(x) __builtin_bswap16(x)
#define __swap_int32(x) __builtin_bswap32(x)
#define __swap_int64(x) __builtin_bswap64(x)
#else
#ifdef __cplusplus
extern "C" {
#endif

extern uint16_t __swap_int16(uint16_t arg);
extern uint32_t __swap_int32(uint32_t arg);
extern uint64_t __swap_int64(uint64_t arg);

#ifdef __cplusplus
} // extern "C"
#endif
#endif

#if BYTE_ORDER == LITTLE_ENDIAN
#define	htobe16(x)	((uint16_t)__swap_int16((x)))
#define	htobe32(x)	((uint32_t)__swap_int32((x)))
#define	htobe64(x)	((uint64_t)__swap_int64((x)))
#define	htole16(x)	((uint16_t)(x))
#define	htole32(x)	((uint32_t)(x))
#define	htole64(x)	((uint64_t)(x))

#define	be16toh(x)	((uint16_t)__swap_int16((x)))
#define	be32toh(x)	((uint32_t)__swap_int32((x)))
#define	be64toh(x)	((uint64_t)__swap_int64((x)))
#define	le16toh(x)	((uint16_t)(x))
#define	le32toh(x)	((uint32_t)(x))
#define	le64toh(x)	((uint64_t)(x))
#elif BYTE_ORDER == BIG_ENDIAN
#define	htobe16(x)	((uint16_t)(x))
#define	htobe32(x)	((uint32_t)(x))
#define	htobe64(x)	((uint64_t)(x))
#define	htole16(x)	((uint16_t)__swap_int16((x)))
#define	htole32(x)	((uint32_t)__swap_int32((x)))
#define	htole64(x)	((uint64_t)__swap_int64((x)))

#define	be16toh(x)	((uint16_t)(x))
#define	be32toh(x)	((uint32_t)(x))
#define	be64toh(x)	((uint64_t)(x))
#define	le16toh(x)	((uint16_t)__swap_int16((x)))
#define	le32toh(x)	((uint32_t)__swap_int32((x)))
#define	le64toh(x)	((uint64_t)__swap_int64((x)))
#endif


#endif	/* _ENDIAN_H_ */
