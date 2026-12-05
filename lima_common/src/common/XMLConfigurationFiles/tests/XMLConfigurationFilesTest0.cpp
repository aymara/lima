// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#define BOOST_TEST_DYN_LINK
#define BOOST_TEST_MODULE XMLConfigurationFilesTest
#include <boost/test/unit_test.hpp>

#include "common/XMLConfigurationFiles/xmlConfigurationFileParser.h"
#include "common/XMLConfigurationFiles/groupConfigurationStructure.h"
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
