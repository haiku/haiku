/*
 * Copyright 2002-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include <Handler.h>
#include <Looper.h>
#include <Message.h>
#include <OS.h>
#include <Roster.h>
#include <String.h>

#include <TestSuiteAddon.h>
#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>

#include "AppRunner.h"


class RosterIsRunningTest : public CppUnit::TestFixture {
	CPPUNIT_TEST_SUITE(RosterIsRunningTest);
	CPPUNIT_TEST(Null_IsRunningBySignature_ReturnsFalse);
	CPPUNIT_TEST(NotRunning_IsRunningBySignature_ReturnsFalse);
	CPPUNIT_TEST(RunningAndQuit_IsRunningBySignature_ReturnsExpected);
	CPPUNIT_TEST(Null_IsRunningByRef_ReturnsFalse);
	CPPUNIT_TEST(NotRunning_IsRunningByRef_ReturnsFalse);
	CPPUNIT_TEST(RunningAndQuit_IsRunningByRef_ReturnsExpected);
	CPPUNIT_TEST_SUITE_END();

public:
	void Null_IsRunningBySignature_ReturnsFalse()
	{
	#ifndef TEST_R5
		BRoster roster;
		CPPUNIT_ASSERT(roster.IsRunning((const char*)NULL) == false);
	#endif
	}

	void NotRunning_IsRunningBySignature_ReturnsFalse()
	{
		BRoster roster;
		CPPUNIT_ASSERT(roster.IsRunning("application/x-vnd.obos-app-run-testapp1") == false);
	}

	void RunningAndQuit_IsRunningBySignature_ReturnsExpected()
	{
		// run the remote apps
		AppRunner runner1(true);
		AppRunner runner2(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner1.Run("AppRunTestApp1"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner2.Run("AppRunTestApp1"));
		// create the BRoster and perform the tests
		BRoster roster;
		CPPUNIT_ASSERT(roster.IsRunning("application/x-vnd.obos-app-run-testapp1") == true);
		// quit app 1
		runner1.WaitFor(true);
		CPPUNIT_ASSERT(roster.IsRunning("application/x-vnd.obos-app-run-testapp1") == true);
		// quit app 2
		runner2.WaitFor(true);
		CPPUNIT_ASSERT(roster.IsRunning("application/x-vnd.obos-app-run-testapp1") == false);
	}

	void Null_IsRunningByRef_ReturnsFalse()
	{
	#ifndef TEST_R5
		BRoster roster;
		CPPUNIT_ASSERT(roster.IsRunning((entry_ref*)NULL) == false);
	#endif
	}

	void NotRunning_IsRunningByRef_ReturnsFalse()
	{
		BRoster roster;
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, find_test_app("AppRunTestApp1", &ref));
		CPPUNIT_ASSERT(roster.IsRunning(&ref) == false);
	}

	void RunningAndQuit_IsRunningByRef_ReturnsExpected()
	{
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, find_test_app("AppRunTestApp1", &ref));
		// run the remote apps
		AppRunner runner1(true);
		AppRunner runner2(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner1.Run("AppRunTestApp1"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner2.Run("AppRunTestApp1"));
		// create the BRoster and perform the tests
		BRoster roster;
		CPPUNIT_ASSERT(roster.IsRunning(&ref) == true);
		// quit app 1
		runner1.WaitFor(true);
		CPPUNIT_ASSERT(roster.IsRunning(&ref) == true);
		// quit app 2
		runner2.WaitFor(true);
		CPPUNIT_ASSERT(roster.IsRunning(&ref) == false);
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterIsRunningTest, getTestSuiteName());
