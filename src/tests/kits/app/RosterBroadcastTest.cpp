/*
 * Copyright 2002-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include <stdlib.h>
#include <string>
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

#include "RosterTest.h"


static const char* testerSignature = "application/x-vnd.obos-roster-broadcast-test";
static const char* appType1 = "application/x-vnd.obos-roster-broadcast-app1";
static const char* appType2 = "application/x-vnd.obos-roster-broadcast-app2";
static const char* appType3 = "application/x-vnd.obos-roster-broadcast-app3";
static const char* appType4 = "application/x-vnd.obos-roster-broadcast-app4";

static const char* testDir = "/tmp/testdir";
static const char* appFile1 = "/tmp/testdir/app1";
static const char* appFile2 = "/tmp/testdir/app2";
static const char* appFile3 = "/tmp/testdir/app3";
static const char* appFile4 = "/tmp/testdir/app4";

static const char* appName = "RosterBroadcastTestApp1";


class SimpleAppLauncher : public LaunchCaller {
public:
	SimpleAppLauncher() : fRef() {}
	SimpleAppLauncher(const entry_ref &ref) : fRef(ref) {}
	virtual ~SimpleAppLauncher() {}
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		return be_roster->Launch(&fRef, (BMessage*)NULL, team);
	}
	virtual bool SupportsRefs() const { return true; }
	virtual const entry_ref *Ref() const { return &fRef; }

	virtual LaunchCaller *CloneInternal()
	{
		return new SimpleAppLauncher;
	}

protected:
	entry_ref fRef;
};


class RosterBroadcastTest : public RosterTest {
	CPPUNIT_TEST_SUITE(RosterBroadcastTest);
	CPPUNIT_TEST(NullMessage_Broadcast_BadValue);
	CPPUNIT_TEST(SeveralApps_Broadcast_Received);
	CPPUNIT_TEST(NullMessageWithReply_Broadcast_BadValue);
	CPPUNIT_TEST(SeveralAppsWithReply_Broadcast_Received);
	CPPUNIT_TEST(SeveralAppsInvalidReply_Broadcast_ToRoster);
	CPPUNIT_TEST_SUITE_END();

	BApplication *fApplication;

public:
	void setUp()
	{
		RosterLaunchApp *app = new RosterLaunchApp(testerSignature);
		fApplication = app;
		app->SetHandler(new RosterBroadcastHandler);
		system((std::string("mkdir ") + testDir).c_str());
	}

	void tearDown()
	{
		BMimeType(appType1).Delete();
		BMimeType(appType2).Delete();
		BMimeType(appType3).Delete();
		BMimeType(appType4).Delete();
		delete fApplication;
		fApplication = NULL;
		system((std::string("rm -rf ") + testDir).c_str());
	}

	void NullMessage_Broadcast_BadValue()
	{
	#ifndef TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, be_roster->Broadcast(NULL));
	#endif
	}
	/*
		status_t Broadcast(BMessage *message) const
		@case 2			valid message, several apps, one is B_ARGV_ONLY
		@results		Should return B_OK and send the message to all (including
						the B_ARGV_ONLY) apps. Replies go to be_app_messenger.
	*/
	void SeveralApps_Broadcast_Received()
	{
		LaunchContext context;
		BRoster roster;
		// launch app 1
		entry_ref ref1(_CreateApp(appName, appFile1, appType1));
		SimpleAppLauncher caller1(ref1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller1, appType1, &team1));
		// launch app 2
		entry_ref ref2(_CreateApp(appName, appFile2, appType2, false, true,
								  B_SINGLE_LAUNCH | B_ARGV_ONLY));
		SimpleAppLauncher caller2(ref2);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller2, appType2, &team2));
		// launch app 3
		entry_ref ref3(_CreateApp(appName, appFile3, appType3));
		SimpleAppLauncher caller3(ref3);
		team_id team3;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller3, appType3, &team3));
		// launch app 4
		entry_ref ref4(_CreateApp(appName, appFile4, appType4));
		SimpleAppLauncher caller4(ref4);
		team_id team4;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller4, appType4, &team4));
		// wait for the apps to run
		context.WaitForMessage(team1, MSG_READY_TO_RUN);
		context.WaitForMessage(team2, MSG_READY_TO_RUN);
		context.WaitForMessage(team3, MSG_READY_TO_RUN);
		context.WaitForMessage(team4, MSG_READY_TO_RUN);
		// broadcast a message
		BMessage message(MSG_1);
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.Broadcast(&message));
		// wait for the apps to report the receipt of the message
		context.WaitForMessage(team1, MSG_MESSAGE_RECEIVED);
		context.WaitForMessage(team2, MSG_MESSAGE_RECEIVED);
		context.WaitForMessage(team3, MSG_MESSAGE_RECEIVED);
		context.WaitForMessage(team4, MSG_MESSAGE_RECEIVED);
		// check the messages
		context.Terminate();
		// app 1
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller1, team1, cookie, &ref1, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller1, team1, cookie, &message));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_2));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_TERMINATED));
		// app 2
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller2, team2, cookie, &ref2, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller2, team2, cookie, &message));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_2));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_TERMINATED));
		// app 3
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller3, team3, cookie, &ref3, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller3, team3, cookie, &message));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_2));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_TERMINATED));
		// app 4
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller4, team4, cookie, &ref4, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller4, team4, cookie, &message));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_2));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_TERMINATED));
	}

	void NullMessageWithReply_Broadcast_BadValue()
	{
	#ifndef TEST_R5
		BMessenger replyTo(dynamic_cast<RosterLaunchApp*>(be_app)->Handler());
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, be_roster->Broadcast(NULL, replyTo));
	#endif
	}

	/*
		status_t Broadcast(BMessage *message, BMessenger replyTo) const
		@case 2			valid message, several apps, one is B_ARGV_ONLY
		@results		Should return B_OK and send the message to all (including
						the B_ARGV_ONLY) apps. Replies go to the specified
						messenger.
	*/
	void SeveralAppsWithReply_Broadcast_Received()
	{
		LaunchContext context;
		BRoster roster;
		// launch app 1
		entry_ref ref1(_CreateApp(appName, appFile1, appType1));
		SimpleAppLauncher caller1(ref1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller1, appType1, &team1));
		// launch app 2
		entry_ref ref2(_CreateApp(appName, appFile2, appType2, false, true,
								  B_SINGLE_LAUNCH | B_ARGV_ONLY));
		SimpleAppLauncher caller2(ref2);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller2, appType2, &team2));
		// launch app 3
		entry_ref ref3(_CreateApp(appName, appFile3, appType3));
		SimpleAppLauncher caller3(ref3);
		team_id team3;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller3, appType3, &team3));
		// launch app 4
		entry_ref ref4(_CreateApp(appName, appFile4, appType4));
		SimpleAppLauncher caller4(ref4);
		team_id team4;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller4, appType4, &team4));
		// wait for the apps to run
		context.WaitForMessage(team1, MSG_READY_TO_RUN);
		context.WaitForMessage(team2, MSG_READY_TO_RUN);
		context.WaitForMessage(team3, MSG_READY_TO_RUN);
		context.WaitForMessage(team4, MSG_READY_TO_RUN);
		// broadcast a message
		BMessage message(MSG_1);
		BMessenger replyTo(dynamic_cast<RosterLaunchApp*>(be_app)->Handler());
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.Broadcast(&message, replyTo));
		// wait for the apps to report the receipt of the message
		context.WaitForMessage(team1, MSG_MESSAGE_RECEIVED);
		context.WaitForMessage(team2, MSG_MESSAGE_RECEIVED);
		context.WaitForMessage(team3, MSG_MESSAGE_RECEIVED);
		context.WaitForMessage(team4, MSG_MESSAGE_RECEIVED);
		// check the messages
		context.Terminate();
		// app 1
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller1, team1, cookie, &ref1, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller1, team1, cookie, &message));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_REPLY));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_TERMINATED));
		// app 2
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller2, team2, cookie, &ref2, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller2, team2, cookie, &message));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_REPLY));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_TERMINATED));
		// app 3
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller3, team3, cookie, &ref3, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller3, team3, cookie, &message));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_REPLY));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_TERMINATED));
		// app 4
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller4, team4, cookie, &ref4, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller4, team4, cookie, &message));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_REPLY));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_TERMINATED));
	}
	/*
		status_t Broadcast(BMessage *message, BMessenger replyTo) const
		@case 3			valid message, several apps, one is B_ARGV_ONLY,
						invalid replyTo
		@results		Should return B_OK and send the message to all (including
						the B_ARGV_ONLY) apps. Replies go to the roster!
	*/
	void SeveralAppsInvalidReply_Broadcast_ToRoster()
	{
		LaunchContext context;
		BRoster roster;
		// launch app 1
		entry_ref ref1(_CreateApp(appName, appFile1, appType1));
		SimpleAppLauncher caller1(ref1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller1, appType1, &team1));
		// launch app 2
		entry_ref ref2(_CreateApp(appName, appFile2, appType2, false, true,
								  B_SINGLE_LAUNCH | B_ARGV_ONLY));
		SimpleAppLauncher caller2(ref2);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller2, appType2, &team2));
		// launch app 3
		entry_ref ref3(_CreateApp(appName, appFile3, appType3));
		SimpleAppLauncher caller3(ref3);
		team_id team3;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller3, appType3, &team3));
		// launch app 4
		entry_ref ref4(_CreateApp(appName, appFile4, appType4));
		SimpleAppLauncher caller4(ref4);
		team_id team4;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller4, appType4, &team4));
		// wait for the apps to run
		context.WaitForMessage(team1, MSG_READY_TO_RUN);
		context.WaitForMessage(team2, MSG_READY_TO_RUN);
		context.WaitForMessage(team3, MSG_READY_TO_RUN);
		context.WaitForMessage(team4, MSG_READY_TO_RUN);
		// broadcast a message
		BMessage message(MSG_1);
		BMessenger replyTo;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.Broadcast(&message, replyTo));
		// wait for the apps to report the receipt of the message
		context.WaitForMessage(team1, MSG_MESSAGE_RECEIVED);
		context.WaitForMessage(team2, MSG_MESSAGE_RECEIVED);
		context.WaitForMessage(team3, MSG_MESSAGE_RECEIVED);
		context.WaitForMessage(team4, MSG_MESSAGE_RECEIVED);
		// check the messages
		context.Terminate();
		// app 1
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller1, team1, cookie, &ref1, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller1, team1, cookie, &message));
		// CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_2));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie, MSG_TERMINATED));
		// app 2
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller2, team2, cookie, &ref2, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller2, team2, cookie, &message));
		// CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_2));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_TERMINATED));
		// app 3
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller3, team3, cookie, &ref3, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller3, team3, cookie, &message));
		// CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_2));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie, MSG_TERMINATED));
		// app 4
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller4, team4, cookie, &ref4, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessage(caller4, team4, cookie, &message));
		// CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_2));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie, MSG_TERMINATED));
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterBroadcastTest, getTestSuiteName());
