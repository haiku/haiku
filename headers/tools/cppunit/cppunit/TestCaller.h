#ifndef CPPUNIT_TESTCALLER_H    // -*- C++ -*-
#define CPPUNIT_TESTCALLER_H

#include <cppunit/Exception.h>
#include <cppunit/TestCase.h>

#if __cplusplus >= 201103L
#include <functional>
#else
#include <memory>
#endif

#if defined(CPPUNIT_USE_TYPEINFO_NAME)
#  include <cppunit/extensions/TypeInfoHelper.h>
#endif


CPPUNIT_NS_BEGIN

#if __cplusplus >= 201103L
#define CPPUNIT_INTERNAL_FUNC_MEMBER_TYPE std::function<void()>
#define CPPUNIT_INTERNAL_FUNC_PARAM_TYPE std::function<void()>
#define CPPUNIT_INTERNAL_BIND(a, b) std::bind(a, b)
#define CPPUNIT_INTERNAL_CALL(x) x()
#else
// std::function polyfill
struct function_base
{
  virtual ~function_base() {}
  virtual void operator()() = 0;
};

template<typename Fixture>
struct function_0_param : public function_base {
  typedef void (Fixture::*TestMethod)();

  function_0_param(Fixture *fixture, TestMethod test) {
    m_test = test;
    m_fixture = fixture;
  }
  void operator()() {
    (m_fixture->*m_test)();
  }
  Fixture* m_fixture;
  TestMethod m_test;
};

template<typename Fixture, typename T>
struct function_1_param : public function_base {
  typedef void (Fixture::*TestMethod)(T);

  function_1_param(Fixture *fixture, TestMethod test, T value) {
    m_test = test;
    m_fixture = fixture;
    m_value = value;
  }
  void operator()() {
    (m_fixture->*m_test)(m_value);
  }
  T m_value;
  Fixture* m_fixture;
  TestMethod m_test;
};

template<typename Fixture>
function_base*
bind_gcc2(void(Fixture::*test)(), Fixture* fixture) {
  return new function_0_param<Fixture>(fixture, test);
}

template<typename Fixture, typename T>
function_base*
bind_gcc2(void(Fixture::*test)(T), Fixture* fixture, T value) {
  return new function_1_param<Fixture, T>(fixture, test, value);
}

#define CPPUNIT_INTERNAL_FUNC_MEMBER_TYPE std::auto_ptr<function_base>
#define CPPUNIT_INTERNAL_FUNC_PARAM_TYPE function_base*
#define CPPUNIT_INTERNAL_BIND(a, b) bind_gcc2(a, b)
#define CPPUNIT_INTERNAL_CALL(x) (*x)()
#endif


#if 1
/*! \brief Marker class indicating that no exception is expected by TestCaller.
 * This class is an implementation detail. You should never use this class directly.
 */
class CPPUNIT_API NoExceptionExpected
{
private:
  //! Prevent class instantiation.
  NoExceptionExpected();
};


/*! \brief (Implementation) Traits used by TestCaller to expect an exception.
 *
 * This class is an implementation detail. You should never use this class directly.
 */
template<class ExceptionType>
struct ExpectedExceptionTraits
{
  static void expectedException()
  {
#if defined(CPPUNIT_USE_TYPEINFO_NAME)
    throw Exception( Message(
                         "expected exception not thrown",
                         "Expected exception type: " + 
                           TypeInfoHelper::getClassName( typeid( ExceptionType ) ) ) );
#else
    throw Exception( "expected exception not thrown" );
#endif
  }
};


/*! \brief (Implementation) Traits specialization used by TestCaller to 
 * expect no exception.
 *
 * This class is an implementation detail. You should never use this class directly.
 */
template<>
struct ExpectedExceptionTraits<NoExceptionExpected>
{
  static void expectedException()
  {
  }
};


#endif

//*** FIXME: rework this when class Fixture is implemented. ***//


/*! \brief Generate a test case from a fixture method.
 * \ingroup WritingTestFixture
 *
 * A test caller provides access to a test case method 
 * on a test fixture class.  Test callers are useful when 
 * you want to run an individual test or add it to a 
 * suite.
 * Test Callers invoke only one Test (i.e. test method) on one 
 * Fixture of a TestFixture.
 * 
 * Here is an example:
 * \code
 * class MathTest : public CppUnit::TestFixture {
 *         ...
 *     public:
 *         void         setUp();
 *         void         tearDown();
 *
 *         void         testAdd();
 *         void         testSubtract();
 * };
 *
 * CppUnit::Test *MathTest::suite() {
 *     CppUnit::TestSuite *suite = new CppUnit::TestSuite;
 *
 *     suite->addTest( new CppUnit::TestCaller<MathTest>( "testAdd", testAdd ) );
 *     return suite;
 * }
 * \endcode
 *
 * You can use a TestCaller to bind any test method on a TestFixture
 * class, as long as it accepts void and returns void.
 * 
 * \see TestCase
 */

template <class Fixture>
class TestCaller : public TestCase
{ 
  typedef void (Fixture::*TestMethod)();
    
public:
  /*!
   * Constructor for TestCaller. This constructor builds a new Fixture
   * instance owned by the TestCaller.
   * \param name name of this TestCaller
   * \param test the method this TestCaller calls in runTest()
   */
  TestCaller( std::string name, TestMethod test ) :
	    TestCase( name ), 
	    m_ownFixture( true ),
	    m_fixture( new Fixture() ),
	    m_test_function( CPPUNIT_INTERNAL_BIND(test, m_fixture) )
  {
  }

  /*!
   * Constructor for TestCaller. 
   * This constructor does not create a new Fixture instance but accepts
   * an existing one as parameter. The TestCaller will not own the
   * Fixture object.
   * \param name name of this TestCaller
   * \param test the method this TestCaller calls in runTest()
   * \param fixture the Fixture to invoke the test method on.
   */
  TestCaller(std::string name, TestMethod test, Fixture& fixture) :
	    TestCase( name ), 
	    m_ownFixture( false ),
	    m_fixture( &fixture ),
	    m_test_function( CPPUNIT_INTERNAL_BIND(test, &fixture) )
  {
  }
    
  /*!
   * Constructor for TestCaller. 
   * This constructor does not create a new Fixture instance but accepts
   * an existing one as parameter. The TestCaller will own the
   * Fixture object and delete it in its destructor.
   * \param name name of this TestCaller
   * \param test the method this TestCaller calls in runTest()
   * \param fixture the Fixture to invoke the test method on.
   */
  TestCaller(std::string name, TestMethod test, Fixture* fixture) :
	    TestCase( name ), 
	    m_ownFixture( true ),
	    m_fixture( fixture ),
	    m_test_function( CPPUNIT_INTERNAL_BIND(test, fixture) )
  {
  }

  TestCaller(std::string name, CPPUNIT_INTERNAL_FUNC_PARAM_TYPE test_function, Fixture* fixture):
      TestCase(name),
      m_ownFixture(true),
      m_fixture(fixture),
      m_test_function(test_function)
    {
    }
    
  ~TestCaller() 
  {
    if (m_ownFixture)
      delete m_fixture;
  }

  void runTest()
  { 
    CPPUNIT_INTERNAL_CALL(m_test_function);
  }  

  void setUp()
  { 
    m_fixture->setUp (); 
  }

  void tearDown()
  { 
    m_fixture->tearDown (); 
  }

  std::string toString() const
  { 
    return "TestCaller " + getName(); 
  }

private: 
  TestCaller( const TestCaller &other ); 
  TestCaller &operator =( const TestCaller &other );

private:
  bool m_ownFixture;
  Fixture *m_fixture;
  CPPUNIT_INTERNAL_FUNC_MEMBER_TYPE m_test_function;
};

#undef CPPUNIT_INTERNAL_FUNC_MEMBER_TYPE
#undef CPPUNIT_INTERNAL_FUNC_PARAM_TYPE
#undef CPPUNIT_INTERNAL_BIND
#undef CPPUNIT_INTERNAL_CALL

CPPUNIT_NS_END

#endif // CPPUNIT_TESTCALLER_H
