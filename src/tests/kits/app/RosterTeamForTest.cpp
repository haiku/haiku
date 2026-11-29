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


class RosterTeamForTest : public CppUnit::TestFixture {
	CPPUNIT_TEST_SUITE(RosterTeamForTest);
	CPPUNIT_TEST(Null_TeamForBySignature_ReturnsBadValue);
	CPPUNIT_TEST(NotRunning_TeamForBySignature_ReturnsError);
	CPPUNIT_TEST(RunningAndQuit_TeamForBySignature_ReturnsExpected);
	CPPUNIT_TEST(Null_TeamForByRef_ReturnsBadValue);
	CPPUNIT_TEST(NotRunning_TeamForByRef_ReturnsError);
	CPPUNIT_TEST(RunningAndQuit_TeamForByRef_ReturnsExpected);
	CPPUNIT_TEST_SUITE_END();

public:
	void Null_TeamForBySignature_ReturnsBadValue()
	{
	#ifndef TEST_R5
		BRoster roster;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.TeamFor((const char*)NULL));
	#endif
	}

	void NotRunning_TeamForBySignature_ReturnsError()
	{
		BRoster roster;
		CPPUNIT_ASSERT_EQUAL(B_ERROR, roster.TeamFor("application/x-vnd.obos-app-run-testapp1"));
	}

	/*
		team_id TeamFor(const char *signature) const
		@case 3			signature is not NULL and an (two) app(s) with this
						signature is (are) running; quit one; quit the second one
		@results		Should return the ID of one of the teams;
						the ID of the second team; B_ERROR.
	*/
	void RunningAndQuit_TeamForBySignature_ReturnsExpected()
	{
		// run the remote apps
		AppRunner runner1(true);
		AppRunner runner2(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner1.Run("AppRunTestApp1"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner2.Run("AppRunTestApp1"));
		// create the BRoster and perform the tests
		BRoster roster;
		team_id team = roster.TeamFor("application/x-vnd.obos-app-run-testapp1");
		CPPUNIT_ASSERT(team == runner1.Team() || team == runner2.Team());
		// quit app 1
		runner1.WaitFor(true);
		CPPUNIT_ASSERT(roster.TeamFor("application/x-vnd.obos-app-run-testapp1")
			== runner2.Team());
		// quit app 2
		runner2.WaitFor(true);
		CPPUNIT_ASSERT_EQUAL(B_ERROR, roster.TeamFor("application/x-vnd.obos-app-run-testapp1"));
	}

	void Null_TeamForByRef_ReturnsBadValue()
	{
	#ifndef TEST_R5
		BRoster roster;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.TeamFor((entry_ref*)NULL));
	#endif
	}

	void NotRunning_TeamForByRef_ReturnsError()
	{
		BRoster roster;
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, find_test_app("AppRunTestApp1", &ref));
		CPPUNIT_ASSERT_EQUAL(B_ERROR, roster.TeamFor(&ref));
	}
	/*
		team_id TeamFor(entry_ref *ref) const
		@case 3			ref is not NULL and an (two) app(s) with this ref is (are)
						running; quit one; quit the second one
		@results		Should return the ID of one of the teams;
						the ID of the second team; B_ERROR.
	*/
	void RunningAndQuit_TeamForByRef_ReturnsExpected()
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
		team_id team = roster.TeamFor(&ref);
		CPPUNIT_ASSERT(team == runner1.Team() || team == runner2.Team());
		// quit app 1
		runner1.WaitFor(true);
		CPPUNIT_ASSERT(roster.TeamFor(&ref) == runner2.Team());
		// quit app 2
		runner2.WaitFor(true);
		CPPUNIT_ASSERT_EQUAL(B_ERROR, roster.TeamFor(&ref));
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterTeamForTest, getTestSuiteName());
