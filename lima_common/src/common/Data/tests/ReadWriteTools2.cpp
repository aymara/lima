// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#define BOOST_TEST_DYN_LINK
#define BOOST_TEST_MODULE LimaStringTest
#include <boost/test/unit_test.hpp>

#include "common/Data/LimaString.h"
#include "common/Data/readwritetools.h"
#include "common/Data/strwstrtools.h"

#include <QtCore/QString>

using namespace Lima;

// Test UTF-8 strings read/write functions

// ASCII string

BOOST_AUTO_TEST_CASE( ReadWriteTools2_1 )
{
  QString str = QString::fromUtf8("abcd");
  std::ostringstream oss;
  Lima::Common::Misc::writeUTF8StringField(oss, str);
  
  std::string buffer = oss.str();
  QString read_str;
  std::istringstream iss(buffer);
  Lima::Common::Misc::readUTF8StringField(iss, read_str);

  BOOST_REQUIRE( str == read_str );
}


// ASCII string

BOOST_AUTO_TEST_CASE( ReadWriteTools2_2 )
{
  QString str = QString::fromUtf8("éàù");
  std::ostringstream oss;
  Lima::Common::Misc::writeUTF8StringField(oss, str);

  std::string buffer = oss.str();
  std::istringstream iss(buffer);
  QString read_str;
  Lima::Common::Misc::readUTF8StringField(iss, read_str);

  BOOST_REQUIRE( str == read_str );
}

// A field longer than what the stream holds is an error (it was completed
// with uninitialized memory), as with a file that is not a LIMA binary file

BOOST_AUTO_TEST_CASE( ReadWriteTools2_3 )
{
  std::istringstream iss(std::string("not compiled rules"));
  std::string read_str;
  BOOST_CHECK_THROW(Lima::Common::Misc::readStringField(iss, read_str),
                    std::runtime_error);

  std::istringstream iss2(std::string("not compiled rules"));
  QString read_qstr;
  BOOST_CHECK_THROW(Lima::Common::Misc::readUTF8StringField(iss2, read_qstr),
                    std::runtime_error);
}

// A field the stream holds whole, then the end of the stream

BOOST_AUTO_TEST_CASE( ReadWriteTools2_4 )
{
  std::ostringstream oss;
  Lima::Common::Misc::writeStringField(oss, "abcd");
  std::istringstream iss(oss.str());
  std::string read_str;
  Lima::Common::Misc::readStringField(iss, read_str);
  BOOST_REQUIRE( read_str == "abcd" );
}
