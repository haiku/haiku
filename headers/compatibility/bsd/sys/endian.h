/*
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef _BSD_SYS_ENDIAN_H_
#define _BSD_SYS_ENDIAN_H_


#include <endian.h>


#define bswap16(x) __swap_int16(x)
#define bswap32(x) __swap_int32(x)
#define bswap64(x) __swap_int64(x)


#endif	/* _BSD_SYS_ENDIAN_H_ */
