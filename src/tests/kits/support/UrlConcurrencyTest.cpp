/*
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include <Url.h>

#include <TestSuiteAddon.h>
#include <ThreadedTestCaller.h>
#include <ThreadedTestCase.h>
#include <cppunit/TestFixture.h>
#include <cppunit/TestSuite.h>
#include <cppunit/extensions/HelperMacros.h>


class UrlConcurrencyTest : public BThreadedTestCase {
private:
	BUrl*	fUrl;
public:
	static CppUnit::Test *suite(void);
	void TestThreadRead(void);
	void TestThreadWrite(void);
	virtual void setUp(void);
	virtual void tearDown(void);
	UrlConcurrencyTest(std::string);
	virtual ~UrlConcurrencyTest();
};


/*
 *  Method: UrlConcurrencyTest::UrlConcurrencyTest()
 *   Descr: This method is the only constructor for the UrlConcurrencyTest
 *          class.
 */
UrlConcurrencyTest::UrlConcurrencyTest(std::string name)
	:
	BThreadedTestCase(name)
{
}


/*
 *  Method: UrlConcurrencyTest::~UrlConcurrencyTest()
 *   Descr: This method is the destructor for the UrlConcurrencyTest class.
 */
UrlConcurrencyTest::~UrlConcurrencyTest()
{
}


/*
 *  Method:  UrlConcurrencyTest::setUp()
 *   Descr:  This method creates a BUrl instance to perform
 *           tests on.
 */
void
UrlConcurrencyTest::setUp()
{
	fUrl = new BUrl("http://user:password@example.com:8080/path?query=value#fragment", true);
}


/*
 *  Method:  UrlConcurrencyTest::tearDown()
 *   Descr:  This method cleans up the BUrl instance which was tested.
 */
void
UrlConcurrencyTest::tearDown()
{
	delete fUrl;
}


static int32 sSync1 = -1;
static int32 sSync2 = 0;


/*
 *  Method:  UrlConcurrencyTest::TestThreadRead()
 *   Descr:  This method checks the BUrl instance can be change consistently.
 */
void
UrlConcurrencyTest::TestThreadRead()
{
	for (int32 i = 0; i < 1000; i++) {
		while (atomic_get(&sSync1) < i)
			;
		BString host = fUrl->Host();
		BString path = fUrl->Path();
		BString protocol = fUrl->Protocol();
		BString url = fUrl->UrlString();
		CPPUNIT_ASSERT(host == "example.com");
		CPPUNIT_ASSERT(protocol == "http");
		CPPUNIT_ASSERT(path == "/path");
		CPPUNIT_ASSERT(url.Length() > 0);
		atomic_add(&sSync2, 1);
	}
}


/*
 *  Method:  UrlConcurrencyTest::TestThreadWrite()
 *   Descr:  This method checks the BUrl instance can be change consistently.
 */
void
UrlConcurrencyTest::TestThreadWrite()
{
	for (int32 i = 0; i < 1000; i++) {
		fUrl->SetHost("example.com");
		fUrl->SetPath("/path");
		fUrl->SetProtocol("http");

		atomic_set(&sSync2, 0);
		atomic_set(&sSync1, i);
		while (atomic_get(&sSync2) != 3)
			;
	}
}


/*
 *  Method:  UrlConcurrencyTest::suite()
 *   Descr:  This static member function returns a test caller for performing
 *           the "UrlConcurrencyTest" test.  The test caller
 *           is created as a ThreadedTestCaller with threae independent threads.
 */
CppUnit::Test*
UrlConcurrencyTest::suite()
{
	typedef BThreadedTestCaller<UrlConcurrencyTest> UrlConcurrencyTestCaller;

	UrlConcurrencyTest* theTest = new UrlConcurrencyTest("");
	UrlConcurrencyTestCaller* threadedTest
		= new UrlConcurrencyTestCaller("BUrl::Concurrency Test", theTest);
	threadedTest->addThread("A", &UrlConcurrencyTest::TestThreadRead);
	threadedTest->addThread("B", &UrlConcurrencyTest::TestThreadRead);
	threadedTest->addThread("C", &UrlConcurrencyTest::TestThreadRead);
	threadedTest->addThread("D", &UrlConcurrencyTest::TestThreadWrite);
	return threadedTest;
}


CPPUNIT_TEST_SUITE_NAMED_REGISTRATION(UrlConcurrencyTest, getTestSuiteName());
