/*
 * Copyright 2007-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef _FSSH_BYTEORDER_H
#define _FSSH_BYTEORDER_H

#include <endian.h>
	// platform endian.h


#include "fssh_defs.h"


// swap directions
typedef enum {
	FSSH_B_SWAP_HOST_TO_LENDIAN,
	FSSH_B_SWAP_HOST_TO_BENDIAN,
	FSSH_B_SWAP_LENDIAN_TO_HOST,
	FSSH_B_SWAP_BENDIAN_TO_HOST,
	FSSH_B_SWAP_ALWAYS
} fssh_swap_action;


/* always swap macros */
#define FSSH_B_SWAP_DOUBLE(arg)   __swap_double(arg)
#define FSSH_B_SWAP_FLOAT(arg)    __swap_float(arg)

#if BYTE_ORDER == LITTLE_ENDIAN
#define FSSH_B_HOST_IS_LENDIAN 1
#define FSSH_B_HOST_IS_BENDIAN 0

#define FSSH_B_SWAP_INT64(arg)		htobe64(arg)
#define FSSH_B_SWAP_INT32(arg)		htobe32(arg)
#define FSSH_B_SWAP_INT16(arg)		htobe16(arg)

#define FSSH_B_HOST_TO_LENDIAN_DOUBLE(arg)	(double)(arg)
#define FSSH_B_HOST_TO_LENDIAN_FLOAT(arg)	(float)(arg)
#define FSSH_B_LENDIAN_TO_HOST_DOUBLE(arg)	(double)(arg)
#define FSSH_B_LENDIAN_TO_HOST_FLOAT(arg)	(float)(arg)

#define FSSH_B_HOST_TO_BENDIAN_DOUBLE(arg)	__fssh_swap_double(arg)
#define FSSH_B_HOST_TO_BENDIAN_FLOAT(arg)	__fssh_swap_float(arg)
#define FSSH_B_BENDIAN_TO_HOST_DOUBLE(arg)	__fssh_swap_double(arg)
#define FSSH_B_BENDIAN_TO_HOST_FLOAT(arg)	__fssh_swap_float(arg)
#elif BYTE_ORDER == BIG_ENDIAN
#define FSSH_B_HOST_IS_LENDIAN 0
#define FSSH_B_HOST_IS_BENDIAN 1

#define FSSH_B_SWAP_INT64(arg)		htole64(arg)
#define FSSH_B_SWAP_INT32(arg)		htole32(arg)
#define FSSH_B_SWAP_INT16(arg)		htole16(arg)

#define FSSH_B_HOST_TO_LENDIAN_DOUBLE(arg)	__fssh_swap_double(arg)
#define FSSH_B_HOST_TO_LENDIAN_FLOAT(arg)	__fssh_swap_float(arg)
#define FSSH_B_LENDIAN_TO_HOST_DOUBLE(arg)	__fssh_swap_double(arg)
#define FSSH_B_LENDIAN_TO_HOST_FLOAT(arg)	__fssh_swap_float(arg)

#define FSSH_B_HOST_TO_BENDIAN_DOUBLE(arg)	(double)(arg)
#define FSSH_B_HOST_TO_BENDIAN_FLOAT(arg)	(float)(arg)
#define FSSH_B_BENDIAN_TO_HOST_DOUBLE(arg)	(double)(arg)
#define FSSH_B_BENDIAN_TO_HOST_FLOAT(arg)	(float)(arg)
#endif

#define FSSH_B_HOST_TO_LENDIAN_INT64(arg)	htole64(arg)
#define FSSH_B_HOST_TO_LENDIAN_INT32(arg)	htole32(arg)
#define FSSH_B_HOST_TO_LENDIAN_INT16(arg)	htole16(arg)

#define FSSH_B_LENDIAN_TO_HOST_INT64(arg)	le64toh(arg)
#define FSSH_B_LENDIAN_TO_HOST_INT32(arg)	le32toh(arg)
#define FSSH_B_LENDIAN_TO_HOST_INT16(arg)	le16toh(arg)

#define FSSH_B_HOST_TO_BENDIAN_INT64(arg)	htobe64(arg)
#define FSSH_B_HOST_TO_BENDIAN_INT32(arg)	htobe32(arg)
#define FSSH_B_HOST_TO_BENDIAN_INT16(arg)	htobe16(arg)

#define FSSH_B_BENDIAN_TO_HOST_INT64(arg)	be64toh(arg)
#define FSSH_B_BENDIAN_TO_HOST_INT32(arg)	be32toh(arg)
#define FSSH_B_BENDIAN_TO_HOST_INT16(arg)	be16toh(arg)


#ifdef __cplusplus
extern "C" {
#endif 

extern fssh_status_t fssh_swap_data(fssh_type_code type, void *data,
	fssh_size_t length, fssh_swap_action action);
extern bool fssh_is_type_swapped(fssh_type_code type);


// Private implementations
extern double __fssh_swap_double(double arg);
extern float  __fssh_swap_float(float arg);


#ifdef __cplusplus
}
#endif

#endif	// _FSSH_BYTEORDER_H
