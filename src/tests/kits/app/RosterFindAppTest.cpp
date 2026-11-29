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
#include <OS.h>
#include <Path.h>
#include <Roster.h>
#include <String.h>

#include <TestSuiteAddon.h>
#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>

#include "RosterTest.h"


static const char* uninstalledType = "application/x-vnd.obos-roster-findapp-uninstalled";
static const char* appType1 = "application/x-vnd.obos-roster-findapp-app1";
static const char* appType2 = "application/x-vnd.obos-roster-findapp-app2";
static const char* fileType1 = "application/x-vnd.obos-roster-findapp-file1";
static const char* fileType2 = "application/x-vnd.obos-roster-findapp-file2";
static const char* textTestType = "text/x-vnd.obos-roster-findapp";

static const char* testDir = "/tmp/testdir";
static const char* appFile1 = "/tmp/testdir/app1";
static const char* appFile2 = "/tmp/testdir/app2";
static const char* testFile1 = "/tmp/testdir/testFile1";
static const char* testLink1 = "/tmp/testdir/testLink1";
static const char* trashAppName = "roster-findapp-app";


class RosterFindAppTest : public RosterTest {
	CPPUNIT_TEST_SUITE(RosterFindAppTest);
	CPPUNIT_TEST(NullMimeType_FindApp_ReturnsBadValue);
	CPPUNIT_TEST(InvalidMimeType_FindApp_ReturnsBadValue);
	CPPUNIT_TEST(NullRef_FindApp_ReturnsBadValue);
	CPPUNIT_TEST(NonExistentFile_FindApp_ReturnsEntryNotFound);
	CPPUNIT_TEST(AppInTrash_FindApp_ReturnsAppInTrash);
	CPPUNIT_TEST(FileWithPreferredApp_FindApp_ReturnsPreferredApp);
	CPPUNIT_TEST(FileWithAppSignature_FindApp_ReturnsMatchingApp);
	CPPUNIT_TEST(FileWithPreferredAppHint_FindApp_ReturnsPreferredApp);
	CPPUNIT_TEST(ExecutableFile_FindApp_ReturnsFileItself);
	CPPUNIT_TEST(LinkToFile_FindApp_ReturnsAppForFile);
	CPPUNIT_TEST(CyclicLink_FindApp_ReturnsNoResolveLink);
	CPPUNIT_TEST(LinkToVoid_FindApp_ReturnsNoResolveLink);
	CPPUNIT_TEST_SUITE_END();

	BApplication *fApplication;

public:
	void setUp()
	{
		fApplication = new BApplication("application/x-vnd.obos-roster-findapp");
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
		status_t FindApp(const char *mimeType, entry_ref *app) const
		@case 1			mimeType or app are NULL
		@results		Should return B_BAD_VALUE.
	*/
	void NullMimeType_FindApp_ReturnsBadValue()
	{
		BRoster roster;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.FindApp((const char*)NULL, NULL));
	// R5: crashes when passing a non-NULL type, but a NULL ref.
	#ifndef TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.FindApp("image/gif", NULL));
	#endif
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.FindApp((const char*)NULL, &ref));
	}

	/*
		status_t FindApp(const char *mimeType, entry_ref *app) const
		@case 2			mimeType is invalid
		@results		Should return B_BAD_VALUE.
	*/
	void InvalidMimeType_FindApp_ReturnsBadValue()
	{
		BRoster roster;
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.FindApp("invalid/mine/type", &ref));
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 1			ref or app are NULL
		@results		Should return B_BAD_VALUE.
	*/
	void NullRef_FindApp_ReturnsBadValue()
	{
		BRoster roster;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.FindApp((entry_ref*)NULL, NULL));
	// R5: Crashes when passing a NULL (app) ref.
	#ifndef TEST_R5
		_CreateApp(NULL, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, appType1));
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.FindApp(&fileRef, NULL));
	#endif
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_BAD_VALUE, roster.FindApp((entry_ref*)NULL, &ref));
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 2			ref doesn't refer to an existing entry =>
		@results		Should return B_ENTRY_NOT_FOUND.
	*/
	void NonExistentFile_FindApp_ReturnsEntryNotFound()
	{
		BRoster roster;
		entry_ref fileRef(_RefForPath(testFile1));
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, roster.FindApp(&fileRef, &ref));
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 3			ref is valid, file has type and preferred app, preferred
						app is in trash
		@results		Should return B_LAUNCH_FAILED_APP_IN_TRASH.
	*/
	void AppInTrash_FindApp_ReturnsAppInTrash()
	{
		BRoster roster;
		_CreateApp(NULL, _GetTrashAppFile(trashAppName), appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, appType1));
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_IN_TRASH, roster.FindApp(&fileRef, &ref));
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 4			ref is valid, file has type and preferred app, app type is
						not installed, app exists and has signature
		@results		Should return B_OK and set the ref to refer to the file's
						(not the file type's) preferred application's executable.
						Should install the app type and set the app hint on it.
	*/
	void FileWithPreferredApp_FindApp_ReturnsPreferredApp()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		_CreateApp(NULL, appFile2, appType2);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, appType2));
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.FindApp(&fileRef, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile2) == ref);
		_CheckAppType(appType2, appFile2);
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 5			ref is valid, file has no type, but preferred app,
						app type is not installed, app exists and has signature
		@results		Should return B_OK and set the ref to refer to the
						application's executable. Should install the app type and
						set the app hint on it.
	*/
	void FileWithAppSignature_FindApp_ReturnsMatchingApp()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, NULL, appType1));
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.FindApp(&fileRef, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 6			ref is valid, file has type and app hint, the type's
						preferred app type is not installed, app exists and has
						signature
		@results		Should return B_OK and set the ref to refer to the file
						type's preferred application's executable. Should install
						the app type and set the app hint on it.
	*/
	void FileWithPreferredAppHint_FindApp_ReturnsPreferredApp()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		_CreateApp(NULL, appFile2, appType2);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1, NULL, appFile2));
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.FindApp(&fileRef, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 7			ref is valid, file has type, the type's preferred app
						type is not installed, app exists and has signature,
						file is executable
		@results		Should return B_OK and set the ref to refer to the file.
						Should not set the app hint on the app or file type (Why?).
	*/
	void ExecutableFile_FindApp_ReturnsFileItself()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		_InstallType(fileType1, appType1);
		entry_ref fileRef(_CreateFile(testFile1, fileType1));
		system((std::string("chmod a+x ") + testFile1).c_str());
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.FindApp(&fileRef, &ref));
		CPPUNIT_ASSERT(_RefForPath(testFile1) == ref);
		CPPUNIT_ASSERT(BMimeType(appType1).IsInstalled() == false);
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(fileType1).GetAppHint(&ref));
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 8			ref is valid and refers to a link to a file, file has type,
						the type's preferred app type is not installed,
						app exists and has signature
		@results		Should return B_OK and set the ref to refer to the file
						type's preferred application's executable. Should install
						the app type and set the app hint on it.
	*/
	void LinkToFile_FindApp_ReturnsAppForFile()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		_InstallType(fileType1, appType1);
		_CreateFile(testFile1, fileType1);
		system((std::string("ln -s ") + testFile1 + " " + testLink1).c_str());
		entry_ref linkRef(_RefForPath(testLink1, false));
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.FindApp(&linkRef, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 11		ref is valid and refers to a cyclic link
		@results		Should return B_LAUNCH_FAILED_NO_RESOLVE_LINK.
	*/
	void CyclicLink_FindApp_ReturnsNoResolveLink()
	{
		BRoster roster;
		system((std::string("ln -s ") + testLink1 + " " + testLink1).c_str());
		entry_ref linkRef(_RefForPath(testLink1, false));
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_NO_RESOLVE_LINK, roster.FindApp(&linkRef, &ref));
	}

	/*
		status_t FindApp(entry_ref *ref, entry_ref *app) const
		@case 12		ref is valid and refers to a link to void
		@results		Should return B_LAUNCH_FAILED_NO_RESOLVE_LINK.
	*/
	void LinkToVoid_FindApp_ReturnsNoResolveLink()
	{
		BRoster roster;
		system((std::string("ln -s ") + testFile1 + " " + testLink1).c_str());
		entry_ref linkRef(_RefForPath(testLink1, false));
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_NO_RESOLVE_LINK, roster.FindApp(&linkRef, &ref));
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterFindAppTest, getTestSuiteName());

template<typename Caller> class RosterFindAppCommonTest : public RosterTest {
	CPPUNIT_TEST_SUITE(RosterFindAppCommonTest);
	CPPUNIT_TEST(UninstalledType_ReturnsAppNotFound);
	CPPUNIT_TEST(TypeWithoutPreferredApp_ReturnsNoPreferredApp);
	CPPUNIT_TEST(MissingPreferredApp_ReturnsAppNotFound);
	CPPUNIT_TEST(UninstalledAppType_InstallsAndReturnsApp);
	CPPUNIT_TEST(InstalledAppType_SetsHintAndReturnsApp);
	CPPUNIT_TEST(AppWithoutExecutePermission_ReturnsApp);
	CPPUNIT_TEST(NewestMatchingApp_SelectsApp);
	CPPUNIT_TEST(VersionedApp_SelectsApp);
	CPPUNIT_TEST(HigherVersionApp_SelectsApp);
	CPPUNIT_TEST(IncorrectAppHint_RemovesFromAppType);
	CPPUNIT_TEST(StaleAppHint_UpdatesOnAppType);
	CPPUNIT_TEST(NotInstalledType_ReturnsOk);
	CPPUNIT_TEST(SupertypePreferredApp_ReturnsApp);
	CPPUNIT_TEST(AppInTrash_ReturnsAppInTrash);
	CPPUNIT_TEST(MissingAppWithStaleHint_ReturnsAppNotFoundAndClearsHint);
	CPPUNIT_TEST(CyclicAppHint_ReturnsPlatformSpecificResult);
	CPPUNIT_TEST_SUITE_END();

protected:
	BApplication *fApplication;
	Caller fCaller;

public:
	void setUp()
	{
		fApplication = new BApplication("application/x-vnd.obos-roster-findapp");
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
		BRoster roster;
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_NOT_FOUND, fCaller(uninstalledType, &ref));
	}

	/*
		@case 2			installed type mimeType, no preferred app
		@results		Should return B_LAUNCH_FAILED_NO_PREFERRED_APP.
	*/
	void TypeWithoutPreferredApp_ReturnsNoPreferredApp()
	{
		BRoster roster;
		_InstallType(fileType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_NO_PREFERRED_APP, fCaller(fileType1, &ref));
	}

	/*
		@case 3			installed type mimeType, preferred app, app type not
						installed, app has no signature
		@results		Should return B_LAUNCH_FAILED_APP_NOT_FOUND.
	*/
	void MissingPreferredApp_ReturnsAppNotFound()
	{
		BRoster roster;
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_NOT_FOUND, fCaller(fileType1, &ref));
	}

	/*
		@case 4			installed type mimeType, preferred app, app type not
						installed, app has signature
		@results		Should return B_OK and set the ref to refer to the
						application's executable. Should install the app type and
						set the app hint on it.
	*/
	void UninstalledAppType_InstallsAndReturnsApp()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		@case 5			installed type mimeType, preferred app, app type installed,
						app has signature
		@results		Should return B_OK and set the ref to refer to the
						application'sexecutable. Should set the app hint on the
						app type.
	*/
	void InstalledAppType_SetsHintAndReturnsApp()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1, true);
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		@case 6			installed type mimeType, preferred app, app type installed,
						app has signature, app has no execute permission
		@results		Should return B_OK and set the ref to refer to the
						application's executable. Should set the app hint on the
						app type.
	*/
	void AppWithoutExecutePermission_ReturnsApp()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1, true, false);
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		@case 7			installed type mimeType, preferred app, app type installed,
						two apps have the signature
		@results		Should return B_OK and set the ref to refer to the
						application executable with the most recent modification
						time. Should set the app hint on the app type.
	*/
	void NewestMatchingApp_SelectsApp()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		_CreateApp(NULL, appFile2, appType1, true);
		_SetFileTime(appFile2, time(NULL) + 1);
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile2) == ref);
		_CheckAppType(appType1, appFile2);
	}

	/*
		@case 8			installed type mimeType, preferred app, app type installed,
						two apps have the signature, one has a version info, the
						other one is newer
		@results		Should return B_OK and set the ref to refer to the
						application executable with version info. Should set the
						app hint on the app type.
	*/
	void VersionedApp_SelectsApp()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		_SetVersion(appFile1, 1);
		_CreateApp(NULL, appFile2, appType1, true);
		_SetFileTime(appFile2, time(NULL) + 1);
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		@case 9			installed type mimeType, preferred app, app type installed,
						two apps have the signature, both apps have a version info
		@results		Should return B_OK and set the ref to refer to the
						application executable with the greater version. Should
						set the app hint on the app type.
	*/
	void HigherVersionApp_SelectsApp()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		_SetVersion(appFile1, 2);
		_CreateApp(NULL, appFile2, appType1, true);
		_SetVersion(appFile1, 1);
		_SetFileTime(appFile2, time(NULL) + 1);
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		@case 10		installed type mimeType, preferred app, app type installed,
						preferred app type has an app hint that points to an app
						with a different signature
		@results		Should return B_OK and set the ref to refer to the
						application's executable. Should remove the incorrect app
						hint on the app type. (Haiku: Should set the correct app
						hint. Don't even return the wrong app?)
	*/
	void IncorrectAppHint_RemovesFromAppType()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType2);
		_SetTypeAppHint(appType1, appFile1);
		entry_ref appHint;
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).GetAppHint(&appHint));
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(appType1).GetAppHint(&appHint));
	// Haiku: We set the app hint for app type 2. There's no reason not to do it.
	#ifdef TEST_R5
		CPPUNIT_ASSERT(BMimeType(appType2).IsInstalled() == false);
	#else
		_CheckAppType(appType2, appFile1);
	#endif
	}

	/*
		@case 11		installed type mimeType, preferred app, app type installed,
						preferred app type has an app hint pointing to void,
						a differently named app with this signature exists
		@results		Should return B_OK and set the ref to refer to the
						application's executable. Should update the app
						hint on the app type.
	*/
	void StaleAppHint_UpdatesOnAppType()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		_SetTypeAppHint(appType1, appFile2);
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		@case 12		mimeType is app signature, not installed
		@results		Should return B_OK and set the ref to refer to the
						application executable. Should set the app hint on the
						app type.
	*/
	void NotInstalledType_ReturnsOk()
	{
		BRoster roster;
		_CreateApp(NULL, appFile1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(appType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		@case 13		mimeType is installed, but has no preferred application,
						super type has preferred application
		@results		Should return B_OK and set the ref to refer to the
						application executable associated with the preferred app
						of the supertype. Should set the app hint on the app type.
	*/
	void SupertypePreferredApp_ReturnsApp()
	{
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

		_CreateApp(NULL, appFile1, appType1);
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType("text").SetPreferredApp(appType1));
		_InstallType(textTestType);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(textTestType, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1) == ref);
		_CheckAppType(appType1, appFile1);
	}

	/*
		@case 14		installed type mimeType, preferred app, app type not installed,
						app has signature, app is trash
		@results		Should return B_LAUNCH_FAILED_APP_IN_TRASH.
	*/
	void AppInTrash_ReturnsAppInTrash()
	{
		BRoster roster;
		_CreateApp(NULL, _GetTrashAppFile(trashAppName), appType1);
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_IN_TRASH, fCaller(fileType1, &ref));
	}

	/*
		@case 15		installed type mimeType, preferred app, app type installed,
						preferred app type has an app hint pointing to void,
						no app with this signature exists
		@results		Should return B_LAUNCH_FAILED_APP_NOT_FOUND and unset the
						app type's app hint.
	*/
	void MissingAppWithStaleHint_ReturnsAppNotFoundAndClearsHint()
	{
		BRoster roster;
		_SetTypeAppHint(appType1, appFile1);
		_InstallType(fileType1, appType1);
		entry_ref ref;
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_NOT_FOUND, fCaller(fileType1, &ref));
		entry_ref appHint;
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(appType1).GetAppHint(&appHint));
	}

	/*
		@case 16		installed type mimeType, preferred app, app type installed,
						preferred app type has an app hint pointing to a cyclic
						link, no app with this signature exists
		@results		R5: Should return B_OK and set the ref to refer to the
						link.
						Haiku: Should return B_LAUNCH_FAILED_APP_NOT_FOUND and
						unset the app type's app hint.
	*/
	void CyclicAppHint_ReturnsPlatformSpecificResult()
	{
		BRoster roster;
		_SetTypeAppHint(appType1, appFile1);
		_InstallType(fileType1, appType1);
		system((std::string("ln -s ") + appFile1 + " " + appFile1).c_str());
		entry_ref ref;
		entry_ref appHint;
	#ifdef TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_OK, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT(_RefForPath(appFile1, false) == ref);
		CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(appType1).GetAppHint(&appHint));
		CPPUNIT_ASSERT(appHint == ref);
	#else
		CPPUNIT_ASSERT_EQUAL(B_LAUNCH_FAILED_APP_NOT_FOUND, fCaller(fileType1, &ref));
		CPPUNIT_ASSERT_EQUAL(B_ENTRY_NOT_FOUND, BMimeType(appType1).GetAppHint(&appHint));
	#endif
	}
};


/*
	status_t FindApp(const char *mimeType, entry_ref *app) const
	@case 3			FindApp(const char*, entry_ref*) cases 3-16
					(== common cases 1-14)
*/
class FindAppTypeCaller : public RosterTest {
public:
	virtual status_t operator()(const char *type, entry_ref *ref)
	{
		BRoster roster;
		return roster.FindApp(type, ref);
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterFindAppCommonTest<FindAppTypeCaller>,
	getTestSuiteName());


/*
	status_t FindApp(entry_ref *ref, entry_ref *app) const
	@case 9			ref is valid, file has no type, sniffing results in a type,
					type is set on file,
					FindApp(const char*, entry_ref*) cases 4-16
					(== common cases 2-14)
*/
class FileWithTypeCaller : public RosterTest {
public:
	virtual status_t operator()(const char *type, entry_ref *ref)
	{
		BRoster roster;
		entry_ref fileRef(_CreateFile(testFile1, type));
		return roster.FindApp(&fileRef, ref);
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterFindAppCommonTest<FileWithTypeCaller>,
	getTestSuiteName());


/*
	status_t FindApp(entry_ref *ref, entry_ref *app) const
	@case 10		ref is valid, file has no type, sniffing results in a type,
					type is set on file,
					FindApp(const char*, entry_ref*) cases 3-16
					(== common cases 1-14)
*/
class SniffFileTypeCaller : public RosterTest {
public:
	virtual status_t operator()(const char *type, entry_ref *ref)
	{
		BRoster roster;
		entry_ref fileRef(
			_CreateFile(testFile1, type, NULL, NULL, "UnIQe pAtTeRn"));
				// FIXME: type should be NULL for sniffer to work?
		_InstallType(fileType1, NULL, "1.0 [0] ('UnIQe pAtTeRn')");
		return roster.FindApp(&fileRef, ref);
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterFindAppCommonTest<SniffFileTypeCaller>,
	getTestSuiteName());
