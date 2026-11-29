/*
 * Copyright 2002-2024, Haiku.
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


class RosterGetAppInfoTest : public CppUnit::TestFixture {
	CPPUNIT_TEST_SUITE(RosterGetAppInfoTest);
	CPPUNIT_TEST(NullArgs_GetAppInfoBySignature_ReturnsBadValue);
	CPPUNIT_TEST(NotRunning_GetAppInfoBySignature_ReturnsError);
	CPPUNIT_TEST(RunningAndQuit_GetAppInfoBySignature_ReturnsExpected);
	CPPUNIT_TEST(NullArgs_GetAppInfoByRef_ReturnsBadValue);
	CPPUNIT_TEST(NotRunning_GetAppInfoByRef_ReturnsError);
	CPPUNIT_TEST(RunningAndQuit_GetAppInfoByRef_ReturnsExpected);
	CPPUNIT_TEST(NullArgs_GetRunningAppInfoByTeam_ReturnsBadValue);
	CPPUNIT_TEST(NotRunning_GetRunningAppInfoByTeam_ReturnsBadTeamId);
	CPPUNIT_TEST(Running_GetRunningAppInfoByTeam_ReturnsOk);
	CPPUNIT_TEST_SUITE_END();

	bool _CheckAppInfo(app_info &info, AppRunner &runner, const char *signature,
				uint32 flags)
	{
		team_id team = runner.Team();
		// get the thread
		thread_id thread = -1;
		int32 cookie = 0;
		thread_info threadInfo;
		while (get_next_thread_info(team, &cookie, &threadInfo) == B_OK) {
			if (thread < 0 || threadInfo.thread < thread)
				thread = threadInfo.thread;
		}
		// get port and ref
		port_id port = runner.AppLooperPort();
		entry_ref ref;
		runner.GetRef(&ref);
		// compare
		return (info.thread == thread && info.team == team && info.port == port
				&& info.flags == flags && info.ref == ref
				&& !strncmp(info.signature, signature, B_MIME_TYPE_LENGTH));
	}

public:
	void NullArgs_GetAppInfoBySignature_ReturnsBadValue()
	{
		BRoster roster;
		app_info info;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.GetAppInfo((const char*)NULL, NULL));
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.GetAppInfo((const char*)NULL, &info));
	#ifndef TEST_R5
		CPPUNIT_ASSERT(roster.GetAppInfo("application/x-vnd.obos-app-run-testapp1",
							  NULL) == B_BAD_VALUE);
	#endif
	}

	void NotRunning_GetAppInfoBySignature_ReturnsError()
	{
		BRoster roster;
		app_info info;
		CPPUNIT_ASSERT_EQUAL(B_ERROR, roster.GetAppInfo("application/x-vnd.obos-app-run-testapp1", &info));
	}
	/*
		status_t GetAppInfo(const char *signature, app_info *info) const
		@case 3			signature/info are not NULL and an (two) app(s) with this
						signature is (are) running; quit one; quit the second one
		@results		Should
						- fill the app info with the data of one of the apps and
						return B_OK;
						- fill the app info with the data of the second apps and
						return B_OK;
						- return B_ERROR.
	*/
	void RunningAndQuit_GetAppInfoBySignature_ReturnsExpected()
	{
		const char *signature = "application/x-vnd.obos-app-run-testapp1";
		uint32 flags = B_MULTIPLE_LAUNCH | B_ARGV_ONLY;
		// run the remote apps
		AppRunner runner1(true);
		AppRunner runner2(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner1.Run("AppRunTestApp1"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner2.Run("AppRunTestApp1"));
		// create the BRoster and perform the tests
		BRoster roster;
		app_info info1;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetAppInfo(signature, &info1));
		CPPUNIT_ASSERT(_CheckAppInfo(info1, runner1, signature, flags)
			|| _CheckAppInfo(info1, runner2, signature, flags));
		// quit app 1
		runner1.WaitFor(true);
		app_info info2;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetAppInfo(signature, &info2));
		CPPUNIT_ASSERT(_CheckAppInfo(info2, runner2, signature, flags));
		// quit app 2
		runner2.WaitFor(true);
		CPPUNIT_ASSERT_EQUAL(B_ERROR, roster.GetAppInfo(signature, &info1));
	}

	void NullArgs_GetAppInfoByRef_ReturnsBadValue()
	{
		BRoster roster;
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, find_test_app("AppRunTestApp1", &ref));
		app_info info;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.GetAppInfo((entry_ref*)NULL, NULL));
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.GetAppInfo((entry_ref*)NULL, &info));
	#ifndef TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.GetAppInfo(&ref, NULL));
	#endif
	}

	void NotRunning_GetAppInfoByRef_ReturnsError()
	{
		BRoster roster;
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, find_test_app("AppRunTestApp1", &ref));
		app_info info;
		CPPUNIT_ASSERT_EQUAL(B_ERROR, roster.GetAppInfo(&ref, &info));
	}

	/*
		status_t GetAppInfo(entry_ref *ref, app_info *info) const
		@case 3			ref/info are not NULL and an (two) app(s) with this ref
						is (are) running; quit one; quit the second one
		@results		Should
						- fill the app info with the data of one of the apps and
						return B_OK;
						- fill the app info with the data of the second apps and
						return B_OK;
						- return B_ERROR.
	*/
	void RunningAndQuit_GetAppInfoByRef_ReturnsExpected()
	{
		const char *signature = "application/x-vnd.obos-app-run-testapp1";
		uint32 flags = B_MULTIPLE_LAUNCH | B_ARGV_ONLY;
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, find_test_app("AppRunTestApp1", &ref));
		// run the remote apps
		AppRunner runner1(true);
		AppRunner runner2(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner1.Run("AppRunTestApp1"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner2.Run("AppRunTestApp1"));
		// create the BRoster and perform the tests
		BRoster roster;
		app_info info1;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetAppInfo(&ref, &info1));
		CPPUNIT_ASSERT(_CheckAppInfo(info1, runner1, signature, flags)
			|| _CheckAppInfo(info1, runner2, signature, flags));
		// quit app 1
		runner1.WaitFor(true);
		app_info info2;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetAppInfo(&ref, &info2));
		CPPUNIT_ASSERT(_CheckAppInfo(info2, runner2, signature, flags));
		// quit app 2
		runner2.WaitFor(true);
		CPPUNIT_ASSERT_EQUAL(B_ERROR, roster.GetAppInfo(&ref, &info1));
	}

	void NullArgs_GetRunningAppInfoByTeam_ReturnsBadValue()
	{
	#ifndef TEST_R5
		BRoster roster;
		// invalid team ID
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.GetRunningAppInfo(-1, NULL));
		// valid team ID
		AppRunner runner(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner.Run("AppRunTestApp1"));
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.GetRunningAppInfo(runner.Team(), NULL));
		runner.WaitFor(true);
	#endif
	}

	void NotRunning_GetRunningAppInfoByTeam_ReturnsBadTeamId()
	{
		BRoster roster;
		// invalid team ID
		app_info info;
	#ifdef TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_ERROR, roster.GetRunningAppInfo(-1, &info));
	#else
		CPPUNIT_ASSERT_EQUAL(B_BAD_TEAM_ID, roster.GetRunningAppInfo(-1, &info));
	#endif
		CPPUNIT_ASSERT_EQUAL(B_BAD_TEAM_ID, roster.GetRunningAppInfo(-2, &info));
		// originally valid team ID -- app terminates before call
		AppRunner runner(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner.Run("AppRunTestApp1"));
		team_id team = runner.Team();
		runner.WaitFor(true);
		CPPUNIT_ASSERT_EQUAL(B_BAD_TEAM_ID, roster.GetRunningAppInfo(team, &info));
	}

	void Running_GetRunningAppInfoByTeam_ReturnsOk()
	{
		const char *signature = "application/x-vnd.obos-app-run-testapp1";
		uint32 flags = B_MULTIPLE_LAUNCH | B_ARGV_ONLY;
		// run the app
		AppRunner runner(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner.Run("AppRunTestApp1"));
		// get and check the info
		BRoster roster;
		app_info info;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetRunningAppInfo(runner.Team(), &info));
		CPPUNIT_ASSERT(_CheckAppInfo(info, runner, signature, flags));
		// quit the app
		runner.WaitFor(true);
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterGetAppInfoTest, getTestSuiteName());
