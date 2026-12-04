/*
 * Copyright 2026, Haiku, Inc.
 * Distributed under the terms of the MIT License.
 */

#ifndef _CPPUNIT_TEST_ASSERT_H_
#define _CPPUNIT_TEST_ASSERT_H_

#include <cppunit/TestAssert.h>

#include <SupportDefs.h>

#include <string>

std::string DecodeResult(status_t result);

namespace CppUnit {

template<>
struct assertion_traits<status_t> {
	static bool equal( const status_t& x, const status_t& y )
	{
		return x == y;
	}

	static std::string toString( const status_t& x )
	{
		return DecodeResult(x);
	}
};

}

#endif