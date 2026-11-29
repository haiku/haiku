/*
 * Copyright 2002-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */



#include <stdlib.h>
#include <utime.h>

#include <AppFileInfo.h>
#include <Application.h>
#include <File.h>
#include <FindDirectory.h>
#include <Handler.h>
#include <Looper.h>
#include <Message.h>
#include <MessageQueue.h>
#include <OS.h>
#include <Path.h>
#include <Roster.h>
#include <String.h>

#include <TestSuiteAddon.h>
#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>

#include "RosterLaunchTest.h"
#include "RosterTest.h"


static const char* appName = "RosterLaunchTestApp1";


class LaunchTypeCaller1 : public LaunchCaller {
public:
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BMessage *message = (messages ? (BMessage*)messages->ItemAt(0L)
									  : NULL);
		BRoster roster;
		return roster.Launch(type, message, team);
	}

	virtual LaunchCaller *CloneInternal()
	{
		return new LaunchTypeCaller1;
	}
};


class RosterLaunchWithMessageTest : public RosterCommonLaunchTest<LaunchTypeCaller1> {
	CPPUNIT_TEST_SUB_SUITE(RosterLaunchWithMessageTest, RosterCommonLaunchTest<LaunchTypeCaller1>);
	CPPUNIT_TEST(NullMimeType_ReturnsBadValue);
	CPPUNIT_TEST(InvalidMimeType_ReturnsBadValue);
	CPPUNIT_TEST(NullInitialMessage_InstallsAndLaunchesApp);
	CPPUNIT_TEST_SUITE_END();

public:
	/*
		status_t Launch(const char *mimeType, BMessage *initialMsgs,
						team_id *appTeam) const
		@case 1			mimeType is NULL
		@results		Should return B_BAD_VALUE.
	*/
	void NullMimeType_ReturnsBadValue()
	{
		BRoster roster;
		BMessage message;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.Launch((const char*)NULL, &message, NULL));
	}

	/*
		status_t Launch(const char *mimeType, BMessage *initialMsgs,
						team_id *appTeam) const
		@case 2			mimeType is invalid
		@results		Should return B_BAD_VALUE.
	*/
	void InvalidMimeType_ReturnsBadValue()
	{
		BRoster roster;
		BMessage message;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.Launch("invalid/mine/type", &message, NULL));
	}

	/*
		status_t Launch(const char *mimeType, BMessage *initialMsgs,
						team_id *appTeam) const
		@case 4			installed type mimeType, preferred app, app type not
						installed, app has signature, NULL initialMsg
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void NullInitialMessage_InstallsAndLaunchesApp()
	{
		LaunchTypeCaller1 caller;
		LaunchContext context;
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, NULL, LaunchContext::kStandardArgc,
			LaunchContext::kStandardArgv, &team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}
};

class LaunchTypeCaller2 : public LaunchCaller {
public:
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		return roster.Launch(type, messages, team);
	}
	virtual int32 SupportsMessages() const { return 1000; }

	virtual LaunchCaller *CloneInternal()
	{
		return new LaunchTypeCaller2;
	}
};

class RosterLaunchWithMessageListTest : public RosterCommonLaunchTest<LaunchTypeCaller2> {
	CPPUNIT_TEST_SUB_SUITE(RosterLaunchWithMessageListTest, RosterCommonLaunchTest<LaunchTypeCaller2>);
	CPPUNIT_TEST(NullMimeType_ReturnsBadValue);
	CPPUNIT_TEST(InvalidMimeType_ReturnsBadValue);
	CPPUNIT_TEST(NullMessageList_LaunchesApp);
	CPPUNIT_TEST(EmptyMessageList_LaunchesApp);
	CPPUNIT_TEST_SUITE_END();

public:
	/*
		status_t Launch(const char *mimeType, BList *messageList,
						team_id *appTeam) const
		@case 1			mimeType is NULL
		@results		Should return B_BAD_VALUE.
	*/
	void NullMimeType_ReturnsBadValue()
	{
		BRoster roster;
		BList list;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.Launch((const char*)NULL, &list, NULL));
	}

	/*
		status_t Launch(const char *mimeType, BList *messageList,
						team_id *appTeam) const
		@case 2			mimeType is invalid
		@results		Should return B_BAD_VALUE.
	*/
	void InvalidMimeType_ReturnsBadValue()
	{
		BRoster roster;
		BList list;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.Launch("invalid/mine/type", &list, NULL));
	}

	/*
		status_t Launch(const char *mimeType, BList *messageList,
						team_id *appTeam) const
		@case 4			installed type mimeType, preferred app, app type not
						installed, app has signature, NULL messageList
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void NullMessageList_LaunchesApp()
	{
		LaunchTypeCaller2 caller;
		LaunchContext context;
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, NULL, LaunchContext::kStandardArgc,
					LaunchContext::kStandardArgv, &team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const char *mimeType, BList *messageList,
						team_id *appTeam) const
		@case 5			installed type mimeType, preferred app, app type not
						installed, app has signature, empty messageList
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void EmptyMessageList_LaunchesApp()
	{
		LaunchTypeCaller2 caller;
		LaunchContext context;
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		team_id team;
		BList list;
		CPPUNIT_ASSERT(context(caller, fileType1, &list, LaunchContext::kStandardArgc,
					LaunchContext::kStandardArgv, &team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}
};

class LaunchTypeCaller3 : public LaunchCaller {
public:
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		return roster.Launch(type, argc, const_cast<char**>(argv), team);
	}
	virtual int32 SupportsMessages() const { return 0; }

	virtual LaunchCaller *CloneInternal()
	{
		return new LaunchTypeCaller3;
	}
};


class RosterLaunchWithArgvTest : public RosterCommonLaunchTest<LaunchTypeCaller3> {
	CPPUNIT_TEST_SUB_SUITE(RosterLaunchWithArgvTest, RosterCommonLaunchTest<LaunchTypeCaller3>);
	CPPUNIT_TEST(NullArguments_LaunchesApp);
	CPPUNIT_TEST(InvalidMimeType_ReturnsBadValue);
	CPPUNIT_TEST(NullMimeTypeOrArguments_ReturnsBadValue);
	CPPUNIT_TEST_SUITE_END();

public:
	/*
		status_t Launch(const char *mimeType, int argc, char **args,
						team_id *appTeam) const
		@case 4			installed type mimeType, preferred app, app type not
						installed, app has signature, NULL args, argc is 0
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void NullArguments_LaunchesApp()
	{
		LaunchTypeCaller3 caller;
		LaunchContext context;
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller, fileType1, NULL, 0, (const char**)NULL, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref, 0, NULL));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}


	/*
		status_t Launch(const char *mimeType, int argc, char **args,
						team_id *appTeam) const
		@case 2			mimeType is invalid
		@results		Should return B_BAD_VALUE.
	*/
	void InvalidMimeType_ReturnsBadValue()
	{
		BRoster roster;
		BList list;
		const char *argv[] = { "Hey!" };
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.Launch("invalid/mine/type", 1, argv, NULL));
	}

	/*
		status_t Launch(const char *mimeType, int argc, char **args,
						team_id *appTeam) const
		@case 1			mimeType is NULL or argc > 0 and args is NULL
		@results		Should return B_BAD_VALUE.
		@todo			test valid mimeTpye with argc != 0 and argv == NULL
	*/
	void NullMimeTypeOrArguments_ReturnsBadValue()
	{
		BRoster roster;
		const char *argv[] = { "Hey!" };
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.Launch((const char*)NULL, 1, argv, NULL));
		CPPUNIT_ASSERT(roster.Launch((const char*)NULL, 1, (char**)NULL, NULL)
			== B_BAD_VALUE);
	}
};

CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchWithMessageTest, getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchWithMessageListTest, getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchWithArgvTest, getTestSuiteName());
