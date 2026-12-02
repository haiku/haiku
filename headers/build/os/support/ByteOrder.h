/*
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef _BUILD_BYTE_ORDER_H
#define _BUILD_BYTE_ORDER_H

#include <endian.h>

// Define the private byteswapping routines (if they aren't already.)
#ifndef __swap_int64
#	if __GNUC__ >= 4
#		define __swap_int16(x) __builtin_bswap16(x)
#		define __swap_int32(x) __builtin_bswap32(x)
#		define __swap_int64(x) __builtin_bswap64(x)
#	endif
#endif

#include <../os/support/ByteOrder.h>

#endif	/* _BUILD_BYTE_ORDER_H */
