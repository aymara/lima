// Copyright 2014 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "LimaMainTaskRunner.h"

#include <exception>
#include <iostream>

namespace Lima {


LimaMainTaskRunner::LimaMainTaskRunner(int aargc, char** aargv, int (*afoo)(int, char**), QObject *parent) :
    QObject(parent),
    argc(aargc),
    argv(aargv), foo(afoo)
{
//   qDebug() << "LimaMainTaskRunner::LimaMainTaskRunner" <<argc << *argv;
}

void LimaMainTaskRunner::run()
{
  // foo runs from the Qt event loop, that must not be left by an exception
  // (Qt does not support it). The try blocks of the programs' main functions
  // are compiled out with the debug messages (DEBUG_LP), as in all the
  // packages: an exception was then uncaught, and on Windows the program
  // ended with 0xC0000409 without any message (aymara/lima#269)
  int result = UNKNOWN_ERROR;
  try
  {
    result = foo(argc, argv);
  }
  catch (const std::exception& e)
  {
    std::cerr << "Error: " << e.what() << std::endl;
  }
  catch (...)
  {
    std::cerr << "Error: unknown exception" << std::endl;
  }
  Q_EMIT finished(result);
}

}
