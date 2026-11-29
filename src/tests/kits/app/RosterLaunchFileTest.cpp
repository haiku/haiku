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


class SimpleFileCaller1 : public LaunchCaller {
public:
	SimpleFileCaller1() : fRef() {}
	SimpleFileCaller1(const entry_ref &ref) : fRef(ref) {}
	virtual ~SimpleFileCaller1() {}
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		BMessage *message = (messages ? (BMessage*)messages->ItemAt(0L)
									  : NULL);
		return roster.Launch(&fRef, message, team);
	}
	virtual bool SupportsRefs() const { return true; }
	virtual const entry_ref *Ref() const { return &fRef; }

	virtual LaunchCaller *CloneInternal()
	{
		return new SimpleFileCaller1;
	}

protected:
	entry_ref fRef;
};

/*
	status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
					team_id *app_team) const
	@case 8			ref is valid, file has no type, sniffing results in a type,
					type is set on file,
					Launch(const char*, entry_ref*) cases 4-16
					(== common cases 2-14)
*/
class FileWithTypeCaller1 : public SimpleFileCaller1 {
public:
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		BMessage *message = (messages ? (BMessage*)messages->ItemAt(0L)
									  : NULL);
		fRef = _CreateFile(testFile1, type);
		return roster.Launch(&fRef, message, team);
	}

	virtual LaunchCaller *CloneInternal()
	{
		return new FileWithTypeCaller1;
	}
};


/*
	status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
					team_id *app_team) const
	@case 9			ref is valid, file has no type, sniffing results in a type,
					type is set on file,
					Launch(const char*, entry_ref*) cases 3-16
					(== common cases 1-14)
*/
class SniffFileTypeCaller1 : public SimpleFileCaller1 {
public:
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		BMessage *message = (messages ? (BMessage*)messages->ItemAt(0L)
									  : NULL);
		fRef = _CreateFile(testFile1, type, NULL, NULL, "UnIQe pAtTeRn");
			// FIXME: type should be NULL for sniffer to work?
		_InstallType(fileType1, NULL, "1.0 [0] ('UnIQe pAtTeRn')");
		return roster.Launch(&fRef, message, team);
	}

	virtual LaunchCaller *CloneInternal()
	{
		return new SniffFileTypeCaller1;
	}
};


class SimpleFileCaller2 : public LaunchCaller {
public:
	SimpleFileCaller2() : fRef() {}
	SimpleFileCaller2(const entry_ref &ref) : fRef(ref) {}
	virtual ~SimpleFileCaller2() {}
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		return roster.Launch(&fRef, messages, team);
	}
	virtual int32 SupportsMessages() const { return 1000; }
	virtual bool SupportsRefs() const { return true; }
	virtual const entry_ref *Ref() const { return &fRef; }

	virtual LaunchCaller *CloneInternal()
	{
		return new SimpleFileCaller2;
	}

protected:
	entry_ref fRef;
};


class FileWithTypeCaller2 : public SimpleFileCaller2 {
public:
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		fRef = _CreateFile(testFile1, type);
		return roster.Launch(&fRef, messages, team);
	}

	virtual LaunchCaller *CloneInternal()
	{
		return new FileWithTypeCaller2;
	}
};


class SniffFileTypeCaller2 : public SimpleFileCaller2 {
public:
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		fRef = _CreateFile(testFile1, type, NULL, NULL, "UnIQe pAtTeRn");
			// FIXME: type should be NULL for sniffer to work?
		_InstallType(fileType1, NULL, "1.0 [0] ('UnIQe pAtTeRn')");
		return roster.Launch(&fRef, messages, team);
	}

	virtual LaunchCaller *CloneInternal()
	{
		return new SniffFileTypeCaller2;
	}
};


class SimpleFileCaller3 : public LaunchCaller {
public:
	SimpleFileCaller3() : fRef() {}
	SimpleFileCaller3(const entry_ref &ref) : fRef(ref) {}
	virtual ~SimpleFileCaller3() {}
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		return roster.Launch(&fRef, argc, argv, team);
	}
	virtual int32 SupportsMessages() const { return 0; }
	virtual bool SupportsRefs() const { return true; }
	virtual const entry_ref *Ref() const { return &fRef; }

	virtual LaunchCaller *CloneInternal()
	{
		return new SimpleFileCaller3;
	}

protected:
	entry_ref fRef;
};


class FileWithTypeCaller3 : public SimpleFileCaller3 {
public:
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		fRef = _CreateFile(testFile1, type);
		return roster.Launch(&fRef, argc, argv, team);
	}

	virtual LaunchCaller *CloneInternal()
	{
		return new FileWithTypeCaller3;
	}
};


class SniffFileTypeCaller3 : public SimpleFileCaller3 {
public:
	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team)
	{
		BRoster roster;
		fRef = _CreateFile(testFile1, type, NULL, NULL, "UnIQe pAtTeRn");
			// FIXME: type should be NULL for sniffer to work?
		_InstallType(fileType1, NULL, "1.0 [0] ('UnIQe pAtTeRn')");
		return roster.Launch(&fRef, argc, argv, team);
	}

	virtual LaunchCaller *CloneInternal()
	{
		return new SniffFileTypeCaller3;
	}
};

class RosterLaunchFileWithMessageTest : public RosterTest {
	CPPUNIT_TEST_SUITE(RosterLaunchFileWithMessageTest);
	CPPUNIT_TEST(NullFileRef_LaunchFileWithMessage_ReturnsBadValue);
	CPPUNIT_TEST(MissingFileRef_LaunchFileWithMessage_ReturnsNotFound);
	CPPUNIT_TEST(FileTypePreferredApp_LaunchFileWithMessage_LaunchesPreferredApp);
	CPPUNIT_TEST(FilePreferredApp_LaunchFileWithMessage_LaunchesPreferredApp);
	CPPUNIT_TEST(FileTypeAppHint_LaunchFileWithMessage_LaunchesPreferredApp);
	CPPUNIT_TEST(NonExecutableFile_LaunchFileWithMessage_ReturnsExecutableError);
	CPPUNIT_TEST(SymlinkToTypedFile_LaunchFileWithMessage_LaunchesPreferredApp);
	CPPUNIT_TEST(NullMessage_LaunchFileWithMessage_LaunchesApp);
	CPPUNIT_TEST(CyclicSymlink_LaunchFileWithMessage_ReturnsNoResolveLink);
	CPPUNIT_TEST(SymlinkToMissingTarget_LaunchFileWithMessage_ReturnsNoResolveLink);
	CPPUNIT_TEST(ExecWithoutSignature_LaunchFileWithMessage_UsesDefaultSignature);
	CPPUNIT_TEST_SUITE_END();

protected:
	RosterLaunchApp	*fApplication;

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
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 1			ref is NULL
		@results		Should return B_BAD_VALUE.
	*/
	void NullFileRef_LaunchFileWithMessage_ReturnsBadValue()
	{
		BRoster roster;
		BMessage message;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.Launch((const entry_ref*)NULL, &message, NULL));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 2			ref doesn't refer to an existing entry
		@results		Should return B_ENTRY_NOT_FOUND.
	*/
	void MissingFileRef_LaunchFileWithMessage_ReturnsNotFound()
	{
		BRoster roster;
		BMessage message;
		entry_ref fileRef(_RefForPath(testFile1));
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, roster.Launch(&fileRef, &message, NULL));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 3			ref is valid, file has type and preferred app, app type is
						not installed, app exists and has signature
		@results		Should return B_OK and set team to the ID of the team
						running the file's (not the file type's) preferred
						application's executable.
						Should install the app type and set the app hint on it.
	*/
	void FileTypePreferredApp_LaunchFileWithMessage_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_CreateApp(appName, appFile2, appType2);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, appType2));
		SimpleFileCaller1 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile2) == ref);
		_CheckAppType(appType2, appFile2);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 4			ref is valid, file has no type, but preferred app,
						app type is not installed, app exists and has signature
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void FilePreferredApp_LaunchFileWithMessage_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, NULL, appType1));
		SimpleFileCaller1 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 5			ref is valid, file has type and app hint, the type's
						preferred app type is not installed, app exists and has
						signature
		@results		Should return B_OK and set team to the ID of the team
						running the file type's preferred application's executable.
						Should install the app type and set the app hint on it.
	*/
	void FileTypeAppHint_LaunchFileWithMessage_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_CreateApp(appName, appFile2, appType2);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, NULL, appFile2));
		SimpleFileCaller1 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 6			ref is valid, file has type, the type's preferred app
						type is not installed, app exists and has signature, file
						has executable permission, but is not executable
		@results		Should return B_LAUNCH_FAILED_EXECUTABLE.
						Should not set the app hint on the app or file type.
	*/
	void NonExecutableFile_LaunchFileWithMessage_ReturnsExecutableError()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1));
		system((std::string("chmod a+x ") + testFile1).c_str());
		BMessage message;
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_EXECUTABLE, roster.Launch(&fileRef, &message, &team));
		CPPUNIT_ASSERT(BMimeType(appType1).IsInstalled() == false);
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(fileType1).GetAppHint(&fileRef));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 7			ref is valid and refers to a link to a file, file has type,
						the type's preferred app type is not installed,
						app exists and has signature
		@results		Should return B_OK and set team to the ID of the team
						running the file type's preferred application's executable.
						Should install the app type and set the app hint on it.
	*/
	void SymlinkToTypedFile_LaunchFileWithMessage_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		_CreateFile(testFile1, fileType1);
		system((std::string("ln -s ") + testFile1 + " " + testLink1).c_str());
		entry_ref fileRef(_RefForPath(testFile1, false));
		entry_ref linkRef(_RefForPath(testLink1, false));
		SimpleFileCaller1 caller(linkRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie, &fileRef));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 10		ref is valid, file has no type, but preferred app, app
						type is not installed, app exists and has signature,
						NULL initialMessage
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void NullMessage_LaunchFileWithMessage_LaunchesApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, NULL, appType1));
		SimpleFileCaller1 caller(fileRef);
		LaunchContext context;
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
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 11		ref is valid and refers to a cyclic link
		@results		Should return B_LAUNCH_FAILED_NO_RESOLVE_LINK.
	*/
	void CyclicSymlink_LaunchFileWithMessage_ReturnsNoResolveLink()
	{
		BRoster roster;
		system((std::string("ln -s ") + testLink1 + " " + testLink1).c_str());
		entry_ref linkRef(_RefForPath(testLink1, false));
		BMessage message;
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_NO_RESOLVE_LINK, roster.Launch(&linkRef, &message, &team));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 12		ref is valid and refers to a link to void
		@results		Should return B_LAUNCH_FAILED_NO_RESOLVE_LINK.
	*/
	void SymlinkToMissingTarget_LaunchFileWithMessage_ReturnsNoResolveLink()
	{
		BRoster roster;
		system((std::string("ln -s ") + testFile1 + " " + testLink1).c_str());
		entry_ref linkRef(_RefForPath(testLink1, false));
		BMessage message;
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_NO_RESOLVE_LINK, roster.Launch(&linkRef, &message, &team));
	}

	/*
		status_t Launch(const entry_ref *ref, const BMessage *initialMessage,
						team_id *app_team) const
		@case 13		ref is valid and refers to an executable without signature
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable.
	*/
	void ExecWithoutSignature_LaunchFileWithMessage_UsesDefaultSignature()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, NULL);
		entry_ref fileRef(_RefForPath(appFile1));
		SimpleFileCaller1 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, appType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		context.WaitForMessage(team, MSG_STARTED, true);
		app_info appInfo;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetRunningAppInfo(team, &appInfo));
		CPPUNIT_ASSERT(!strcmp(appInfo.signature, kDefaultTestAppSignature));

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
	//	CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckArgsMessage(caller, team, cookie, &ref, NULL,
									 0, NULL, MSG_MAIN_ARGS));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckArgsMessage(caller, team, cookie, &ref, NULL,
	//								 LaunchContext::kStandardArgc,
	//								 LaunchContext::kStandardArgv,
	//								 MSG_ARGV_RECEIVED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}
};


/*
	status_t Launch(const entry_ref *ref, const BList *messageList,
					team_id *appTeam) const
	@case 8			ref is valid, file has no type, sniffing results in a type,
					type is set on file,
					Launch(const char*, entry_ref*) cases 4-16
					(== common cases 2-14)
*/
class RosterLaunchTypedFileWithMessageTest : public RosterCommonLaunchTest<FileWithTypeCaller1> {
	CPPUNIT_TEST_SUB_SUITE(RosterLaunchTypedFileWithMessageTest, RosterCommonLaunchTest<FileWithTypeCaller1>);
	CPPUNIT_TEST_SUITE_END();
};

/*
	status_t Launch(const entry_ref *ref, const BList *messageList,
					team_id *appTeam) const
	@case 9			ref is valid, file has no type, sniffing results in a type,
					type is set on file,
					Launch(const char*, entry_ref*) cases 3-16
					(== common cases 1-14)
*/
class RosterLaunchSniffedFileWithMessageTest : public RosterCommonLaunchTest<SniffFileTypeCaller1> {
	CPPUNIT_TEST_SUB_SUITE(RosterLaunchSniffedFileWithMessageTest, RosterCommonLaunchTest<SniffFileTypeCaller1>);
	CPPUNIT_TEST_SUITE_END();
};


class RosterLaunchFileWithMessageListTest : public RosterTest {
	CPPUNIT_TEST_SUITE(RosterLaunchFileWithMessageListTest);
	CPPUNIT_TEST(NullFileRef_LaunchFileWithMessageList_ReturnsBadValue);
	CPPUNIT_TEST(MissingFileRef_LaunchFileWithMessageList_ReturnsNotFound);
	CPPUNIT_TEST(FileTypePreferredApp_LaunchFileWithMessageList_LaunchesPreferredApp);
	CPPUNIT_TEST(FilePreferredApp_LaunchFileWithMessageList_LaunchesPreferredApp);
	CPPUNIT_TEST(FileTypeAppHint_LaunchFileWithMessageList_LaunchesPreferredApp);
	CPPUNIT_TEST(NonExecutableFile_LaunchFileWithMessageList_ReturnsExecutableError);
	CPPUNIT_TEST(SymlinkToTypedFile_LaunchFileWithMessageList_LaunchesPreferredApp);
	CPPUNIT_TEST(NullMessageList_LaunchFileWithMessageList_LaunchesApp);
	CPPUNIT_TEST(EmptyMessageList_LaunchFileWithMessageList_LaunchesApp);
	CPPUNIT_TEST(CyclicSymlink_LaunchFileWithMessageList_ReturnsNoResolveLink);
	CPPUNIT_TEST(SymlinkToMissingTarget_LaunchFileWithMessageList_ReturnsNoResolveLink);
	CPPUNIT_TEST(ExecWithoutSignature_LaunchFileWithMessageList_UsesDefaultSignature);
	CPPUNIT_TEST_SUITE_END();

protected:
	RosterLaunchApp	*fApplication;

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

public:
	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 1			ref is NULL
		@results		Should return B_BAD_VALUE.
	*/
	void NullFileRef_LaunchFileWithMessageList_ReturnsBadValue()
	{
		BRoster roster;
		BList list;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.Launch((const entry_ref*)NULL, &list, NULL));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 2			ref doesn't refer to an existing entry
		@results		Should return B_ENTRY_NOT_FOUND.
	*/
	void MissingFileRef_LaunchFileWithMessageList_ReturnsNotFound()
	{
		BRoster roster;
		BMessage message;
		entry_ref fileRef(_RefForPath(testFile1));
		BList list;
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, roster.Launch(&fileRef, &list, NULL));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 3			ref is valid, file has type and preferred app, app type is
						not installed, app exists and has signature
		@results		Should return B_OK and set team to the ID of the team
						running the file's (not the file type's) preferred
						application's executable.
						Should install the app type and set the app hint on it.
	*/
	void FileTypePreferredApp_LaunchFileWithMessageList_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_CreateApp(appName, appFile2, appType2);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, appType2));
		SimpleFileCaller2 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile2) == ref);
		_CheckAppType(appType2, appFile2);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 4			ref is valid, file has no type, but preferred app,
						app type is not installed, app exists and has signature
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void FilePreferredApp_LaunchFileWithMessageList_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, NULL, appType1));
		SimpleFileCaller2 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 5			ref is valid, file has type and app hint, the type's
						preferred app type is not installed, app exists and has
						signature
		@results		Should return B_OK and set team to the ID of the team
						running the file type's preferred application's executable.
						Should install the app type and set the app hint on it.
	*/
	void FileTypeAppHint_LaunchFileWithMessageList_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_CreateApp(appName, appFile2, appType2);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, NULL, appFile2));
		SimpleFileCaller2 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 6			ref is valid, file has type, the type's preferred app
						type is not installed, app exists and has signature, file
						has executable permission, but is not executable
		@results		Should return B_LAUNCH_FAILED_EXECUTABLE.
						Should not set the app hint on the app or file type.
	*/
	void NonExecutableFile_LaunchFileWithMessageList_ReturnsExecutableError()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1));
		system((std::string("chmod a+x ") + testFile1).c_str());
		BList list;
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_EXECUTABLE, roster.Launch(&fileRef, &list, &team));
		CPPUNIT_ASSERT(BMimeType(appType1).IsInstalled() == false);
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(fileType1).GetAppHint(&fileRef));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 7			ref is valid and refers to a link to a file, file has type,
						the type's preferred app type is not installed,
						app exists and has signature
		@results		Should return B_OK and set team to the ID of the team
						running the file type's preferred application's executable.
						Should install the app type and set the app hint on it.
	*/
	void SymlinkToTypedFile_LaunchFileWithMessageList_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		_CreateFile(testFile1, fileType1);
		system((std::string("ln -s ") + testFile1 + " " + testLink1).c_str());
		entry_ref fileRef(_RefForPath(testFile1, false));
		entry_ref linkRef(_RefForPath(testLink1, false));
		SimpleFileCaller2 caller(linkRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie, &fileRef));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 10		ref is valid, file has no type, but preferred app, app
						type is not installed, app exists and has signature,
						NULL messageList
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void NullMessageList_LaunchFileWithMessageList_LaunchesApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, NULL, appType1));
		SimpleFileCaller2 caller(fileRef);
		LaunchContext context;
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
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 11		ref is valid, file has no type, but preferred app, app
						type is not installed, app exists and has signature,
						empty messageList
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void EmptyMessageList_LaunchFileWithMessageList_LaunchesApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, NULL, appType1));
		SimpleFileCaller2 caller(fileRef);
		LaunchContext context;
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
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 12		ref is valid and refers to a cyclic link
		@results		Should return B_LAUNCH_FAILED_NO_RESOLVE_LINK.
	*/
	void CyclicSymlink_LaunchFileWithMessageList_ReturnsNoResolveLink()
	{
		BRoster roster;
		system((std::string("ln -s ") + testLink1 + " " + testLink1).c_str());
		entry_ref linkRef(_RefForPath(testLink1, false));
		BMessage message;
		team_id team;
		BList list;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_NO_RESOLVE_LINK, roster.Launch(&linkRef, &list, &team));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 13		ref is valid and refers to a link to void
		@results		Should return B_LAUNCH_FAILED_NO_RESOLVE_LINK.
	*/
	void SymlinkToMissingTarget_LaunchFileWithMessageList_ReturnsNoResolveLink()
	{
		BRoster roster;
		system((std::string("ln -s ") + testFile1 + " " + testLink1).c_str());
		entry_ref linkRef(_RefForPath(testLink1, false));
		BMessage message;
		team_id team;
		BList list;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_NO_RESOLVE_LINK, roster.Launch(&linkRef, &list, &team));
	}

	/*
		status_t Launch(const entry_ref *ref, const BList *messageList,
						team_id *appTeam) const
		@case 14		ref is valid and refers to an executable without signature
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable.
	*/
	void ExecWithoutSignature_LaunchFileWithMessageList_UsesDefaultSignature()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, NULL);
		entry_ref fileRef(_RefForPath(appFile1));
		SimpleFileCaller2 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, appType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		context.WaitForMessage(team, MSG_STARTED, true);
		app_info appInfo;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetRunningAppInfo(team, &appInfo));
		CPPUNIT_ASSERT(!strcmp(appInfo.signature, kDefaultTestAppSignature));

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
	//	CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckArgsMessage(caller, team, cookie, &ref, NULL,
									 0, NULL, MSG_MAIN_ARGS));
		CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckArgsMessage(caller, team, cookie, &ref, NULL,
	//		LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
	//		MSG_ARGV_RECEIVED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}
};

class RosterLaunchTypedFileWithMessageListTest
	: public RosterCommonLaunchTest<FileWithTypeCaller2> {
	CPPUNIT_TEST_SUB_SUITE(RosterLaunchTypedFileWithMessageListTest, RosterCommonLaunchTest<FileWithTypeCaller2>);
	CPPUNIT_TEST_SUITE_END();
};

class RosterLaunchSniffedFileWithMessageListTest
	: public RosterCommonLaunchTest<SniffFileTypeCaller2> {
	CPPUNIT_TEST_SUB_SUITE(RosterLaunchSniffedFileWithMessageListTest, RosterCommonLaunchTest<SniffFileTypeCaller2>);
	CPPUNIT_TEST_SUITE_END();
};


class RosterLaunchFileWithArgvTest : public RosterTest {
	CPPUNIT_TEST_SUITE(RosterLaunchFileWithArgvTest);
	CPPUNIT_TEST(NullFileRef_LaunchFileWithArgv_ReturnsBadValue);
	CPPUNIT_TEST(MissingFileRef_LaunchFileWithArgv_ReturnsNotFound);
	CPPUNIT_TEST(FileTypePreferredApp_LaunchFileWithArgv_LaunchesPreferredApp);
	CPPUNIT_TEST(FilePreferredApp_LaunchFileWithArgv_LaunchesPreferredApp);
	CPPUNIT_TEST(FileTypeAppHint_LaunchFileWithArgv_LaunchesPreferredApp);
	CPPUNIT_TEST(NonExecutableFile_LaunchFileWithArgv_ReturnsExecutableError);
	CPPUNIT_TEST(SymlinkToTypedFile_LaunchFileWithArgv_LaunchesPreferredApp);
	CPPUNIT_TEST(NullArguments_LaunchFileWithArgv_LaunchesApp);
	CPPUNIT_TEST(ArgumentsWithoutValues_LaunchFileWithArgv_LaunchesApp);
	CPPUNIT_TEST(CyclicSymlink_LaunchFileWithArgv_ReturnsNoResolveLink);
	CPPUNIT_TEST(SymlinkToMissingTarget_LaunchFileWithArgv_ReturnsNoResolveLink);
	CPPUNIT_TEST(ExecWithoutSignature_LaunchFileWithArgv_UsesDefaultSignature);
	CPPUNIT_TEST_SUITE_END();

protected:
	RosterLaunchApp	*fApplication;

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

public:
	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 1			ref is NULL
		@results		Should return B_BAD_VALUE.
	*/
	void NullFileRef_LaunchFileWithArgv_ReturnsBadValue()
	{
		BRoster roster;
		const char *argv[] = { "Hey!" };
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.Launch((const entry_ref*)NULL, 1, argv, NULL));
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 2			ref doesn't refer to an existing entry
		@results		Should return B_ENTRY_NOT_FOUND.
	*/
	void MissingFileRef_LaunchFileWithArgv_ReturnsNotFound()
	{
		BRoster roster;
		BMessage message;
		entry_ref fileRef(_RefForPath(testFile1));
		const char *argv[] = { "Hey!" };
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, roster.Launch(&fileRef, 1, argv, NULL));
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 3			ref is valid, file has type and preferred app, app type is
						not installed, app exists and has signature
		@results		Should return B_OK and set team to the ID of the team
						running the file's (not the file type's) preferred
						application's executable.
						Should install the app type and set the app hint on it.
	*/
	void FileTypePreferredApp_LaunchFileWithArgv_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_CreateApp(appName, appFile2, appType2);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, appType2));
		SimpleFileCaller3 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile2) == ref);
		_CheckAppType(appType2, appFile2);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 4			ref is valid, file has no type, but preferred app,
						app type is not installed, app exists and has signature
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it.
	*/
	void FilePreferredApp_LaunchFileWithArgv_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, NULL, appType1));
		SimpleFileCaller3 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 5			ref is valid, file has type and app hint, the type's
						preferred app type is not installed, app exists and has
						signature
		@results		Should return B_OK and set team to the ID of the team
						running the file type's preferred application's executable.
						Should install the app type and set the app hint on it.
	*/
	void FileTypeAppHint_LaunchFileWithArgv_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_CreateApp(appName, appFile2, appType2);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, NULL, appFile2));
		SimpleFileCaller3 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
	//	CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 6			ref is valid, file has type, the type's preferred app
						type is not installed, app exists and has signature, file
						has executable permission, but is not executable
		@results		Should return B_LAUNCH_FAILED_EXECUTABLE.
						Should not set the app hint on the app or file type.
	*/
	void NonExecutableFile_LaunchFileWithArgv_ReturnsExecutableError()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1));
		system((std::string("chmod a+x ") + testFile1).c_str());
		team_id team;
		const char *argv[] = { "Hey!" };
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_EXECUTABLE, roster.Launch(&fileRef, 1, argv, &team));
		CPPUNIT_ASSERT(BMimeType(appType1).IsInstalled() == false);
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(fileType1).GetAppHint(&fileRef));
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 7			ref is valid and refers to a link to a file, file has type,
						the type's preferred app type is not installed,
						app exists and has signature
		@results		Should return B_OK and set team to the ID of the team
						running the file type's preferred application's executable.
						Should install the app type and set the app hint on it.
	*/
	void SymlinkToTypedFile_LaunchFileWithArgv_LaunchesPreferredApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		_InstallType(fileType1, appType1);
		_CreateFile(testFile1, fileType1);
		system((std::string("ln -s ") + testFile1 + " " + testLink1).c_str());
		entry_ref fileRef(_RefForPath(testFile1, false));
		entry_ref linkRef(_RefForPath(testLink1, false));
		SimpleFileCaller3 caller(linkRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, fileType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
	//	CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckArgsMessage(caller, team, cookie, &ref, &fileRef,
									 LaunchContext::kStandardArgc,
									 LaunchContext::kStandardArgv, MSG_MAIN_ARGS));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckArgsMessage(caller, team, cookie, &ref, &fileRef,
									 LaunchContext::kStandardArgc,
									 LaunchContext::kStandardArgv,
									 MSG_ARGV_RECEIVED));
	//	CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 10		ref is valid, file has no type, but preferred app, app
						type is not installed, app exists and has signature,
						NULL args, argc is 0
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it. argv are ignored.
	*/
	void NullArguments_LaunchFileWithArgv_LaunchesApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, NULL, appType1));
		SimpleFileCaller3 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller, fileType1, NULL, 0, NULL, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref, 0, NULL));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 11		ref is valid, file has no type, but preferred app, app
						type is not installed, app exists and has signature,
						NULL args, argc > 0
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable. Should install the
						app type and set the app hint on it. argv are ignored.
	*/
	void ArgumentsWithoutValues_LaunchFileWithArgv_LaunchesApp()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, NULL, appType1));
		SimpleFileCaller3 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT_EQUAL(B_OK, context(caller, fileType1, NULL, 1, NULL, &team));
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
		CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref, 0, NULL));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckRefsMessage(caller, team, cookie));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 12		ref is valid and refers to a cyclic link
		@results		Should return B_LAUNCH_FAILED_NO_RESOLVE_LINK.
	*/
	void CyclicSymlink_LaunchFileWithArgv_ReturnsNoResolveLink()
	{
		BRoster roster;
		system((std::string("ln -s ") + testLink1 + " " + testLink1).c_str());
		entry_ref linkRef(_RefForPath(testLink1, false));
		BMessage message;
		team_id team;
		CPPUNIT_ASSERT(roster.Launch(&linkRef, LaunchContext::kStandardArgc,
						  LaunchContext::kStandardArgv, &team)
			== B_LAUNCH_FAILED_NO_RESOLVE_LINK);
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 13		ref is valid and refers to a link to void
		@results		Should return B_LAUNCH_FAILED_NO_RESOLVE_LINK.
	*/
	void SymlinkToMissingTarget_LaunchFileWithArgv_ReturnsNoResolveLink()
	{
		BRoster roster;
		system((std::string("ln -s ") + testFile1 + " " + testLink1).c_str());
		entry_ref linkRef(_RefForPath(testLink1, false));
		BMessage message;
		team_id team;
		CPPUNIT_ASSERT(roster.Launch(&linkRef, LaunchContext::kStandardArgc,
			LaunchContext::kStandardArgv, &team) == B_LAUNCH_FAILED_NO_RESOLVE_LINK);
	}

	/*
		status_t Launch(const entry_ref *ref, int argc, const char * const *args,
						team_id *appTeam) const
		@case 14		ref is valid and refers to an executable without signature
		@results		Should return B_OK and set team to the ID of the team
						running the application's executable.
	*/
	void ExecWithoutSignature_LaunchFileWithArgv_UsesDefaultSignature()
	{
		BRoster roster;
		_CreateApp(appName, appFile1, NULL);
		entry_ref fileRef(_RefForPath(appFile1));
		SimpleFileCaller3 caller(fileRef);
		LaunchContext context;
		team_id team;
		CPPUNIT_ASSERT(context(caller, appType1, context.StandardMessages(),
					LaunchContext::kStandardArgc, LaunchContext::kStandardArgv,
					&team) == B_OK);
		entry_ref ref = _RefForTeam(team);
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		context.WaitForMessage(team, MSG_STARTED, true);
		app_info appInfo;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetRunningAppInfo(team, &appInfo));
		CPPUNIT_ASSERT(!strcmp(appInfo.signature, kDefaultTestAppSignature));

		context.Terminate();
		int32 cookie = 0;
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_STARTED));
	//	CPPUNIT_ASSERT(context.CheckMainArgsMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckArgsMessage(caller, team, cookie, &ref, NULL,
			LaunchContext::kStandardArgc, LaunchContext::kStandardArgv, MSG_MAIN_ARGS));
	//	CPPUNIT_ASSERT(context.CheckMessageMessages(caller, team, cookie));
	//	CPPUNIT_ASSERT(context.CheckArgvMessage(caller, team, cookie, &ref));
		CPPUNIT_ASSERT(context.CheckArgsMessage(caller, team, cookie, &ref, NULL,
			LaunchContext::kStandardArgc, LaunchContext::kStandardArgv, MSG_ARGV_RECEIVED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_READY_TO_RUN));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_QUIT_REQUESTED));
		CPPUNIT_ASSERT(context.CheckNextMessage(caller, team, cookie, MSG_TERMINATED));
	}
};


/*
	status_t Launch(const entry_ref *ref, int argc, const char * const *args,
					team_id *appTeam) const
	@case 8			ref is valid, file has no type, sniffing results in a type,
					type is set on file,
					Launch(const char*, entry_ref*) cases 4-16
					(== common cases 2-14)
*/
class RosterLaunchTypedFileWithArgvTest : public RosterCommonLaunchTest<FileWithTypeCaller3> {
	CPPUNIT_TEST_SUB_SUITE(RosterLaunchTypedFileWithArgvTest, RosterCommonLaunchTest<FileWithTypeCaller3>);
	CPPUNIT_TEST_SUITE_END();
};

/*
	status_t Launch(const entry_ref *ref, int argc, const char * const *args,
					team_id *appTeam) const
	@case 9			ref is valid, file has no type, sniffing results in a type,
					type is set on file,
					Launch(const char*, entry_ref*) cases 3-16
					(== common cases 1-14)
*/
class RosterLaunchSniffedFileWithArgvTest : public RosterCommonLaunchTest<SniffFileTypeCaller3> {
	CPPUNIT_TEST_SUB_SUITE(RosterLaunchSniffedFileWithArgvTest, RosterCommonLaunchTest<SniffFileTypeCaller3>);
	CPPUNIT_TEST_SUITE_END();
};

CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchFileWithMessageTest, getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchTypedFileWithMessageTest, getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchSniffedFileWithMessageTest, getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchFileWithMessageListTest, getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchTypedFileWithMessageListTest, getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchSniffedFileWithMessageListTest,
	getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchFileWithArgvTest, getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchTypedFileWithArgvTest, getTestSuiteName());
CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterLaunchSniffedFileWithArgvTest, getTestSuiteName());
