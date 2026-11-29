/*
 * Copyright 2002-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */

 
#ifndef _APP_ROSTERLAUNCHTEST_H_
#define _APP_ROSTERLAUNCHTEST_H_


#include <stdlib.h>
#include <utime.h>
#include <Message.h>
#include <OS.h>
#include <AppFileInfo.h>
#include <Application.h>
#include <File.h>
#include <FindDirectory.h>
#include <Handler.h>
#include <Looper.h>
#include <MessageQueue.h>
#include <Path.h>
#include <Roster.h>
#include <String.h>

#include "RosterTest.h"

#include <TestSuiteAddon.h>
#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>



static const char *testerSignature
	= "application/x-vnd.obos-roster-launch-test";
static const char *uninstalledType
	= "application/x-vnd.obos-roster-launch-uninstalled";
static const char *appType1	= "application/x-vnd.obos-roster-launch-app1";
static const char *appType2	= "application/x-vnd.obos-roster-launch-app2";
static const char *fileType1 = "application/x-vnd.obos-roster-launch-file1";
static const char *fileType2 = "application/x-vnd.obos-roster-launch-file2";
static const char *textTestType = "text/x-vnd.obos-roster-launch";

static const char *testDir		= "/tmp/testdir";
static const char *appFile1		= "/tmp/testdir/app1";
static const char *appFile2		= "/tmp/testdir/app2";
static const char *testFile1	= "/tmp/testdir/testFile1";
static const char *testLink1	= "/tmp/testdir/testLink1";
static const char *trashAppName	= "roster-launch-app";


template<typename Caller>
class RosterCommonLaunchTest : public RosterTest {
	CPPUNIT_TEST_SUITE(RosterCommonLaunchTest);
	CPPUNIT_TEST(UninstalledType_ReturnsAppNotFound);
	CPPUNIT_TEST(TypeWithoutPreferredApp_ReturnsNoPreferredApp);
	CPPUNIT_TEST(MissingPreferredApp_ReturnsAppNotFound);
	CPPUNIT_TEST(UninstalledAppType_InstallsAndLaunchesApp);
	CPPUNIT_TEST(InstalledAppType_SetsHintAndLaunchesApp);
	CPPUNIT_TEST(AppWithoutExecutePermission_LaunchesApp);
	CPPUNIT_TEST(NewestMatchingApp_SelectsApp);
	CPPUNIT_TEST(VersionedApp_SelectsApp);
	CPPUNIT_TEST(HigherVersionApp_SelectsApp);
	CPPUNIT_TEST(IncorrectAppHint_CorrectsHintAndLaunchesApp);
	CPPUNIT_TEST(StaleAppHint_UpdatesHintAndLaunchesApp);
	CPPUNIT_TEST(UninstalledAppSignature_InstallsAndLaunchesApp);
	CPPUNIT_TEST(SupertypePreferredApp_LaunchesApp);
	CPPUNIT_TEST(AppInTrash_ReturnsAppInTrash);
	CPPUNIT_TEST(NullTeamOutput_LaunchesApp);
	CPPUNIT_TEST(MultipleLaunchArgvOnly_StartsBothInstances);
	CPPUNIT_TEST(MultipleLaunch_StartsBothInstances);
	CPPUNIT_TEST(SingleLaunchArgvOnly_RejectsSecondLaunch);
	CPPUNIT_TEST(SingleLaunch_SendsArgumentsToRunningApp);
	CPPUNIT_TEST(NewerMatchingApp_StartsBothInstances);
	CPPUNIT_TEST(NewerMatchingApp_SendsArgumentsToBothInstances);
	CPPUNIT_TEST(ExclusiveLaunchArgvOnly_RejectsSecondLaunch);
	CPPUNIT_TEST(ExclusiveLaunch_SendsArgumentsToRunningApp);
	CPPUNIT_TEST(ExclusiveLaunchArgvOnlyReplacement_RejectsSecondLaunch);
	CPPUNIT_TEST(ExclusiveLaunchReplacement_SendsArgumentsToRunningApp);
	CPPUNIT_TEST(ExclusiveLaunchToArgvOnly_RejectsSecondLaunch);
	CPPUNIT_TEST(ArgvOnlyExclusiveLaunchToExclusive_RejectsSecondLaunch);
	CPPUNIT_TEST(MissingAppWithStaleHint_ReturnsAppNotFoundAndClearsHint);
	CPPUNIT_TEST(CyclicAppHint_ReturnsPlatformSpecificResult);
	CPPUNIT_TEST(AppConstructorSignature_UsesConstructorSignature);
	CPPUNIT_TEST_SUITE_END();

protected:
	RosterLaunchApp	*fApplication;
	Caller	fCaller;

public:
	void setUp()
	{
		fApplication = new RosterLaunchApp(testerSignature);
		system((std::string("mkdir ") + testDir).c_str());
	}

	void tearDown()
	{
		BMimeType(uninstalledType).Delete();
		BMimeType(appType1).Delete();
		BMimeType(appType2).Delete();
		BMimeType(fileType1).Delete();
		BMimeType(fileType2).Delete();
		BMimeType(textTestType).Delete();
		delete fApplication;
		system((std::string("rm -rf ") + testDir).c_str());
		system((std::string("rm -f ") + _GetTrashAppFile(trashAppName)).c_str());
	}

	/*
		@case 1			uninstalled type mimeType
		@results		Should return B_LAUNCH_FAILED_APP_NOT_FOUND.
	*/
	void UninstalledType_ReturnsAppNotFound()
	{
		LaunchContext context;
		BRoster roster;
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_NOT_FOUND, context(fCaller, uninstalledType, &team));
	}

	/*
		@case 2			installed type mimeType, no preferred app
		@results		Should return B_LAUNCH_FAILED_NO_PREFERRED_APP.
	*/
	void TypeWithoutPreferredApp_ReturnsNoPreferredApp()
	{
		LaunchContext context;
		BRoster roster;
		_InstallType(fileType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_NO_PREFERRED_APP, context(fCaller, fileType1, &team));
	}

	/*
		@case 3			installed type mimeType, preferred app, app type not
						installed, app has no signature
		@results		Should return B_LAUNCH_FAILED_APP_NOT_FOUND.
	*/
	void MissingPreferredApp_ReturnsAppNotFound()
	{
		LaunchContext context;
		BRoster roster;
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_NOT_FOUND, context(fCaller, fileType1, &team));
	}

	/*
		@case 4			installed type mimeType, preferred app, app type not
						installed, app has signature
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void UninstalledAppType_InstallsAndLaunchesApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 5			installed type mimeType, preferred app, app type installed,
						app has signature
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should set the app
						hint on the app type.
	*/
	void InstalledAppType_SetsHintAndLaunchesApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, true);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 6			installed type mimeType, preferred app, app type installed,
						app has signature, app has no execute permission
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should set the app
						hint on the app type.
	*/
	void AppWithoutExecutePermission_LaunchesApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, true, false);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 7			installed type mimeType, preferred app, app type installed,
						two apps have the signature
		@results		Should return B_OK and set team to the ID of the team
						running the application executable with the most recent
						modification time. Should set the app hint on the app type.
	*/
	void NewestMatchingApp_SelectsApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1);
		_CreateApp("RosterLaunchTestApp1", appFile2, appType1, true);
		_SetFileTime(appFile2, time(NULL) + 1);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile2) == ref);
		_CheckAppType(appType1, appFile2);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 8			installed type mimeType, preferred app, app type installed,
						two apps have the signature, one has a version info, the
						other one is newer
		@results		Should return B_OK and set team to the ID of the team
						running the application executable with version info.
						Should set the app hint on the app type.
	*/
	void VersionedApp_SelectsApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1);
		_SetVersion(appFile1, 1);
		_CreateApp("RosterLaunchTestApp1", appFile2, appType1, true);
		_SetFileTime(appFile2, time(NULL) + 1);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 9			installed type mimeType, preferred app, app type installed,
						two apps have the signature, both apps have a version info
		@results		Should return B_OK and set team to the ID of the team
						running the application executable with the greater
						version. Should set the app hint on the app type.
	*/
	void HigherVersionApp_SelectsApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1);
		_SetVersion(appFile1, 2);
		_CreateApp("RosterLaunchTestApp1", appFile2, appType1, true);
		_SetVersion(appFile1, 1);
		_SetFileTime(appFile2, time(NULL) + 1);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 10		installed type mimeType, preferred app, app type installed,
						preferred app type has an app hint that points to an app
						with a different signature
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should remove the
						incorrect app hint on the app type. (Haiku: Should set the
						correct app hint. Don't even return the wrong app?)
	*/
	void IncorrectAppHint_CorrectsHintAndLaunchesApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType2);
		_SetTypeAppHint(appType1, appFile1);
		entry_ref appHint;
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).GetAppHint(&appHint));
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(appType1).GetAppHint(&appHint));
	// Haiku: We set the app hint for app type 2. There's no reason not to do it.
	#ifdef TEST_R5
		CPPUNIT_ASSERT(BMimeType(appType2).IsInstalled() == false);
	#else
		_CheckAppType(appType2, appFile1);
	#endif
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 11		installed type mimeType, preferred app, app type installed,
						preferred app type has an app hint pointing to void,
						a differently named app with this signature exists
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should update the
						app hint on the app type.
	*/
	void StaleAppHint_UpdatesHintAndLaunchesApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1);
		_SetTypeAppHint(appType1, appFile2);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 12		mimeType is app signature, not installed
		@results		Should return B_OK and set team to the ID of the team
						running the application executable. Should set the app
						hint on the app type.
	*/
	void UninstalledAppSignature_InstallsAndLaunchesApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, appType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 13		mimeType is installed, but has no preferred application,
						super type has preferred application
		@results		Should return B_OK and set team to the ID of the team
						running the application executable associated with the
						preferred app of the supertype. Should set the app hint
						on the app type.
	*/
	void SupertypePreferredApp_LaunchesApp()
	{
		LaunchContext context;
		BRoster roster;
		// make sure, the original preferred app for the "text" supertype is
		// re-installed
		struct TextTypeSaver {
			TextTypeSaver()
			{
				BMimeType textType("text");
				hasPreferredApp
					= (textType.GetPreferredApp(preferredApp) == B_OK);
			}

			~TextTypeSaver()
			{
				BMimeType textType("text");
				textType.SetPreferredApp(hasPreferredApp ? preferredApp : NULL);
			}

			bool	hasPreferredApp;
			char	preferredApp[B_MIME_TYPE_LENGTH];
		} _saver;

		_CreateApp("RosterLaunchTestApp1", appFile1, appType1);
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType("text").SetPreferredApp(appType1));
		_InstallType(textTestType);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, textTestType, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 14		installed type mimeType, preferred app, app type not
						installed, app has signature, app is trash
		@results		Should return B_LAUNCH_FAILED_APP_IN_TRASH.
	*/
	void AppInTrash_ReturnsAppInTrash()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", _GetTrashAppFile(trashAppName), appType1);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_IN_TRASH, context(fCaller, fileType1, &team));
	}

	/*
		@case 15		installed type mimeType, preferred app, app type not
						installed, app has signature, team is NULL
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void NullTeamOutput_LaunchesApp()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1);
		_InstallType(fileType1, appType1);
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, NULL));
		context.WaitForMessage(uint32(MSG_STARTED), true);
		team_id team = context.TeamAt(0);
		CPPUNIT_ASSERT(team >= 0);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}

	/*
		@case 16		launch the app two times: B_MULTIPLE_LAUNCH | B_ARGV_ONLY
		@results		first app:	ArgvReceived(), ReadyToRun(), QuitRequested()
						second app:	ArgvReceived(), ReadyToRun(), QuitRequested()
	*/
	void MultipleLaunchArgvOnly_StartsBothInstances()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_MULTIPLE_LAUNCH | B_ARGV_ONLY);
		_InstallType(fileType1, appType1);
		// launch app 1
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller2, fileType1, &team2));
		entry_ref ref2 = _RefForTeam(team2);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref2);
		_CheckAppType(appType1, appFile1);
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
	//	if (caller.SupportsRefs() && !caller.SupportsArgv())
	//		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
		// checks 2
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller2, team2, cookie, &ref2));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller2, team2, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(caller2, team2, cookie, &ref2));
	//	if (caller.SupportsRefs() && !caller.SupportsArgv())
	//		CPPUNIT_ASSERT(context.CheckRefsMessage(caller2, team2, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_TERMINATED));
	}

	/*
		@case 17		launch the app two times: B_MULTIPLE_LAUNCH | B_ARGV_ONLY
		@results		first app:	{Message,Argv,Refs}Received()*, ReadyToRun(),
									QuitRequested()
						second app:	{Message,Argv,Refs}Received()*, ReadyToRun(),
									QuitRequested()
	*/
	void MultipleLaunch_StartsBothInstances()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_MULTIPLE_LAUNCH);
		_InstallType(fileType1, appType1);
		// launch app 1
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller2, fileType1, &team2));
		entry_ref ref2 = _RefForTeam(team2);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref2);
		_CheckAppType(appType1, appFile1);
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
		// checks 2
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller2, team2, cookie, &ref2));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller2, team2, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(caller2, team2, cookie, &ref2));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(caller2, team2, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_TERMINATED));
	}

	/*
		@case 18		launch the app two times: B_SINGLE_LAUNCH | B_ARGV_ONLY
		@results		first app:	ArgvReceived(), ReadyToRun(), QuitRequested()
									(No second ArgvReceived()!)
						second app:	Launch() fails with B_ALREADY_RUNNING
	*/
	void SingleLaunchArgvOnly_RejectsSecondLaunch()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_SINGLE_LAUNCH | B_ARGV_ONLY);
		_InstallType(fileType1, appType1);
		// launch app 1
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_ALREADY_RUNNING, context(caller2, fileType1, &team2));
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
	//	if (caller.SupportsRefs() && !caller.SupportsArgv())
	//		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
	}

	/*
		@case 19		launch the app two times: B_SINGLE_LAUNCH
		@results		first app:	{Message,Argv,Refs}Received()*, ReadyToRun(),
									{Message,Argv,Refs}Received()*, QuitRequested()
						second app:	Launch() fails with B_ALREADY_RUNNING
	*/
	void SingleLaunch_SendsArgumentsToRunningApp()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_SINGLE_LAUNCH);
		_InstallType(fileType1, appType1);
		// launch app 1
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_ALREADY_RUNNING, context(caller2, fileType1, &team2));
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
	}

	/*
		@case 20		launch two apps with the same signature:
						B_SINGLE_LAUNCH | B_ARGV_ONLY
		@results		first app:	ArgvReceived(), ReadyToRun(), QuitRequested()
						second app:	ArgvReceived(), ReadyToRun(), QuitRequested()
	*/
	void NewerMatchingApp_StartsBothInstances()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		// launch app 1
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_SINGLE_LAUNCH | B_ARGV_ONLY);
		_InstallType(fileType1, appType1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2 (greater modification time)
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).Delete());
		_CreateApp("RosterLaunchTestApp1", appFile2, appType1, false, true,
				B_SINGLE_LAUNCH | B_ARGV_ONLY);
		_SetFileTime(appFile2, time(NULL) + 1);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller2, fileType1, &team2));
		entry_ref ref2 = _RefForTeam(team2);
		CPPUNIT_ASSERT(_RefForPath(appFile2) == ref2);
		_CheckAppType(appType1, appFile2);
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
	//	if (caller.SupportsRefs() && !caller.SupportsArgv())
	//		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
		// checks 2
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller2, team2, cookie, &ref2));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller2, team2, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(caller2, team2, cookie, &ref2));
	//	if (caller.SupportsRefs() && !caller.SupportsArgv())
	//		CPPUNIT_ASSERT(context.CheckRefsMessage(caller2, team2, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_TERMINATED));
	}

	/*
		@case 21		launch two apps with the same signature: B_SINGLE_LAUNCH
		@results		first app:	{Message,Argv,Refs}Received()*, ReadyToRun(),
									QuitRequested()
						second app:	{Message,Argv,Refs}Received()*, ReadyToRun(),
									QuitRequested()
	*/
	void NewerMatchingApp_SendsArgumentsToBothInstances()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		// launch app 1
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_SINGLE_LAUNCH);
		_InstallType(fileType1, appType1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2 (greater modification time)
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).Delete());
		_CreateApp("RosterLaunchTestApp1", appFile2, appType1, false, true,
				B_SINGLE_LAUNCH);
		_SetFileTime(appFile2, time(NULL) + 1);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller2, fileType1, &team2));
		entry_ref ref2 = _RefForTeam(team2);
		CPPUNIT_ASSERT(_RefForPath(appFile2) == ref2);
		_CheckAppType(appType1, appFile2);
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
		// checks 2
		cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller2, team2, cookie, &ref2));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller2, team2, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(caller2, team2, cookie, &ref2));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(caller2, team2, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller2, team2, cookie, MSG_TERMINATED));
	}

	/*
		@case 22		launch the app two times: B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY
		@results		first app:	ArgvReceived(), ReadyToRun(), QuitRequested()
									(No second ArgvReceived()!)
						second app:	Launch() fails with B_ALREADY_RUNNING
	*/
	void ExclusiveLaunchArgvOnly_RejectsSecondLaunch()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY);
		_InstallType(fileType1, appType1);
		// launch app 1
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_ALREADY_RUNNING, context(caller2, fileType1, &team2));
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
	//	if (caller.SupportsRefs() && !caller.SupportsArgv())
	//		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
	}

	/*
		@case 23		launch the app two times: B_EXCLUSIVE_LAUNCH
		@results		first app:	{Message,Argv,Refs}Received()*, ReadyToRun(),
									{Message,Argv,Refs}Received()*, QuitRequested()
						second app:	Launch() fails with B_ALREADY_RUNNING
	*/
	void ExclusiveLaunch_SendsArgumentsToRunningApp()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_EXCLUSIVE_LAUNCH);
		_InstallType(fileType1, appType1);
		// launch app 1
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_ALREADY_RUNNING, context(caller2, fileType1, &team2));
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
	}

	/*
		@case 24		launch two apps with the same signature:
						B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY
		@results		first app:	ArgvReceived(), ReadyToRun(), QuitRequested()
									(No second ArgvReceived()!)
						second app:	Launch() fails with B_ALREADY_RUNNING
	*/
	void ExclusiveLaunchArgvOnlyReplacement_RejectsSecondLaunch()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		// launch app 1
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY);
		_InstallType(fileType1, appType1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2 (greater modification time)
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).Delete());
		_CreateApp("RosterLaunchTestApp1", appFile2, appType1, false, true,
				B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY);
		_SetFileTime(appFile2, time(NULL) + 1);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_ALREADY_RUNNING, context(caller2, fileType1, &team2));
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
	//	if (caller.SupportsRefs() && !caller.SupportsArgv())
	//		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
	}

	/*
		@case 25		launch two apps with the same signature:
						B_EXCLUSIVE_LAUNCH
		@results		first app:	{Message,Argv,Refs}Received()*, ReadyToRun(),
									{Message,Argv,Refs}Received()*, QuitRequested()
						second app:	Launch() fails with B_ALREADY_RUNNING
	*/
	void ExclusiveLaunchReplacement_SendsArgumentsToRunningApp()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		// launch app 1
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_EXCLUSIVE_LAUNCH);
		_InstallType(fileType1, appType1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2 (greater modification time)
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).Delete());
		_CreateApp("RosterLaunchTestApp1", appFile2, appType1, false, true,
				B_EXCLUSIVE_LAUNCH);
		_SetFileTime(appFile2, time(NULL) + 1);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_ALREADY_RUNNING, context(caller2, fileType1, &team2));
		entry_ref ref2 = _RefForPath(appFile2);
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref2));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
	}

	/*
		@case 26		launch two apps with the same signature:
						first: B_EXCLUSIVE_LAUNCH,
						second: B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY =>
		@results		first app:	{Message,Argv,Refs}Received()*, ReadyToRun(),
									QuitRequested()
						second app:	Launch() fails with B_ALREADY_RUNNING
	*/
	void ExclusiveLaunchToArgvOnly_RejectsSecondLaunch()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		// launch app 1
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_EXCLUSIVE_LAUNCH);
		_InstallType(fileType1, appType1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2 (greater modification time)
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).Delete());
		_CreateApp("RosterLaunchTestApp1", appFile2, appType1, false, true,
				B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY);
		_SetFileTime(appFile2, time(NULL) + 1);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_ALREADY_RUNNING, context(caller2, fileType1, &team2));
		entry_ref ref2 = _RefForPath(appFile2);
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
	}

	/*
		@case 27		launch two apps with the same signature:
						first: B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY,
						second: B_EXCLUSIVE_LAUNCH
		@results		first app:	ArgvReceived(), ReadyToRun(), QuitRequested()
									(No second ArgvReceived()!)
						second app:	Launch() fails with B_ALREADY_RUNNING
	*/
	void ArgvOnlyExclusiveLaunchToExclusive_RejectsSecondLaunch()
	{
		LaunchCaller &caller2 = fCaller.Clone();
		LaunchContext context;
		BRoster roster;
		// launch app 1
		_CreateApp("RosterLaunchTestApp1", appFile1, appType1, false, true,
				B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY);
		_InstallType(fileType1, appType1);
		team_id team1;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team1));
		entry_ref ref1 = _RefForTeam(team1);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref1);
		_CheckAppType(appType1, appFile1);
		context.WaitForMessage(team1, MSG_STARTED);
		// launch app 2 (greater modification time)
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).Delete());
		_CreateApp("RosterLaunchTestApp1", appFile2, appType1, false, true,
				B_EXCLUSIVE_LAUNCH);
		_SetFileTime(appFile2, time(NULL) + 1);
		team_id team2;
		CPPUNIT_ASSERT_EQUAL(B_ALREADY_RUNNING, context(caller2, fileType1, &team2));
		// checks 1
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team1, cookie, &ref1));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team1, cookie, &ref1));
	//	if (caller.SupportsRefs() && !caller.SupportsArgv())
	//		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team1, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team1, cookie, MSG_TERMINATED));
	}

	/*
		@case 28		installed type mimeType, preferred app, app type installed,
						preferred app type has an app hint pointing to void,
						no app with this signature exists
		@results		Should return B_LAUNCH_FAILED_APP_NOT_FOUND and unset the
						app type's app hint.
	*/
	void MissingAppWithStaleHint_ReturnsAppNotFoundAndClearsHint()
	{
		LaunchContext context;
		BRoster roster;
		_SetTypeAppHint(appType1, appFile1);
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_NOT_FOUND, context(fCaller, fileType1, &team));
		entry_ref appHint;
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(appType1).GetAppHint(&appHint));
	}

	/*
		@case 29		installed type mimeType, preferred app, app type installed,
						preferred app type has an app hint pointing to a cyclic
						link, no app with this signature exists
		@results		Should return
						Haiku: B_LAUNCH_FAILED_APP_NOT_FOUND and unset the app
						type's app hint.
						R5: B_ENTRY_NOT_FOUND or B_LAUNCH_FAILED_NO_RESOLVE_LINK.
	*/
	void CyclicAppHint_ReturnsPlatformSpecificResult()
	{
		LaunchContext context;
		BRoster roster;
		_SetTypeAppHint(appType1, appFile1);
		_InstallType(fileType1, appType1);
		system((std::string("ln -s ") + appFile1 + " " + appFile1).c_str());
		team_id team;
		entry_ref appHint;
	#if TEST_R5
		if (caller.SupportsRefs()) {
			CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_NO_RESOLVE_LINK, context(caller, fileType1, &team));
		} else
			CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, context(caller, fileType1, &team));
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).GetAppHint(&appHint));
		CPPUNIT_ASSERT(appHint == ref_for_path(appFile1, false));
	#else
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_NOT_FOUND, context(fCaller, fileType1, &team));
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(appType1).GetAppHint(&appHint));
	#endif
	}

	/*
		@case 30		installed type mimeType, preferred app, app type installed,
						preferred app type has an app hint that points to an app
						without a signature, app will pass a different signature
						to the BApplication constructor
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should remove the
						incorrect app hint on the app type.
						BRoster::GetRunningAppInfo() should return an app_info
						with the signature passed to the BApplication constructor.
	*/
	void AppConstructorSignature_UsesConstructorSignature()
	{
		LaunchContext context;
		BRoster roster;
		_CreateApp("RosterLaunchTestApp1", appFile1, NULL);
		_SetTypeAppHint(appType1, appFile1);
		entry_ref appHint;
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).GetAppHint(&appHint));
		_InstallType(fileType1, appType1);
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(fCaller, fileType1, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
	// Haiku: We unset the app hint for the app type. R5 leaves it untouched.
	#ifdef TEST_R5
		check_app_type(appType1, appFile1);
	#else
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(appType1).GetAppHint(&appHint));
	#endif
		context.WaitForMessage(team, MSG_STARTED, true);
		app_info appInfo;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetRunningAppInfo(team, &appInfo));
	// R5 keeps appType1, Haiku updates the signature
	#ifdef TEST_R5
		CPPUNIT_ASSERT(!strcmp(appInfo.signature, appType1));
	#else
		CPPUNIT_ASSERT(!strcmp(appInfo.signature, kDefaultTestAppSignature));
	#endif
		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(fCaller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(fCaller, team, cookie, &ref));
		if (fCaller.SupportsRefs() && !fCaller.SupportsArgv())
			CPPUNIT_ASSERT(context.CheckRefsMessage(fCaller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(fCaller, team, cookie, MSG_TERMINATED));
	}
};

#endif // _APP_ROSTERLAUNCHTEST_H_
