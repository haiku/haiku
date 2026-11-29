/*
 * Copyright 2002-2024, Haiku.
 * Distributed under the terms of the MIT License.
 */


#include <Handler.h>
#include <List.h>
#include <Looper.h>
#include <Message.h>
#include <OS.h>
#include <Roster.h>
#include <String.h>

#include <TestSuiteAddon.h>
#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>

#include "AppRunner.h"


class RosterGetAppListTest : public CppUnit::TestFixture {
	CPPUNIT_TEST_SUITE(RosterGetAppListTest);
	CPPUNIT_TEST(NullList_GetAppList_ReturnsAll);
	CPPUNIT_TEST(ListWithDummyEntries_GetAppList_AppendsToList);
	CPPUNIT_TEST(NullArgs_GetAppListBySignature_ReturnsExpected);
	CPPUNIT_TEST(NoRunningApps_GetAppListBySignature_ReturnsExpected);
	CPPUNIT_TEST(AppsRunning_GetAppListBySignature_ReturnsExpected);
	CPPUNIT_TEST_SUITE_END();

	bool _ContainsList(const BList &a, const BList &b)
	{
		int32 bCount = b.CountItems();
		bool contains = true;
		for (int32 i = 0; contains && i < bCount; i++)
			contains = a.HasItem(b.ItemAt(i));
		return contains;
	}

	void _CheckList(const BList &toCheck, const BList &base,
			const BList &extendedBase, const BList &expected)
	{
		// toCheck and extendedBase must have prefix base
		int32 baseCount = base.CountItems();
		for (int32 i = 0; i < baseCount; i++) {
			CPPUNIT_ASSERT(base.ItemAt(i) == toCheck.ItemAt(i));
			CPPUNIT_ASSERT(base.ItemAt(i) == extendedBase.ItemAt(i));
		}
		// toCheck must have correct size
		int32 toCheckCount = toCheck.CountItems();
		int32 extendedBaseCount = extendedBase.CountItems();
		int32 expectedCount = expected.CountItems();
		CPPUNIT_ASSERT(toCheckCount == extendedBaseCount + expectedCount);
		// toCheck must contain all elements of extendedBase and expected
		// (arbitrary order)
		BList list(extendedBase);
		list.AddList((BList*)&expected);
		CPPUNIT_ASSERT(_ContainsList(toCheck, list));
		CPPUNIT_ASSERT(_ContainsList(list, toCheck));
	}

	void _CheckList(const BList &toCheck, const BList &base, const BList &expected)
	{
		_CheckList(toCheck, base, base, expected);
	}

	void _CheckList(const BList &toCheck, const BList &expected)
	{
		BList base;
		_CheckList(toCheck, base, expected);
	}


public:
	void NullList_GetAppList_ReturnsAll()
	{
	#ifndef TEST_R5
		BRoster roster;
		roster.GetAppList(NULL);
	#endif
	}

	void ListWithDummyEntries_GetAppList_AppendsToList()
	{
		// create a list with some dummy entries
		BList list;
		list.AddItem((void*)-7);
		list.AddItem((void*)-42);
		// get a list of running applications for reference
		BRoster roster;
		BList list1(list);
		roster.GetAppList(&list1);
		// run some apps
		AppRunner runner1(true);
		AppRunner runner2(true);
		AppRunner runner3(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner1.Run("AppRunTestApp1"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner2.Run("AppRunTestApp2"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner3.Run("BMessengerTestApp1"));
		BList expectedApps;
		expectedApps.AddItem((void*)runner1.Team());
		expectedApps.AddItem((void*)runner2.Team());
		expectedApps.AddItem((void*)runner3.Team());
		// get a new app list and check it
		BList list2(list);
		roster.GetAppList(&list2);
		_CheckList(list2, list, list1, expectedApps);
		// quit app 1
		runner1.WaitFor(true);
		expectedApps.RemoveItem((void*)runner1.Team());
		BList list3(list);
		roster.GetAppList(&list3);
		_CheckList(list3, list, list1, expectedApps);
		// quit app 2
		runner2.WaitFor(true);
		expectedApps.RemoveItem((void*)runner2.Team());
		BList list4(list);
		roster.GetAppList(&list4);
		_CheckList(list4, list, list1, expectedApps);
		// quit app 3
		runner3.WaitFor(true);
		expectedApps.RemoveItem((void*)runner3.Team());
		BList list5(list);
		roster.GetAppList(&list5);
		_CheckList(list5, list, list1, expectedApps);
	}
	/*
		void GetAppList(const char *signature, BList *teamIDList) const
		@case 1			signature or teamIDList are NULL
		@results		Should do nothing/should not modify teamIDList.
	*/
	void NullArgs_GetAppListBySignature_ReturnsExpected()
	{
	#ifndef TEST_R5
		const char *signature = "application/x-vnd.obos-app-run-testapp1";
		// create a list with some dummy entries
		BList emptyList;
		BList list;
		list.AddItem((void*)-7);
		list.AddItem((void*)-42);
		// NULL signature and list
		BRoster roster;
		roster.GetAppList(NULL, NULL);
		// NULL signature
		BList list1(list);
		roster.GetAppList(NULL, &list1);
		_CheckList(list1, list, list, emptyList);
		// NULL list
		AppRunner runner(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner.Run("AppRunTestApp1"));
		roster.GetAppList(signature, NULL);
		runner.WaitFor(true);
	#endif
	}
	/*
		void GetAppList(const char *signature, BList *teamIDList) const
		@case 2			teamIDList is not NULL and not empty, signature is not
						NULL, but no app with this signature is running
		@results		Should not modify teamIDList.
	*/
	void NoRunningApps_GetAppListBySignature_ReturnsExpected()
	{
		const char *signature = "application/x-vnd.obos-does-not-exist";
		// create a list with some dummy entries
		BList list;
		list.AddItem((void*)-7);
		list.AddItem((void*)-42);
		// get a list of running applications for reference
		BRoster roster;
		BList list1(list);
		roster.GetAppList(signature, &list1);
		// run some apps
		AppRunner runner1(true);
		AppRunner runner2(true);
		AppRunner runner3(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner1.Run("AppRunTestApp1"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner2.Run("AppRunTestApp2"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner3.Run("BMessengerTestApp1"));
		BList expectedApps;
		// get a new app list and check it
		BList list2(list);
		roster.GetAppList(signature, &list2);
		_CheckList(list2, list, list1, expectedApps);
		// quit app 1
		runner1.WaitFor(true);
		BList list3(list);
		roster.GetAppList(signature, &list3);
		_CheckList(list3, list, list1, expectedApps);
		// quit app 2
		runner2.WaitFor(true);
		BList list4(list);
		roster.GetAppList(signature, &list4);
		_CheckList(list4, list, list1, expectedApps);
		// quit app 3
		runner3.WaitFor(true);
		BList list5(list);
		roster.GetAppList(signature, &list5);
		_CheckList(list5, list, list1, expectedApps);
	}

	/*
		void GetAppList(const char *signature, BList *teamIDList) const
		@case 3			teamIDList is not NULL and not empty, signature is not
						NULL and app(s) with this signature is (are) running
		@results		Should append the team IDs of all running apps with the
						supplied signature to teamIDList.
	*/
	void AppsRunning_GetAppListBySignature_ReturnsExpected()
	{
		const char *signature = "application/x-vnd.obos-app-run-testapp1";
		// create a list with some dummy entries
		BList list;
		list.AddItem((void*)-7);
		list.AddItem((void*)-42);
		// get a list of running applications for reference
		BRoster roster;
		BList list1(list);
		roster.GetAppList(signature, &list1);
		_CheckList(list1, list);
		// run some apps
		AppRunner runner1(true);
		AppRunner runner2(true);
		AppRunner runner3(true);
		CPPUNIT_ASSERT_EQUAL(B_OK, runner1.Run("AppRunTestApp1"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner2.Run("AppRunTestApp2"));
		CPPUNIT_ASSERT_EQUAL(B_OK, runner3.Run("BMessengerTestApp1"));
		BList expectedApps;
		expectedApps.AddItem((void*)runner1.Team());
		expectedApps.AddItem((void*)runner2.Team());
		// get a new app list and check it
		BList list2(list);
		roster.GetAppList(signature, &list2);
		_CheckList(list2, list, expectedApps);
		// quit app 1
		runner1.WaitFor(true);
		expectedApps.RemoveItem((void*)runner1.Team());
		BList list3(list);
		roster.GetAppList(signature, &list3);
		_CheckList(list3, list, expectedApps);
		// quit app 2
		runner2.WaitFor(true);
		expectedApps.RemoveItem((void*)runner2.Team());
		BList list4(list);
		roster.GetAppList(signature, &list4);
		_CheckList(list4, list, expectedApps);
		// quit app 3
		runner3.WaitFor(true);
		BList list5(list);
		roster.GetAppList(signature, &list5);
		_CheckList(list5, list, expectedApps);
	}
};


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(RosterGetAppListTest, getTestSuiteName());
