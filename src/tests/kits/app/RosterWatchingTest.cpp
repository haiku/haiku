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
#include <NodeInfo.h>
#include <OS.h>
#include <Path.h>
#include <Roster.h>
#include <StorageDefs.h>
#include <String.h>

#include <TestSuiteAddon.h>
#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>

#include "RosterTest.h"


void
RosterLaunchApp::MessageReceived(BMessage* message)
{
	if (fLaunchContext)
		fLaunchContext->HandleMessage(message);
}


const char* LaunchContext::kStandardArgv[] = {"Some", "nice", "arguments"};
const int32 LaunchContext::kStandardArgc = sizeof(kStandardArgv) / sizeof(const char*);


static app_info
app_info_for_team(team_id team)
{
	app_info info;
	CPPUNIT_ASSERT_EQUAL(B_OK, be_roster->GetRunningAppInfo(team, &info));
	return info;
}

static void
check_watching_message(LaunchContext& context, team_id team, int32& cookie, const app_info& info,
	uint32 messageCode)
{
	// wait for and get the message
	CPPUNIT_ASSERT(
		context.WaitForMessage(team, MSG_MESSAGE_RECEIVED, false, B_INFINITE_TIMEOUT, cookie));
	BMessage* container = context.NextMessageFrom(team, cookie);
	CPPUNIT_ASSERT(container != NULL);
	CPPUNIT_ASSERT(container->what == MSG_MESSAGE_RECEIVED);
	BMessage message;
	CPPUNIT_ASSERT_EQUAL(B_OK, container->FindMessage("message", &message));
	// check the message
	CPPUNIT_ASSERT(message.what == messageCode);
	// team
	team_id foundTeam;
	CPPUNIT_ASSERT_EQUAL(B_OK, message.FindInt32("be:team", &foundTeam));
	CPPUNIT_ASSERT(foundTeam == info.team);
	// thread
	thread_id thread;
	CPPUNIT_ASSERT_EQUAL(B_OK, message.FindInt32("be:thread", &thread));
	CPPUNIT_ASSERT(thread == info.thread);
	// signature
	const char* signature = NULL;
	CPPUNIT_ASSERT_EQUAL(B_OK, message.FindString("be:signature", &signature));
	CPPUNIT_ASSERT(!strcmp(signature, info.signature));
	// ref
	entry_ref ref;
	CPPUNIT_ASSERT_EQUAL(B_OK, message.FindRef("be:ref", &ref));
	CPPUNIT_ASSERT(ref == info.ref);
	// flags
	uint32 flags;
	CPPUNIT_ASSERT_EQUAL(B_OK, message.FindInt32("be:flags", (int32*)&flags));
	CPPUNIT_ASSERT(flags == info.flags);
}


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


static const char* testerSignature = "application/x-vnd.obos-roster-watching-test";
static const char* appType1 = "application/x-vnd.obos-roster-watching-app1";
static const char* appType2 = "application/x-vnd.obos-roster-watching-app2";
static const char* appType3 = "application/x-vnd.obos-roster-watching-app3";
static const char* appType4 = "application/x-vnd.obos-roster-watching-app4";

static const char* testDir = "/tmp/testdir";
static const char* appFile1 = "/tmp/testdir/app1";
static const char* appFile2 = "/tmp/testdir/app2";
static const char* appFile3 = "/tmp/testdir/app3";
static const char* appFile4 = "/tmp/testdir/app4";

static const char* appName = "RosterWatchingTestApp1";


class RosterWatchingTest : public RosterTest {
	CPPUNIT_TEST_SUITE(RosterWatchingTest);
	CPPUNIT_TEST(InvalidTarget_StartAndStopWatching_ReturnsExpected);
	CPPUNIT_TEST(MultipleApps_StartWatching_ReceivesMessages);
	CPPUNIT_TEST(EventMaskChange_StartWatching_UpdatesNotifications);
	CPPUNIT_TEST_SUITE_END();

	RosterLaunchApp	*fApplication;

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
	//	BMimeType(appType5).Delete();
		delete fApplication;
		fApplication = NULL;
		system((std::string("rm -rf ") + testDir).c_str());
	}

	/*
		status_t StartWatching(BMessenger target, uint32 eventMask) const
		status_t StopWatching(BMessenger target) const
		@case 1			{Start,Stop}Watching() with invalid messenger or invalid
						flags; StopWatching() non-watching messenger =>
		@results		Should return B_OK; B_BAD_VALUE.
	*/
	void InvalidTarget_StartAndStopWatching_ReturnsExpected()
	{
		BRoster roster;
		BMessenger target;
		// not valid, not watching
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.StopWatching(target));
		// not valid
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StartWatching(target,
			B_REQUEST_LAUNCHED | B_REQUEST_QUIT | B_REQUEST_ACTIVATED));
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StopWatching(target));
		// invalid flags
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StartWatching(target, 0));
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StopWatching(target));
		// valid, but not watching
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.StopWatching(be_app_messenger));
	}


	/*
		status_t StartWatching(BMessenger target, uint32 eventMask) const
		status_t StopWatching(BMessenger target) const
		@case 2			several apps, several watchers, different eventMasks
		@results		Should return B_OK...
						Watching ends, when target has become invalid and the next watching
						message is tried to be sent.
	*/
	void MultipleApps_StartWatching_ReceivesMessages()
	{
		LaunchContext context;
		BRoster roster;
		// launch app 1
		entry_ref ref1(_CreateApp(appName, appFile1, appType1));
		SimpleAppLauncher caller1(ref1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller1, appType1, &team1));
		context.WaitForMessage(team1, MSG_READY_TO_RUN);
		BMessenger target1(NULL, team1);
		app_info appInfo1(app_info_for_team(team1));
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StartWatching(target1,
			B_REQUEST_LAUNCHED | B_REQUEST_QUIT | B_REQUEST_ACTIVATED));
		//   messages: app 1
		int32 cookie1 = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie1, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller1, team1, cookie1, &ref1, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie1, MSG_READY_TO_RUN));
		// launch app 2
		entry_ref ref2(_CreateApp(appName, appFile2, appType2, false, true,
								  B_SINGLE_LAUNCH | B_ARGV_ONLY));
		SimpleAppLauncher caller2(ref2);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller2, appType2, &team2));
		context.WaitForMessage(team2, MSG_READY_TO_RUN);
		BMessenger target2(context.AppMessengerFor(team2));
		CPPUNIT_ASSERT(target2.IsValid());
		app_info appInfo2(app_info_for_team(team2));
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StartWatching(target2, B_REQUEST_LAUNCHED));
		//   messages: app 2
		int32 cookie2 = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie2, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller2, team2, cookie2, &ref2, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie2, MSG_READY_TO_RUN));
		//   messages: app 1
		check_watching_message(context, team1, cookie1, appInfo2,
							   B_SOME_APP_LAUNCHED);
		// launch app 3
		entry_ref ref3(_CreateApp(appName, appFile3, appType3));
		SimpleAppLauncher caller3(ref3);
		team_id team3;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller3, appType3, &team3));
		context.WaitForMessage(team3, MSG_READY_TO_RUN);
		BMessenger target3(NULL, team3);
		app_info appInfo3(app_info_for_team(team3));
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StartWatching(target3, B_REQUEST_QUIT));
		//   messages: app 3
		int32 cookie3 = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie3, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller3, team3, cookie3, &ref3, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie3, MSG_READY_TO_RUN));
		//   messages: app 2
		check_watching_message(context, team2, cookie2, appInfo3,
							   B_SOME_APP_LAUNCHED);
		//   messages: app 1
		check_watching_message(context, team1, cookie1, appInfo3,
							   B_SOME_APP_LAUNCHED);
		// launch app 4
		entry_ref ref4(_CreateApp(appName, appFile4, appType4));
		SimpleAppLauncher caller4(ref4);
		team_id team4;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller4, appType4, &team4));
		context.WaitForMessage(team4, MSG_READY_TO_RUN);
		BMessenger target4(NULL, team4);
		app_info appInfo4(app_info_for_team(team4));
		//   messages: app 4
		int32 cookie4 = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie4, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller4, team4, cookie4, &ref4, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie4, MSG_READY_TO_RUN));
		//   messages: app 3
		//   none
		//   messages: app 2
		check_watching_message(context, team2, cookie2, appInfo4,
							   B_SOME_APP_LAUNCHED);
		//   messages: app 1
		check_watching_message(context, team1, cookie1, appInfo4,
							   B_SOME_APP_LAUNCHED);
		// terminate app 4
		context.TerminateApp(team4);
		//   messages: app 3
		check_watching_message(context, team3, cookie3, appInfo4,
							   B_SOME_APP_QUIT);
		//   messages: app 2
		//   none
		//   messages: app 1
		check_watching_message(context, team1, cookie1, appInfo4,
							   B_SOME_APP_QUIT);
		// stop watching app 1
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StopWatching(target1));
		// terminate app 2
		context.TerminateApp(team2);
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StopWatching(target2));
		//   messages: app 3
		check_watching_message(context, team3, cookie3, appInfo2,
							   B_SOME_APP_QUIT);
		//   messages: app 1
		//   none
		// terminate app 3
		context.TerminateApp(team3);
		// Haiku handles app termination a bit different. At the point, when the
		// application unregisters itself from the registrar, its port is still
		// valid.
	#ifdef TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.StopWatching(target3));
	#else
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StopWatching(target3));
	#endif
		//   messages: app 1
		//   none
		// remaining messages
		context.Terminate();
		// app 1
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie1, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie1, MSG_TERMINATED));
		// app 2
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie2, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie2, MSG_TERMINATED));
		// app 3
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie3, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie3, MSG_TERMINATED));
		// app 4
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie4, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller4, team4, cookie4, MSG_TERMINATED));
	}


	/*
		status_t StartWatching(BMessenger target, uint32 eventMask) const
		status_t StopWatching(BMessenger target) const
		@case 3			call StartWatching() twice, second time with different
						masks
		@results		Should return B_OK. The second call simply overrides the
						first one.
	*/
	void EventMaskChange_StartWatching_UpdatesNotifications()
	{
		LaunchContext context;
		BRoster roster;
		// launch app 1
		entry_ref ref1(_CreateApp(appName, appFile1, appType1));
		SimpleAppLauncher caller1(ref1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller1, appType1, &team1));
		context.WaitForMessage(team1, MSG_READY_TO_RUN);
		BMessenger target1(NULL, team1);
		app_info appInfo1(app_info_for_team(team1));
		CPPUNIT_ASSERT(roster.StartWatching(target1, B_REQUEST_LAUNCHED | B_REQUEST_QUIT
								 | B_REQUEST_ACTIVATED) == B_OK);
		//   messages: app 1
		int32 cookie1 = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie1, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller1, team1, cookie1, &ref1, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie1, MSG_READY_TO_RUN));
		// app 1: another StartWatching() with different event mask
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StartWatching(target1, B_REQUEST_QUIT));
		// launch app 2
		entry_ref ref2(_CreateApp(appName, appFile2, appType2, false, true,
								  B_SINGLE_LAUNCH | B_ARGV_ONLY));
		SimpleAppLauncher caller2(ref2);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller2, appType2, &team2));
		context.WaitForMessage(team2, MSG_READY_TO_RUN);
		BMessenger target2(context.AppMessengerFor(team2));
		CPPUNIT_ASSERT(target2.IsValid());
		app_info appInfo2(app_info_for_team(team2));
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StartWatching(target2, B_REQUEST_QUIT));
		//   messages: app 2
		int32 cookie2 = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie2, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller2, team2, cookie2, &ref2, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie2, MSG_READY_TO_RUN));
		//   messages: app 1
		// none
		// app 2: another StartWatching() with different event mask
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StartWatching(target2, B_REQUEST_LAUNCHED));
		// launch app 3
		entry_ref ref3(_CreateApp(appName, appFile3, appType3));
		SimpleAppLauncher caller3(ref3);
		team_id team3;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller3, appType3, &team3));
		context.WaitForMessage(team3, MSG_READY_TO_RUN);
		BMessenger target3(NULL, team3);
		app_info appInfo3(app_info_for_team(team3));
		//   messages: app 3
		int32 cookie3 = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie3, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller3, team3, cookie3, &ref3, false));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie3, MSG_READY_TO_RUN));
		//   messages: app 2
		check_watching_message(context, team2, cookie2, appInfo3,
							   B_SOME_APP_LAUNCHED);
		//   messages: app 1
		//   none
		// terminate app 3
		context.TerminateApp(team3);
		//   messages: app 3
		//   none
		//   messages: app 2
		//   none
		//   messages: app 1
		check_watching_message(context, team1, cookie1, appInfo3,
							   B_SOME_APP_QUIT);
		// terminate app 2
		context.TerminateApp(team2);
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.StopWatching(target2));
		//   messages: app 1
		check_watching_message(context, team1, cookie1, appInfo2,
							   B_SOME_APP_QUIT);
		// remaining messages
		context.Terminate();
		// app 1
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie1, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller1, team1, cookie1, MSG_TERMINATED));
		// app 2
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie2, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie2, MSG_TERMINATED));
		// app 3
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie3, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller3, team3, cookie3, MSG_TERMINATED));
		// TODO: app activation (B_REQUEST_ACTIVATED)
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterWatchingTest, getTestSuiteName());
