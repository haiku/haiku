/*
 * Copyright 2007-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef _BYTE_ORDER_H
#define _BYTE_ORDER_H


#include <endian.h>
#include <SupportDefs.h>
#include <TypeConstants.h>
	/* for convenience */


/* swap directions */
typedef enum {
	B_SWAP_HOST_TO_LENDIAN,
	B_SWAP_HOST_TO_BENDIAN,
	B_SWAP_LENDIAN_TO_HOST,
	B_SWAP_BENDIAN_TO_HOST,
	B_SWAP_ALWAYS
} swap_action;


/* always swap macros */
#define B_SWAP_DOUBLE(arg)   __swap_double(arg)
#define B_SWAP_FLOAT(arg)    __swap_float(arg)

#if BYTE_ORDER == LITTLE_ENDIAN
#define B_HOST_IS_LENDIAN 1
#define B_HOST_IS_BENDIAN 0

#define B_SWAP_INT64(arg)		htobe64(arg)
#define B_SWAP_INT32(arg)		htobe32(arg)
#define B_SWAP_INT16(arg)		htobe16(arg)

#define B_HOST_TO_LENDIAN_DOUBLE(arg)	(double)(arg)
#define B_HOST_TO_LENDIAN_FLOAT(arg)	(float)(arg)
#define B_LENDIAN_TO_HOST_DOUBLE(arg)	(double)(arg)
#define B_LENDIAN_TO_HOST_FLOAT(arg)	(float)(arg)

#define B_HOST_TO_BENDIAN_DOUBLE(arg)	__swap_double(arg)
#define B_HOST_TO_BENDIAN_FLOAT(arg)	__swap_float(arg)
#define B_BENDIAN_TO_HOST_DOUBLE(arg)	__swap_double(arg)
#define B_BENDIAN_TO_HOST_FLOAT(arg)	__swap_float(arg)
#elif BYTE_ORDER == BIG_ENDIAN
#define B_HOST_IS_LENDIAN 0
#define B_HOST_IS_BENDIAN 1

#define B_SWAP_INT64(arg)		htole64(arg)
#define B_SWAP_INT32(arg)		htole32(arg)
#define B_SWAP_INT16(arg)		htole16(arg)

#define B_HOST_TO_LENDIAN_DOUBLE(arg)	__swap_double(arg)
#define B_HOST_TO_LENDIAN_FLOAT(arg)	__swap_float(arg)
#define B_LENDIAN_TO_HOST_DOUBLE(arg)	__swap_double(arg)
#define B_LENDIAN_TO_HOST_FLOAT(arg)	__swap_float(arg)

#define B_HOST_TO_BENDIAN_DOUBLE(arg)	(double)(arg)
#define B_HOST_TO_BENDIAN_FLOAT(arg)	(float)(arg)
#define B_BENDIAN_TO_HOST_DOUBLE(arg)	(double)(arg)
#define B_BENDIAN_TO_HOST_FLOAT(arg)	(float)(arg)
#endif

#define B_HOST_TO_LENDIAN_INT64(arg)	htole64(arg)
#define B_HOST_TO_LENDIAN_INT32(arg)	htole32(arg)
#define B_HOST_TO_LENDIAN_INT16(arg)	htole16(arg)

#define B_LENDIAN_TO_HOST_INT64(arg)	le64toh(arg)
#define B_LENDIAN_TO_HOST_INT32(arg)	le32toh(arg)
#define B_LENDIAN_TO_HOST_INT16(arg)	le16toh(arg)

#define B_HOST_TO_BENDIAN_INT64(arg)	htobe64(arg)
#define B_HOST_TO_BENDIAN_INT32(arg)	htobe32(arg)
#define B_HOST_TO_BENDIAN_INT16(arg)	htobe16(arg)

#define B_BENDIAN_TO_HOST_INT64(arg)	be64toh(arg)
#define B_BENDIAN_TO_HOST_INT32(arg)	be32toh(arg)
#define B_BENDIAN_TO_HOST_INT16(arg)	be16toh(arg)


#ifdef __cplusplus
extern "C" {
#endif	/* __cplusplus */


extern status_t swap_data(type_code type, void *data, size_t length,
	swap_action action);
extern bool is_type_swapped(type_code type);


/* Private implementations */
extern double __swap_double(double arg);
extern float  __swap_float(float arg);


#ifdef __cplusplus
}
#endif	/*  __cplusplus */

#endif	/* _BYTE_ORDER_H */
