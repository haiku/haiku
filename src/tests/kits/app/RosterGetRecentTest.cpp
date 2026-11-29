/*
 * Copyright 2002-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include <fs_attr.h>

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <Message.h>
#include <Node.h>
#include <NodeInfo.h>
#include <Roster.h>
#include <StorageDefs.h>
#include <String.h>

#ifndef TEST_R5
#include <RosterPrivate.h>
#endif

#include <TestShell.h>
#include <TestSuiteAddon.h>
#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>

#include "testapps/RecentAppsTestApp.h"


// Attribute names and types

const int32 kFlagsType = 'APPF';

const char* kTypeAttr = "BEOS:TYPE";
const char* kSigAttr = "BEOS:APP_SIG";
const char* kFlagsAttr = "BEOS:APP_FLAGS";

#ifndef B_MIME_STRING_TYPE
#define B_MIME_STRING_TYPE 'MIMS'
#endif

// BEOS:APP_FLAGS attributes

const int32 kSingleLaunchFlags = B_SINGLE_LAUNCH;
const int32 kMultipleLaunchFlags = B_MULTIPLE_LAUNCH;
const int32 kExclusiveLaunchFlags = B_EXCLUSIVE_LAUNCH;

const int32 kSingleLaunchArgvOnlyFlags = B_SINGLE_LAUNCH | B_ARGV_ONLY;
const int32 kMultipleLaunchArgvOnlyFlags = B_MULTIPLE_LAUNCH | B_ARGV_ONLY;
const int32 kExclusiveLaunchArgvOnlyFlags = B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY;

const int32 kSingleLaunchBackgroundFlags = B_SINGLE_LAUNCH | B_BACKGROUND_APP;
const int32 kMultipleLaunchBackgroundFlags = B_MULTIPLE_LAUNCH | B_BACKGROUND_APP;
const int32 kExclusiveLaunchBackgroundFlags = B_EXCLUSIVE_LAUNCH | B_BACKGROUND_APP;

const int32 kSingleLaunchArgvOnlyBackgroundFlags = B_SINGLE_LAUNCH | B_ARGV_ONLY | B_BACKGROUND_APP;
const int32 kMultipleLaunchArgvOnlyBackgroundFlags
	= B_MULTIPLE_LAUNCH | B_ARGV_ONLY | B_BACKGROUND_APP;
const int32 kExclusiveLaunchArgvOnlyBackgroundFlags
	= B_EXCLUSIVE_LAUNCH | B_ARGV_ONLY | B_BACKGROUND_APP;

const int32 kQualifyingFlags[] = {
	kSingleLaunchFlags,
	kMultipleLaunchFlags,
	kExclusiveLaunchFlags,
};

const int32 kNonQualifyingFlags[] = {
	kSingleLaunchArgvOnlyFlags,
	kMultipleLaunchArgvOnlyFlags,
	kExclusiveLaunchArgvOnlyFlags,
	kSingleLaunchBackgroundFlags,
	kMultipleLaunchBackgroundFlags,
	kExclusiveLaunchBackgroundFlags,
	kSingleLaunchArgvOnlyBackgroundFlags,
	kMultipleLaunchArgvOnlyBackgroundFlags,
	kExclusiveLaunchArgvOnlyBackgroundFlags,
};

// Temporary files
const char* kTempDirRoot = "/tmp";
const char* kTempDir = "/tmp/obos-recent-tests";
const char* kTempSaveFile = "/tmp/obos-recent-tests/RosterSettingsTest";

const char* kTestType1 = "text/x-vnd.obos-recent-docs-test-type-1";
const char* kTestType2 = "text/x-vnd.obos-recent-docs-test-type-2";

const char* test_types[] = {
	kTestType1,
	kTestType2,
};

struct test_doc {
	const char *name;
	const char *type;
} test_docs[] = {
	{"first-file-of-type-1", kTestType1},
	{"second-file-of-type-1", kTestType1},
	{"first-file-of-type-2", kTestType2},
	{"second-file-of-type-2", kTestType2},
	{"untyped", NULL},
};

enum test_doc_index {
	kTestDocUntyped,
	kTestDoc1Type1,
	kTestDoc2Type1,
	kTestDoc1Type2,
	kTestDoc2Type2,
};

const char* test_folders[] = {
	"test-folder-1",
	"test-folder-2",
	"test-folder-3",
	"test-folder-4",
};

const char* test_sigs[] = {
	"application/x-vnd.obos-recent-tests-1",
	"imposter/this-is-not-an-app-sig-now-is-it?",
	"application/x-vnd.obos-recent-tests-3",
	"application/x-vnd.obos-recent-tests-app-sig-4",
	"application/x-vnd.obos-recent-tests-5",
	"application/x-vnd.obos-recent-tests-6",
	"application/x-vnd.obos-recent-tests-7",
	"application/x-vnd.obos-recent-tests-8",
};

class RosterGetRecentTest : public CppUnit::TestFixture {
	CPPUNIT_TEST_SUITE(RosterGetRecentTest);
	CPPUNIT_TEST(NullRefListAndNegativeCount_GetRecentApps_Succeeds);
	CPPUNIT_TEST(NullRefListAndZeroCount_GetRecentApps_Succeeds);
	CPPUNIT_TEST(NullRefListAndPositiveCount_GetRecentApps_Succeeds);
	CPPUNIT_TEST(ValidRefListAndNegativeCount_GetRecentApps_ReturnsEmpty);
	CPPUNIT_TEST(ValidRefListAndZeroCount_GetRecentApps_ReturnsEmpty);
	CPPUNIT_TEST(ValidRefListAndPositiveCount_GetRecentApps_ReturnsApp);
	CPPUNIT_TEST(EmptyAppFlags_GetRecentApps_DoesNotShowInList);
	CPPUNIT_TEST(NonQualifyingAppFlags_GetRecentApps_DoesNotShowInList);
	CPPUNIT_TEST(QualifyingAppFlags_GetRecentApps_ShowsInList);
	CPPUNIT_TEST(NullRefList_GetRecentDocuments_Succeeds);
	CPPUNIT_TEST(ZeroCount_GetRecentDocuments_ReturnsEmpty);
	CPPUNIT_TEST(NegativeCount_GetRecentDocuments_ReturnsEmpty);
	CPPUNIT_TEST(NullType_NullSignature_GetRecentDocuments_ReturnsAll);
	CPPUNIT_TEST(Type1_NullSignature_GetRecentDocuments_ReturnsMatchingType);
	CPPUNIT_TEST(Type2_NullSignature_GetRecentDocuments_ReturnsMatchingType);
	CPPUNIT_TEST(TypeList1_NullSignature_GetRecentDocuments_ReturnsMatchingType);
	CPPUNIT_TEST(TypeList2_NullSignature_GetRecentDocuments_ReturnsMatchingType);
	CPPUNIT_TEST(BothTypesList_NullSignature_GetRecentDocuments_ReturnsMatchingTypes);
	CPPUNIT_TEST(NullType_Signature1_GetRecentDocuments_ReturnsMatchingSignature);
	CPPUNIT_TEST(NullType_Signature2_GetRecentDocuments_ReturnsMatchingSignature);
	CPPUNIT_TEST(NullType_Signature3_GetRecentDocuments_ReturnsMatchingSignature);
	CPPUNIT_TEST(Type1_Signature1_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(Type1_Signature2_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(Type1_Signature3_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(Type2_Signature1_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(Type2_Signature2_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(Type2_Signature3_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(TypeList1_Signature1_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(TypeList1_Signature2_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(TypeList1_Signature3_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(TypeList2_Signature1_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(TypeList2_Signature2_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(TypeList2_Signature3_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(BothTypesList_Signature1_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(BothTypesList_Signature2_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(BothTypesList_Signature3_GetRecentDocuments_ReturnsMatching);
	CPPUNIT_TEST(DuplicateDocumentsDifferentSignatures_GetRecentDocuments_ReturnsMatchingDocuments);
	CPPUNIT_TEST(DuplicateDocuments_GetRecentDocuments_ReturnsUniqueDocumentsOnly);
	CPPUNIT_TEST(NullRefList_GetRecentFolders_Succeeds);
	CPPUNIT_TEST(NegativeCount_GetRecentFolders_ReturnsEmpty);
	CPPUNIT_TEST(ZeroCount_GetRecentFolders_ReturnsEmpty);
	CPPUNIT_TEST(NullAppSig_GetRecentFolders_ReturnsAllFolders);
	CPPUNIT_TEST(AppSig0_GetRecentFolders_ReturnsMatchingFolders);
	CPPUNIT_TEST(AppSig1_GetRecentFolders_ReturnsMatchingFolders);
	CPPUNIT_TEST(DuplicateFoldersDifferentSignatures_GetRecentFolders_ReturnsMatchingFolders);
	CPPUNIT_TEST(DuplicateFolders_GetRecentFolders_ReturnsUniqueFoldersOnly);
	CPPUNIT_TEST(RecentLists_Add_DocumentsFoldersAppsFound);
	CPPUNIT_TEST(RecentLists_Clear_ListsEmpty);
	CPPUNIT_TEST(RecentLists_SaveAndLoad_ListsRestored);
	CPPUNIT_TEST_SUITE_END();

	/*! \brief Verifies that the given BMessage has a \c "refs" field
		containing \a count B_REF_TYPE entries.

		\return
		- \c B_OK: The predicate is true
		- \c B_ERROR: The predicate is false
		- other error code: An error occured
	*/
	status_t _CheckRefCount(BMessage *refMsg, int32 count)
	{
		type_code type;
		int32 realCount;
		status_t err = refMsg ? B_OK : B_BAD_VALUE;

		if (!err)
			err = refMsg->GetInfo("refs", &type, &realCount);
		if (!err) {
			err = realCount == count ? B_OK : B_ERROR;
			if (!err)
				err = type == B_REF_TYPE ? B_OK : B_ERROR;
		} else if (err == B_NAME_NOT_FOUND && count == 0) {
			err = B_OK;
		}

		return err;
	}

	/*! \brief Sets or unsets \c BEOS:APP_SIG and \c BEOS:APP_FLAGS attributes for
		the given entry (which is assumed to be an application).

		\param app The entry to modify
		\param sig If \c non-NULL, the given signature should be written to the entry's
				\c BEOS:APP_SIG attribute. If \c NULL, said attribute should be
				removed if it exists.
		\param sig If \c non-NULL, the given flags should be written to the entry's
				\c BEOS:APP_FLAG attribute. If \c NULL, said attribute should be
				removed if it exists.
	*/
	status_t _SetTestAppAttributes(const entry_ref *app, const char *sig, const int32 *flags)
	{
		BNode node;
		attr_info info;
		status_t err = app ? B_OK : B_BAD_VALUE;

		// Open a node on the given app
		if (!err)
			err = node.SetTo(app);
		// Write/remove the appropriate attributes
		if (!err) {
			if (sig) {
				// Set the attribute
				ssize_t bytes = node.WriteAttr(kSigAttr, B_MIME_STRING_TYPE, 0, sig, strlen(sig)+1);
				if (bytes >= 0)
					err = bytes == (ssize_t)strlen(sig)+1 ? B_OK : B_FILE_ERROR;
				else
					err = bytes;
			} else {
				// See if the attribute exists and thus needs to be removed
				if (node.GetAttrInfo(kSigAttr, &info) == B_OK)
					err = node.RemoveAttr(kSigAttr);
			}
		}
		if (!err) {
			if (flags) {
				// Set the attribute
				ssize_t bytes = node.WriteAttr(kFlagsAttr, kFlagsType, 0, flags, sizeof(int32));
				if (bytes >= 0)
					err = bytes == sizeof(int32) ? B_OK : B_FILE_ERROR;
				else
					err = bytes;
			} else {
				// See if the attribute exists and thus needs to be removed
				if (node.GetAttrInfo(kFlagsAttr, &info) == B_OK)
					err = node.RemoveAttr(kFlagsAttr);
			}
		}
		return err;
	}

	/*! \brief Launches the given test app after first setting the application entry's
		\c BEOS:APP_FLAGS attribute as specified.

		See RecentAppsTestApp.h for more info on RecentAppsTestAppId, and see
		set_test_app_attributes() for more info on the nature of the \a flags argument.
	*/
	status_t _LaunchTestApp(RecentAppsTestAppId id, const int32 *flags)
	{
		entry_ref ref;
		status_t err = _GetTestAppRef(id, &ref);
		std::string sig;
		// Set the attributes
		if (!err) {
			err = _SetTestAppAttributes(&ref, kRecentAppsTestAppSigs[id], flags);
		}
		// Launch the app
		if (!err) {
			BRoster roster;
			err = roster.Launch(&ref);
	//		err = roster.Launch(kRecentAppsTestAppSigs[id]);
		}
		// Give it time to do its thing
		if (!err)
			snooze(250000);
		return err;
	}

	/*! \brief Returns an entry_ref for the given test app in \a ref.

		\param id The id of the app of interest
		\param ref Pointer to a pre-allocated \c entry_ref structure
				into which the result is set.
	*/
	status_t _GetTestAppRef(RecentAppsTestAppId id, entry_ref *ref)
	{
		const char *testDir = BTestShell::GlobalTestDir();
		BEntry entry;

		status_t err = ref ? B_OK : B_BAD_VALUE;
		if (!err)
			err = testDir ? B_OK : B_NAME_NOT_FOUND;
		if (!err) {
			char path[B_PATH_NAME_LENGTH];
			sprintf(path, "%s/%s%s", testDir, kRecentAppsTestAppFilenames[id],
	#if TEST_R5
			"_r5"
	#else
			""
	#endif
			);
			err = entry.SetTo(path);
		}
		if (!err)
			err = entry.GetRef(ref);
		return err;
	}

	/*! \brief Fetches an entry_ref for the given test document

		The file is assumed to reside in the directory specified
		by \c kTempDir.

		\param leafname the name of the file with no path information
		\param ref pointer to a pre-allocated entry_ref into which the
				result is stored
	*/
	status_t _GetTestRef(const char *leafname, entry_ref *ref)
	{
		BEntry entry;

		status_t err = leafname && ref ? B_OK : B_BAD_VALUE;
		if (!err) {
			char path[B_PATH_NAME_LENGTH];
			sprintf(path, "%s/%s", kTempDir, leafname);
			err = entry.SetTo(path);
		}
		if (!err)
			err = entry.GetRef(ref);
		return err;
	}

#ifndef TEST_R5
	void _PopulateRecentLists(entry_ref& doc1, entry_ref& doc2,
		entry_ref& folder1, entry_ref& folder2,
		entry_ref& app1, entry_ref& app2)
	{
		const char *appSig1 = kRecentAppsTestAppSigs[kQualifyingApp];
		const char *appSig2 = kRecentAppsTestAppSigs[kControlApp];
		BRoster roster;

		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[0].name, &doc1));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[1].name, &doc2));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[0], &folder1));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[1], &folder2));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestAppRef(kQualifyingApp, &app1));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestAppRef(kControlApp, &app2));
		CPPUNIT_ASSERT(_SetTestAppAttributes(&app1, kRecentAppsTestAppSigs[kQualifyingApp],
			&kMultipleLaunchFlags) == B_OK);
		CPPUNIT_ASSERT(_SetTestAppAttributes(&app2, kRecentAppsTestAppSigs[kControlApp],
			&kMultipleLaunchFlags) == B_OK);
		roster.AddToRecentDocuments(&doc1, test_sigs[0]);
		roster.AddToRecentDocuments(&doc2, test_sigs[1]);
		roster.AddToRecentFolders(&folder1, test_sigs[0]);
		roster.AddToRecentFolders(&folder2, test_sigs[1]);
		BRoster::Private(roster).AddToRecentApps(appSig1);
		BRoster::Private(roster).AddToRecentApps(appSig2);
	}
#endif

	void _SetupDuplicateFolders(entry_ref& folder1, entry_ref& folder2,
		entry_ref& folder3, entry_ref& folder4)
	{
		BRoster roster;
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[0], &folder1));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[1], &folder2));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[2], &folder3));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[3], &folder4));
		roster.AddToRecentFolders(&folder1, test_sigs[4]);
		roster.AddToRecentFolders(&folder2, test_sigs[5]);
		roster.AddToRecentFolders(&folder3, test_sigs[4]);
		roster.AddToRecentFolders(&folder4, test_sigs[5]);
		roster.AddToRecentFolders(&folder3, test_sigs[6]);
		roster.AddToRecentFolders(&folder4, test_sigs[7]);
	}

	void _SetupRecentFoldersBySig(entry_ref& folder1, entry_ref& folder2,
		entry_ref& folder3, entry_ref& folder4)
	{
		BRoster roster;
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[0], &folder1));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[1], &folder2));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[2], &folder3));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[3], &folder4));
		roster.AddToRecentFolders(&folder1, test_sigs[0]);
		roster.AddToRecentFolders(&folder2, test_sigs[1]);
		roster.AddToRecentFolders(&folder3, test_sigs[0]);
		roster.AddToRecentFolders(&folder4, test_sigs[1]);
	}

	void _SetupDuplicateDocuments(entry_ref& doc1, entry_ref& doc2,
		entry_ref& doc3, entry_ref& doc4)
	{
		BRoster roster;
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[0].name, &doc1));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[1].name, &doc2));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[2].name, &doc3));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[3].name, &doc4));
		roster.AddToRecentDocuments(&doc1, test_sigs[4]);
		roster.AddToRecentDocuments(&doc2, test_sigs[5]);
		roster.AddToRecentDocuments(&doc3, test_sigs[4]);
		roster.AddToRecentDocuments(&doc4, test_sigs[5]);
		roster.AddToRecentDocuments(&doc3, test_sigs[6]);
		roster.AddToRecentDocuments(&doc4, test_sigs[7]);
	}

	void _SetupRecentDocumentsByTypeAndSig(entry_ref& doc1, entry_ref& doc2,
		entry_ref& doc3, entry_ref& doc4, entry_ref& doc5)
	{
		// Add four entries with two different app sigs (note that
		// docs 0 & 1 and 2 & 3 have matching file types). Then
		// add an untyped entry with a totally different app sig.
		BRoster roster;
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[0].name, &doc1));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[1].name, &doc2));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[2].name, &doc3));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[3].name, &doc4));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_docs[4].name, &doc5));
		roster.AddToRecentDocuments(&doc1, test_sigs[0]);
		roster.AddToRecentDocuments(&doc2, test_sigs[1]);
		roster.AddToRecentDocuments(&doc3, test_sigs[0]);
		roster.AddToRecentDocuments(&doc4, test_sigs[1]);
		roster.AddToRecentDocuments(&doc5, test_sigs[2]);
	}

	void _CheckRecentDocuments(const char* fileType, const char* appSig,
		const entry_ref* expectedRefs, int32 expectedCount)
	{
		BRoster roster;
		BMessage msg;
		roster.GetRecentDocuments(&msg, 5, fileType, appSig);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, expectedCount));
		for (int32 i = 0; i < expectedCount; i++) {
			entry_ref ref;
			CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", i, &ref));
			CPPUNIT_ASSERT(ref == expectedRefs[i]);
		}
	}

	void _CheckRecentDocumentsTypeList(const char** fileTypes, int32 typeCount,
		const char* appSig, const entry_ref* expectedRefs, int32 expectedCount)
	{
		BRoster roster;
		BMessage msg;
		roster.GetRecentDocuments(&msg, 5, fileTypes, typeCount, appSig);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, expectedCount));
		for (int32 i = 0; i < expectedCount; i++) {
			entry_ref ref;
			CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", i, &ref));
			CPPUNIT_ASSERT(ref == expectedRefs[i]);
		}
	}

public:
	void setUp()
	{
		status_t err = B_OK;
		BDirectory tempDir;

		// Create our base folder for test entries
		if (!BEntry(kTempDir).Exists()) {
			BDirectory rootDir;
			err = rootDir.SetTo(kTempDirRoot);
			if (!err)
				err = rootDir.CreateDirectory(kTempDir, &tempDir);
			if (!err)
				err = tempDir.InitCheck();
			if (err) {
				printf("WARNING: Unable to create temp directory for BRoster::GetRecent*() tests, error "
					   "== 0x%lx. It's entirely possible that most of these tests will fail because "
					   "of this\n", err);
				return;
			}
		}

		// Create our test documents
		if (!err) {
			int count = sizeof(test_docs) / sizeof(test_doc);
			for (int i = 0; !err && i < count; i++) {
				BFile file;

				char filename[B_PATH_NAME_LENGTH];
				sprintf(filename, "%s/%s", kTempDir, test_docs[i].name);
				system((std::string("touch ") + filename).c_str());
				err = file.SetTo(filename, B_READ_WRITE);

				// For some reason, only the first CreateFile() call works with R5. None
				// work with Haiku...
				/*
				err = tempDir.CreateFile(test_docs[i].name, &file);
				if (!err)
					err = file.InitCheck();
				*/

				// Write its type (if necessary)
				if (!err && test_docs[i].type) {
					int len = strlen(test_docs[i].type)+1;
					ssize_t bytes = file.WriteAttr(kTypeAttr, B_MIME_STRING_TYPE, 0,
						test_docs[i].type, len);
					if (bytes >= 0)
						err = bytes == len ? B_OK : B_FILE_ERROR;
					else
						err = bytes;
				}
			}
		}

		// Create our test folders
		if (!err) {
			int count = sizeof(test_folders) / sizeof(char*);
			for (int i = 0; !err && i < count; i++) {
				char dirname[B_PATH_NAME_LENGTH];
				sprintf(dirname, "%s/%s", kTempDir, test_folders[i]);
				if (!BEntry(dirname).Exists())
					system((std::string("mkdir ") + dirname).c_str());
				/*
				err = tempDir.CreateDirectory(test_folders[i], NULL);
				if (err == B_FILE_EXISTS)
					err = B_OK;
				*/
			}
		}

		// Let the user know if we hit an error
		if (err) {
			printf("WARNING: Error encountered while creating test files and/or folders, error "
				   "code == 0x%lx. It's entirely possible that most or all of these tests will "
				   "fail now because of this\n", err);
		}
	}

	void tearDown()
	{
		// Remove the folder containing all of our test files
		if (BEntry(kTempDir).Exists())
			system((std::string("rm -rf ") + kTempDir).c_str());
	}
	/*
		void GetRecentApps(BMessage *refList, int32 maxCount)
		@case A1		refList is NULL; maxCount < 0
		@results		R5: crashes
						Haiku: should quietly do nothing.
	*/
	void NullRefListAndNegativeCount_GetRecentApps_Succeeds()
	{
	#if !TEST_R5
		BRoster roster;
		roster.GetRecentApps(NULL, -10);
	#endif
	}
	/*
		void GetRecentApps(BMessage *refList, int32 maxCount)
		@case A1		refList is NULL; maxCount == 0
		@results		R5: crashes
						Haiku: should quietly do nothing.
	*/
	void NullRefListAndZeroCount_GetRecentApps_Succeeds()
	{
	#if !TEST_R5
		BRoster roster;
		roster.GetRecentApps(NULL, 0);
	#endif
	}

	/*
		void GetRecentApps(BMessage *refList, int32 maxCount)
		@case A1		refList is NULL; maxCount > 0
		@results		R5: crashes
						Haiku: should quietly do nothing.
	*/
	void NullRefListAndPositiveCount_GetRecentApps_Succeeds()
	{
	#if !TEST_R5
		BRoster roster;
		roster.GetRecentApps(NULL, 10);
	#endif
	}

	/*
		void GetRecentApps(BMessage *refList, int32 maxCount)
		@case A1		refList is valid; maxCount < 0
		@results		Should return zero recent apps
	*/
	void ValidRefListAndNegativeCount_GetRecentApps_ReturnsEmpty()
	{
		BRoster roster;
		BMessage msg;
		CPPUNIT_ASSERT_EQUAL(B_OK, _LaunchTestApp(kControlApp, &kMultipleLaunchFlags));
		roster.GetRecentApps(&msg, -1);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 0));
	}

	/*
		void GetRecentApps(BMessage *refList, int32 maxCount)
		@case A1		refList is valid; maxCount == 0
		@results		Should return zero recent apps
	*/
	void ValidRefListAndZeroCount_GetRecentApps_ReturnsEmpty()
	{
		BRoster roster;
		BMessage msg;
		CPPUNIT_ASSERT_EQUAL(B_OK, _LaunchTestApp(kControlApp, &kMultipleLaunchFlags));
		roster.GetRecentApps(&msg, 0);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 0));
	}

	/*
		void GetRecentApps(BMessage *refList, int32 maxCount)
		@case A1		refList is valid; maxCount > 0
		@results		Should return maxCount apps
	*/
	void ValidRefListAndPositiveCount_GetRecentApps_ReturnsApp()
	{
		BRoster roster;
		BMessage msg;
		CPPUNIT_ASSERT_EQUAL(B_OK, _LaunchTestApp(kControlApp, &kMultipleLaunchFlags));
		roster.GetRecentApps(&msg, 1);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
	}

	/*
		void GetRecentApps(BMessage *refList, int32 maxCount)
		@case C1		Our control app is launched, followed by an application
						with no BEOS:APP_FLAGS attribute.
		@results		The latter application should *not* appear at the top
						of the recent apps list.
	*/
	void EmptyAppFlags_GetRecentApps_DoesNotShowInList()
	{
		BRoster roster;
		BMessage msg;
		entry_ref ref;
		entry_ref appRef1, appRef2;

		// Launch an app that *will* show up in the list
		CPPUNIT_ASSERT_EQUAL(B_OK, _LaunchTestApp(kControlApp, &kMultipleLaunchFlags));
		roster.GetRecentApps(&msg, 1);
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &ref));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestAppRef(kControlApp, &appRef1));
		CPPUNIT_ASSERT(appRef1 == ref);

		// Now launch an app with no app flags attribute that
		// therefore shouldn't show up in the list
		CPPUNIT_ASSERT_EQUAL(B_OK, _LaunchTestApp(kEmptyApp, NULL));
		msg.MakeEmpty();
		roster.GetRecentApps(&msg, 5);
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &ref));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestAppRef(kEmptyApp, &appRef2));
		CPPUNIT_ASSERT(appRef2 != ref);
		CPPUNIT_ASSERT(appRef1 == ref);
	}
	/*
		void GetRecentApps(BMessage *refList, int32 maxCount)
		@case C1		Our control app is launched, followed by an application
						with a non-qualifying BEOS:APP_FLAGS attribute.
		@results		The latter application should *not* appear at the top
						of the recent apps list.
	*/
	void NonQualifyingAppFlags_GetRecentApps_DoesNotShowInList()
	{
		uint count = sizeof(kNonQualifyingFlags) / sizeof(int32);
		for (uint i = 0; i < count; i++) {
			BRoster roster;
			BMessage msg;
			entry_ref ref1, ref2;
			entry_ref appRef1, appRef2;

			// Launch an app that *will* show up in the list
			CPPUNIT_ASSERT_EQUAL(B_OK, _LaunchTestApp(kControlApp, &kMultipleLaunchFlags));
			roster.GetRecentApps(&msg, 1);
			CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &ref1));
			CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestAppRef(kControlApp, &appRef1));
			CPPUNIT_ASSERT(appRef1 == ref1);

			// Now launch an app with a non-qualifying app flags attribute that
			// therefore shouldn't show up in the list
			CPPUNIT_ASSERT_EQUAL(B_OK, _LaunchTestApp(kNonQualifyingApp, &kNonQualifyingFlags[i]));
			msg.MakeEmpty();
			roster.GetRecentApps(&msg, 10);	// Ask for 10, as R5 doesn't always return as many as requested
			CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &ref1));
			CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &ref2));
			CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestAppRef(kNonQualifyingApp, &appRef2));
			CPPUNIT_ASSERT(appRef2 != ref1);
			CPPUNIT_ASSERT(appRef2 != ref2);
			CPPUNIT_ASSERT(appRef1 == ref1);
			CPPUNIT_ASSERT(appRef1 != ref2);
		}
	}

	/*
		void GetRecentApps(BMessage *refList, int32 maxCount)
		@case C3		Application with a non-qualifying BEOS:APP_FLAGS
						attribute is launched.
		@results		Said application should *not* appear at the top
						of the recent apps list.
	*/
	void QualifyingAppFlags_GetRecentApps_ShowsInList()
	{
		uint count = sizeof(kQualifyingFlags) / sizeof(int32);
		for (uint i = 0; i < count; i++) {
			BRoster roster;
			BMessage msg;
			entry_ref ref1, ref2;
			entry_ref appRef1, appRef2;

			// Launch an app that *will* show up in the list
			CPPUNIT_ASSERT_EQUAL(B_OK, _LaunchTestApp(kControlApp, &kMultipleLaunchFlags));
			roster.GetRecentApps(&msg, 1);
			CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &ref1));
			CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestAppRef(kControlApp, &appRef1));
			CPPUNIT_ASSERT(appRef1 == ref1);

			// Now launch an app with a qualifying app flags attribute that
			// therefore *should* show up in the list
			CPPUNIT_ASSERT_EQUAL(B_OK, _LaunchTestApp(kQualifyingApp, &kQualifyingFlags[i]));
			msg.MakeEmpty();
			roster.GetRecentApps(&msg, 5);
			CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &ref1));
			CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &ref2));
			CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestAppRef(kQualifyingApp, &appRef2));
			CPPUNIT_ASSERT(appRef2 == ref1);
			CPPUNIT_ASSERT(appRef2 != ref2);
			CPPUNIT_ASSERT(appRef1 != ref1);
			CPPUNIT_ASSERT(appRef1 == ref2);
		}
	}

	/*
		void GetRecentDocuments(BMessage *refList, int32 maxCount,
								const char *fileType, const char *appSig)
		@case 1			refList is NULL; all other params are valid
		@results		Should quietly do nothing.
	*/
	void NullRefList_GetRecentDocuments_Succeeds()
	{
	// R5 crashes if refList is NULL
	#if !TEST_R5
		BRoster roster;
		roster.GetRecentDocuments(NULL, 1);
		roster.GetRecentDocuments(NULL, 1, &test_types[0], 1, NULL);
	#endif
	}

	/*
		void GetRecentDocuments(BMessage *refList, int32 maxCount,
								const char *fileType, const char *appSig)
		@case 2			refList is non-NULL, maxCount is zero, fileType and
						appSig are NULL.
		@results		R5: Returns one recent document.
						Haiku: Returns an empty message
		@todo			test array overload
	*/
	void ZeroCount_GetRecentDocuments_ReturnsEmpty()
	{
		BRoster roster;
		BMessage msg;
		roster.GetRecentDocuments(&msg, 0);
	#if TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
	#else
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 0));
	#endif
	}

	/*
		void GetRecentDocuments(BMessage *refList, int32 maxCount,
								const char *fileType, const char *appSig)
		@case 3			refList is non-NULL, maxCount is negative, fileType and
						appSig are NULL.
		@results		R5: Returns one recent document.
						Haiku: Returns an empty message
		@todo			test array overload
	*/
	void NegativeCount_GetRecentDocuments_ReturnsEmpty()
	{
		BRoster roster;
		BMessage msg;
		roster.GetRecentDocuments(&msg, -1);
	#if TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
	#else
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 0));
	#endif
	}

	/*
		void GetRecentDocuments(BMessage *refList, int32 maxCount,
								const char *fileType, const char *appSig)
		@case 4			Four recent docs are added, with each pair having matching
						app sigs and each pair of docs with-non matching app sigs
						having matching file types. Get it?
		@results		When no app sig and a count of 4 is specified, the four folders
						in reverse order are returned.
						When the first app sig and a count of 4 is specified, the two
						folders that match that sig are returned.
						When the second app sig and a count of 4 is specified, the two
						folders that match that sig are returned.
	*/
	void NullType_NullSignature_GetRecentDocuments_ReturnsAll()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc5, doc4, doc3, doc2, doc1 };
		_CheckRecentDocuments(NULL, NULL, expected, 5);
	}

	void Type1_NullSignature_GetRecentDocuments_ReturnsMatchingType()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc2, doc1 };
		_CheckRecentDocuments(test_types[0], NULL, expected, 2);
	}

	void Type2_NullSignature_GetRecentDocuments_ReturnsMatchingType()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc3 };
		_CheckRecentDocuments(test_types[1], NULL, expected, 2);
	}

	void TypeList1_NullSignature_GetRecentDocuments_ReturnsMatchingType()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc2, doc1 };
		_CheckRecentDocumentsTypeList(&test_types[0], 1, NULL, expected, 2);
	}

	void TypeList2_NullSignature_GetRecentDocuments_ReturnsMatchingType()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc3 };
		_CheckRecentDocumentsTypeList(&test_types[1], 1, NULL, expected, 2);
	}

	void BothTypesList_NullSignature_GetRecentDocuments_ReturnsMatchingTypes()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc3, doc2, doc1 };
		_CheckRecentDocumentsTypeList(test_types, 2, NULL, expected, 4);
	}

	void NullType_Signature1_GetRecentDocuments_ReturnsMatchingSignature()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc3, doc1 };
		_CheckRecentDocuments(NULL, test_sigs[0], expected, 2);
	}

	void NullType_Signature2_GetRecentDocuments_ReturnsMatchingSignature()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc2 };
		_CheckRecentDocuments(NULL, test_sigs[1], expected, 2);
	}

	void NullType_Signature3_GetRecentDocuments_ReturnsMatchingSignature()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc5 };
		_CheckRecentDocuments(NULL, test_sigs[2], expected, 1);
	}

	void Type1_Signature1_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc3, doc2, doc1 };
		_CheckRecentDocuments(test_types[0], test_sigs[0], expected, 3);
	}

	void Type1_Signature2_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc2, doc1 };
		_CheckRecentDocuments(test_types[0], test_sigs[1], expected, 3);
	}

	void Type1_Signature3_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc5, doc2, doc1 };
		_CheckRecentDocuments(test_types[0], test_sigs[2], expected, 3);
	}

	void Type2_Signature1_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc3, doc1 };
		_CheckRecentDocuments(test_types[1], test_sigs[0], expected, 3);
	}

	void Type2_Signature2_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc3, doc2 };
		_CheckRecentDocuments(test_types[1], test_sigs[1], expected, 3);
	}

	void Type2_Signature3_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc5, doc4, doc3 };
		_CheckRecentDocuments(test_types[1], test_sigs[2], expected, 3);
	}

	void TypeList1_Signature1_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc3, doc2, doc1 };
		_CheckRecentDocumentsTypeList(&test_types[0], 1, test_sigs[0], expected, 3);
	}

	void TypeList1_Signature2_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc2, doc1 };
		_CheckRecentDocumentsTypeList(&test_types[0], 1, test_sigs[1], expected, 3);
	}

	void TypeList1_Signature3_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc5, doc2, doc1 };
		_CheckRecentDocumentsTypeList(&test_types[0], 1, test_sigs[2], expected, 3);
	}

	void TypeList2_Signature1_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc3, doc1 };
		_CheckRecentDocumentsTypeList(&test_types[1], 1, test_sigs[0], expected, 3);
	}

	void TypeList2_Signature2_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc3, doc2 };
		_CheckRecentDocumentsTypeList(&test_types[1], 1, test_sigs[1], expected, 3);
	}

	void TypeList2_Signature3_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc5, doc4, doc3 };
		_CheckRecentDocumentsTypeList(&test_types[1], 1, test_sigs[2], expected, 3);
	}

	void BothTypesList_Signature1_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc3, doc2, doc1 };
		_CheckRecentDocumentsTypeList(test_types, 2, test_sigs[0], expected, 4);
	}

	void BothTypesList_Signature2_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc4, doc3, doc2, doc1 };
		_CheckRecentDocumentsTypeList(test_types, 2, test_sigs[1], expected, 4);
	}

	void BothTypesList_Signature3_GetRecentDocuments_ReturnsMatching()
	{
		entry_ref doc1, doc2, doc3, doc4, doc5;
		_SetupRecentDocumentsByTypeAndSig(doc1, doc2, doc3, doc4, doc5);
		entry_ref expected[] = { doc5, doc4, doc3, doc2, doc1 };
		_CheckRecentDocumentsTypeList(test_types, 2, test_sigs[2], expected, 5);
	}

	/*
		void GetRecentDocuments(BMessage *refList, int32 maxCount,
								const char *fileType, const char *appSig)
		@case 5			Six recent folders are added, two of which are duplicates
						under different app sigs. 
		@results		A request for the four duplicates should return the
						four non-duplicates.
		@todo			test array overload
	*/
	void DuplicateDocumentsDifferentSignatures_GetRecentDocuments_ReturnsMatchingDocuments()
	{
		entry_ref doc1, doc2, doc3, doc4;
		entry_ref recent1;
		BRoster roster;
		BMessage msg;

		_SetupDuplicateDocuments(doc1, doc2, doc3, doc4);
	
		roster.GetRecentDocuments(&msg, 1, NULL, test_sigs[7]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == doc4);

		msg.MakeEmpty();
		roster.GetRecentDocuments(&msg, 1, NULL, test_sigs[6]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == doc3);

		msg.MakeEmpty();
		roster.GetRecentDocuments(&msg, 1, NULL, test_sigs[5]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == doc4);

		msg.MakeEmpty();
		roster.GetRecentDocuments(&msg, 1, NULL, test_sigs[4]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == doc3);
	}

	void DuplicateDocuments_GetRecentDocuments_ReturnsUniqueDocumentsOnly()
	{
		entry_ref doc1, doc2, doc3, doc4;
		entry_ref recent1, recent2, recent3, recent4;
		BRoster roster;
		BMessage msg;

		_SetupDuplicateDocuments(doc1, doc2, doc3, doc4);

		roster.GetRecentDocuments(&msg, 4);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 4));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 2, &recent3));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 3, &recent4));
		CPPUNIT_ASSERT(recent1 == doc4);
		CPPUNIT_ASSERT(recent2 == doc3);
		CPPUNIT_ASSERT(recent3 == doc2);
		CPPUNIT_ASSERT(recent4 == doc1);
	}

	/*
		void GetRecentFolders(BMessage *refList, int32 maxCount, const char *appSig)
		@case 1			refList is NULL; maxCount is valid, appSig is NULL.
		@results		Should quietly do nothing.
	*/
	void NullRefList_GetRecentFolders_Succeeds()
	{
	// R5 crashes if refList is NULL
	#if !TEST_R5
		BRoster roster;
		roster.GetRecentFolders(NULL, 1);
	#endif
	}

	/*
		void GetRecentFolders(BMessage *refList, int32 maxCount, const char *appSig)
		@case 2		refList is valid, maxCount is negative, appSig is NULL.
		@results		R5: Returns one recent document.
						Haiku: Returns an empty message
	*/
	void NegativeCount_GetRecentFolders_ReturnsEmpty()
	{
		entry_ref folder1, folder2;
		entry_ref recent1, recent2;
		BRoster roster;
		BMessage msg;

		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[0], &folder1));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[1], &folder2));
		roster.AddToRecentFolders(&folder1, NULL);
		roster.GetRecentFolders(&msg, -1);
	#ifdef TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == folder1);
	#else
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 0));
	#endif
	}

	/*
		void GetRecentFolders(BMessage *refList, int32 maxCount, const char *appSig)
		@case 3			refList is valid, maxCount is zero, appSig is NULL.
		@results		R5: Returns one recent document.
						Haiku: Returns an empty message
	*/
	void ZeroCount_GetRecentFolders_ReturnsEmpty()
	{
		entry_ref folder1, folder2;
		entry_ref recent1, recent2;
		BRoster roster;
		BMessage msg;

		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[0], &folder1));
		CPPUNIT_ASSERT_EQUAL(B_OK, _GetTestRef(test_folders[1], &folder2));
		roster.AddToRecentFolders(&folder1, NULL);
		roster.GetRecentFolders(&msg, 0);
	#ifdef TEST_R5
		CPPUNIT_ASSERT_EQUAL(B_OK, check_ref_count(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == folder1);
	#else
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 0));
	#endif
	}

	/*
		void GetRecentFolders(BMessage *refList, int32 maxCount, const char *appSig)
		@case 4			Four recent folders are added, with each pair having matching
						app sigs. 
		@results		When no app sig and a count of 4 is specified, the four folders
						in reverse order are returned.
						When the first app sig and a count of 4 is specified, the two
						folders that match that sig are returned.
						When the second app sig and a count of 4 is specified, the two
						folders that match that sig are returned.
	*/
	void NullAppSig_GetRecentFolders_ReturnsAllFolders()
	{
		entry_ref folder1, folder2, folder3, folder4;
		entry_ref recent1, recent2, recent3, recent4;
		BRoster roster;
		BMessage msg;

		_SetupRecentFoldersBySig(folder1, folder2, folder3, folder4);

		roster.GetRecentFolders(&msg, 4, NULL);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 4));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 2, &recent3));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 3, &recent4));
		CPPUNIT_ASSERT(recent1 == folder4);
		CPPUNIT_ASSERT(recent2 == folder3);
		CPPUNIT_ASSERT(recent3 == folder2);
		CPPUNIT_ASSERT(recent4 == folder1);
	}

	void AppSig0_GetRecentFolders_ReturnsMatchingFolders()
	{
		entry_ref folder1, folder2, folder3, folder4;
		entry_ref recent1, recent2;
		BRoster roster;
		BMessage msg;

		_SetupRecentFoldersBySig(folder1, folder2, folder3, folder4);

		roster.GetRecentFolders(&msg, 4, test_sigs[0]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 2));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT(recent1 == folder3);
		CPPUNIT_ASSERT(recent2 == folder1);
	}

	void AppSig1_GetRecentFolders_ReturnsMatchingFolders()
	{
		entry_ref folder1, folder2, folder3, folder4;
		entry_ref recent1, recent2;
		BRoster roster;
		BMessage msg;

		_SetupRecentFoldersBySig(folder1, folder2, folder3, folder4);

		roster.GetRecentFolders(&msg, 4, test_sigs[1]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 2));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT(recent1 == folder4);
		CPPUNIT_ASSERT(recent2 == folder2);
	}


	/*
		void GetRecentFolders(BMessage *refList, int32 maxCount, const char *appSig)
		@case 5			Six recent folders are added, two of which are duplicates
						under different app sigs. 
		@results		A request for the four duplicates should return the
						four non-duplicates.
	*/
	void DuplicateFoldersDifferentSignatures_GetRecentFolders_ReturnsMatchingFolders()
	{
		entry_ref folder1, folder2, folder3, folder4;
		entry_ref recent1;
		BRoster roster;
		BMessage msg;

		_SetupDuplicateFolders(folder1, folder2, folder3, folder4);

		roster.GetRecentFolders(&msg, 1, test_sigs[7]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == folder4);

		msg.MakeEmpty();
		roster.GetRecentFolders(&msg, 1, test_sigs[6]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == folder3);

		msg.MakeEmpty();
		roster.GetRecentFolders(&msg, 1, test_sigs[5]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == folder4);

		msg.MakeEmpty();
		roster.GetRecentFolders(&msg, 1, test_sigs[4]);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT(recent1 == folder3);
	}

	void DuplicateFolders_GetRecentFolders_ReturnsUniqueFoldersOnly()
	{
		entry_ref folder1, folder2, folder3, folder4;
		entry_ref recent1, recent2, recent3, recent4;
		BRoster roster;
		BMessage msg;

		_SetupDuplicateFolders(folder1, folder2, folder3, folder4);

		roster.GetRecentFolders(&msg, 4, NULL);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 4));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 2, &recent3));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 3, &recent4));
		CPPUNIT_ASSERT(recent1 == folder4);
		CPPUNIT_ASSERT(recent2 == folder3);
		CPPUNIT_ASSERT(recent3 == folder2);
		CPPUNIT_ASSERT(recent4 == folder1);
	}

	void RecentLists_Add_DocumentsFoldersAppsFound()
	{
#ifdef TEST_R5
		Outputf("(no tests actually performed for R5 version)\n");
#else
		entry_ref doc1, doc2;
		entry_ref folder1, folder2;
		entry_ref app1, app2;
		entry_ref recent1, recent2;
		BRoster roster;
		BMessage msg;

		_PopulateRecentLists(doc1, doc2, folder1, folder2, app1, app2);

		roster.GetRecentDocuments(&msg, 2);
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT(recent1 == doc2);
		CPPUNIT_ASSERT(recent2 == doc1);

		msg.MakeEmpty();
		roster.GetRecentFolders(&msg, 2);
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT(recent1 == folder2);
		CPPUNIT_ASSERT(recent2 == folder1);

		msg.MakeEmpty();
		roster.GetRecentApps(&msg, 2);
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT(recent1 == app2);
		CPPUNIT_ASSERT(recent2 == app1);
#endif
	}

	void RecentLists_Clear_ListsEmpty()
	{
#ifdef TEST_R5
		Outputf("(no tests actually performed for R5 version)\n");
#else
		entry_ref doc1, doc2;
		entry_ref folder1, folder2;
		entry_ref app1, app2;
		BRoster roster;
		BMessage msg;

		_PopulateRecentLists(doc1, doc2, folder1, folder2, app1, app2);
		BRoster::Private(roster).ClearRecentDocuments();
		BRoster::Private(roster).ClearRecentFolders();
		BRoster::Private(roster).ClearRecentApps();

		roster.GetRecentDocuments(&msg, 2);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 0));

		msg.MakeEmpty();
		roster.GetRecentFolders(&msg, 2);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 0));

		msg.MakeEmpty();
		roster.GetRecentApps(&msg, 2);
		CPPUNIT_ASSERT_EQUAL(B_OK, _CheckRefCount(&msg, 0));
#endif
	}

	void RecentLists_SaveAndLoad_ListsRestored()
	{
#ifdef TEST_R5
		Outputf("(no tests actually performed for R5 version)\n");
#else
		entry_ref doc1, doc2;
		entry_ref folder1, folder2;
		entry_ref app1, app2;
		entry_ref recent1, recent2;
		BRoster roster;
		BMessage msg;

		_PopulateRecentLists(doc1, doc2, folder1, folder2, app1, app2);

		BRoster::Private(roster).SaveRecentLists(kTempSaveFile);
		BRoster::Private(roster).ClearRecentDocuments();
		BRoster::Private(roster).ClearRecentFolders();
		BRoster::Private(roster).ClearRecentApps();

		BRoster::Private(roster).LoadRecentLists(kTempSaveFile);

		roster.GetRecentDocuments(&msg, 2);
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT(recent1 == doc2);
		CPPUNIT_ASSERT(recent2 == doc1);

		msg.MakeEmpty();
		roster.GetRecentFolders(&msg, 2);
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT(recent1 == folder2);
		CPPUNIT_ASSERT(recent2 == folder1);

		msg.MakeEmpty();
		roster.GetRecentApps(&msg, 2);
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 0, &recent1));
		CPPUNIT_ASSERT_EQUAL(B_OK, msg.FindRef("refs", 1, &recent2));
		CPPUNIT_ASSERT(recent1 == app2);
		CPPUNIT_ASSERT(recent2 == app1);
#endif
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterGetRecentTest, getTestSuiteName());
