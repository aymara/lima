// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#define BOOST_TEST_DYN_LINK
#define BOOST_TEST_MODULE XMLConfigurationFilesTest
#include <boost/test/unit_test.hpp>

#include "common/XMLConfigurationFiles/xmlConfigurationFileParser.h"
#include "common/XMLConfigurationFiles/groupConfigurationStructure.h"
#include "common/XMLConfigurationFiles/moduleConfigurationStructure.h"
#include "common/XMLConfigurationFiles/xmlConfigurationFileExceptions.h"
#include "common/QsLog/QsLog.h"
#include "common/QsLog/QsLogDest.h"
#include "common/QsLog/QsLogCategories.h"
#include "common/QsLog/QsDebugOutput.h"

using namespace Lima;
using namespace Lima::Common::XMLConfigurationFiles;
    
// conversion functions
BOOST_AUTO_TEST_CASE( XMLConfigurationFilesTest0 )
{
  XMLConfigurationFileParser parser("test-config-file.xml");
  BOOST_REQUIRE( parser.getModuleGroupParamValue("module1","group1","p1") == "v1");
}

// A key defined twice in a map: the last value wins (an error is logged, #72)
BOOST_AUTO_TEST_CASE( XMLConfigurationFilesTest1 )
{
  XMLConfigurationFileParser parser("test-config-file.xml");
  auto& map1 = parser.getModuleGroupConfiguration("module1","group1")
                   .getMapAtKey("map1");
  BOOST_REQUIRE_EQUAL( map1.size(), 2u );
  BOOST_REQUIRE_EQUAL( map1["k1"], "v3" );
  BOOST_REQUIRE_EQUAL( map1["k2"], "v2" );
}

// The configuration exceptions name the element and the file(s) where it was
// searched (#58)
namespace
{
const std::string mainFile = "test-config-file.xml";
const std::string includedFile = "test-config-file-included.xml";
const std::vector<std::string> mainFiles = {mainFile};
const std::vector<std::string> bothFiles = {mainFile, includedFile};

bool contains(const std::string& text, const std::string& part)
{
  return text.find(part) != std::string::npos;
}
}

BOOST_AUTO_TEST_CASE( XMLConfigurationFilesTest2_MissingElementsNameTheirFile )
{
  XMLConfigurationFileParser parser(QString::fromStdString(mainFile));
  auto& group1 = parser.getModuleGroupConfiguration("module1","group1");
  BOOST_CHECK_EQUAL( group1.getModuleName(), "module1" );
  BOOST_CHECK_EQUAL( group1.getFileName(), mainFile );
  BOOST_CHECK( parser.getModuleConfiguration("module1").getFileNames() == mainFiles );

  try
  {
    parser.getModuleGroupParamValue("module1","group1","absent");
    BOOST_FAIL( "NoSuchParam expected" );
  }
  catch (const NoSuchParam& e)
  {
    BOOST_CHECK( e.files() == mainFiles );
    BOOST_CHECK_MESSAGE( contains(e.what(), "module1[group1][absent]"), e.what() );
    BOOST_CHECK_MESSAGE( contains(e.what(), mainFile), e.what() );
  }

  try
  {
    group1.getListsValueAtKey("absent");
    BOOST_FAIL( "NoSuchList expected" );
  }
  catch (const NoSuchList& e)
  {
    BOOST_CHECK( e.files() == mainFiles );
  }

  try
  {
    group1.getMapAtKey("absent");
    BOOST_FAIL( "NoSuchMap expected" );
  }
  catch (const NoSuchMap& e)
  {
    BOOST_CHECK( e.files() == mainFiles );
  }

  try
  {
    group1.getAttribute("absent");
    BOOST_FAIL( "NoSuchAttribute expected" );
  }
  catch (const NoSuchAttribute& e)
  {
    BOOST_CHECK( e.files() == mainFiles );
  }

  try
  {
    parser.getModuleGroupParamValue("module1","absent","p1");
    BOOST_FAIL( "NoSuchGroup expected" );
  }
  catch (const NoSuchGroup& e)
  {
    BOOST_CHECK( e.files() == mainFiles );
    BOOST_CHECK_MESSAGE( contains(e.what(), "module1[absent]"), e.what() );
    BOOST_CHECK_MESSAGE( contains(e.what(), mainFile), e.what() );
  }

  try
  {
    parser.getModuleGroupParamValue("absent","group1","p1");
    BOOST_FAIL( "NoSuchModule expected" );
  }
  catch (const NoSuchModule& e)
  {
    BOOST_CHECK( e.files() == mainFiles );
    BOOST_CHECK_MESSAGE( contains(e.what(), "absent"), e.what() );
    BOOST_CHECK_MESSAGE( contains(e.what(), mainFile), e.what() );
  }
}

// A module including another one is made of groups from several files: each
// group keeps its own file, the module lists them all
BOOST_AUTO_TEST_CASE( XMLConfigurationFilesTest3_IncludedModulesKeepTheirFiles )
{
  XMLConfigurationFileParser parser(QString::fromStdString(mainFile));
  XMLConfigurationFileParser includedParser(QString::fromStdString(includedFile));
  auto& module1 = parser.getModuleConfiguration("module1");
  auto& module2 = includedParser.getModuleConfiguration("module2");
  module1.addModule(module2);
  // including twice (e.g. through two paths) does not repeat the file
  module1.addModule(module2);

  BOOST_CHECK( module1.getFileNames() == bothFiles );

  // the included group keeps its module and file...
  auto& group3 = module1.getGroupNamed("group3");
  BOOST_CHECK_EQUAL( group3.getModuleName(), "module2" );
  BOOST_CHECK_EQUAL( group3.getFileName(), includedFile );
  BOOST_CHECK_EQUAL( module1.getParamValueAtKeyOfGroupNamed("p3", "group3"), "v3" );
  // ... and a group already in the including module is not replaced
  BOOST_CHECK_EQUAL( module1.getGroupNamed("group1").getFileName(), mainFile );
  BOOST_CHECK_EQUAL( module1.getParamValueAtKeyOfGroupNamed("p1", "group1"), "v1" );

  // a missing param in an included group names the included file only
  try
  {
    module1.getParamValueAtKeyOfGroupNamed("absent", "group3");
    BOOST_FAIL( "NoSuchParam expected" );
  }
  catch (const NoSuchParam& e)
  {
    BOOST_CHECK( e.files() == std::vector<std::string>{includedFile} );
    BOOST_CHECK_MESSAGE( contains(e.what(), "module2[group3][absent]"), e.what() );
  }

  // a missing group could have been in any of the files
  try
  {
    module1.getGroupNamed("absent");
    BOOST_FAIL( "NoSuchGroup expected" );
  }
  catch (const NoSuchGroup& e)
  {
    BOOST_CHECK( e.files() == bothFiles );
    BOOST_CHECK_MESSAGE( contains(e.what(), mainFile + ", " + includedFile), e.what() );
  }

  // copies keep the files
  ModuleConfigurationStructure copy(module1);
  BOOST_CHECK( copy.getFileNames() == bothFiles );
  BOOST_CHECK_EQUAL( copy.getGroupNamed("group3").getFileName(), includedFile );
}
