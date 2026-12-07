/*
 * Copyright 2014 Jonathan Schleifer <js@webkeks.org>
 * Copyright 2014 Haiku, Inc. All rights reserved.
 *
 * Distributed under the terms of the MIT License.
 *
 * Authors:
 *		Jonathan Schleifer, js@webkeks.org
 *		John Scipione, jscipione@gmail.com
 */
#ifndef FSSH_CONVERT_UTF_H
#define FSSH_CONVERT_UTF_H

#include "fssh_api_wrapper.h"

#ifdef __cplusplus
extern "C"
{
#endif


fssh_ssize_t fssh_utf16le_to_utf8(const uint16_t* source, fssh_size_t sourceCodeUnitCount,
	char* target, fssh_size_t targetLength);

fssh_ssize_t fssh_utf16be_to_utf8(const uint16_t* source, fssh_size_t sourceCodeUnitCount,
	char* target, fssh_size_t targetLength);

fssh_ssize_t fssh_utf8_to_utf16le(const char* source, fssh_size_t* sourceLength, uint16_t* target,
	fssh_size_t targetUnits, uint16_t* surrogateOverflow, bool nullTerminate);

fssh_ssize_t fssh_utf8_to_utf16be(const char* source, fssh_size_t* sourceLength, uint16_t* target,
	fssh_size_t targetUnits, uint16_t* surrogateOverflow, bool nullTerminate);


#ifdef __cplusplus
};
#endif


#endif	// CONVERT_UTF_H
