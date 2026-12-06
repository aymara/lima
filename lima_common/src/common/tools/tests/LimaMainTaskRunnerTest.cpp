// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "LimaMainTaskRunnerTest.h"
#include "common/LimaCommon.h"
#include "common/tools/LimaMainTaskRunner.h"

#include <QtTest/QTest>
#include <QSignalSpy>

#include <stdexcept>

using namespace Lima;

QTEST_GUILESS_MAIN ( LimaMainTaskRunnerTest );

namespace
{
// The result the runner signals after running foo, -1 if it signals nothing
int runnerResult(int (*foo)(int, char**))
{
  char name[] = "LimaMainTaskRunnerTest";
  char* argv[] = {name, nullptr};
  LimaMainTaskRunner runner(1, argv, foo);
  QSignalSpy spy(&runner, &LimaMainTaskRunner::finished);
  runner.run();
  if (spy.count() != 1)
  {
    return -1;
  }
  return spy.takeFirst().at(0).toInt();
}
}

void LimaMainTaskRunnerTest::returnsTheResult()
{
  QCOMPARE(runnerResult([](int, char**) { return 3; }), 3);
}

// An exception does not leave the runner for the Qt event loop: the program
// ends with an error (aymara/lima#269)
void LimaMainTaskRunnerTest::exceptionIsAnError()
{
  QCOMPARE(runnerResult([](int, char**) -> int {
             throw LimaException("model not found");
           }),
           static_cast<int>(UNKNOWN_ERROR));
  QCOMPARE(runnerResult([](int, char**) -> int {
             throw std::runtime_error("model not found");
           }),
           static_cast<int>(UNKNOWN_ERROR));
}

void LimaMainTaskRunnerTest::unknownExceptionIsAnError()
{
  QCOMPARE(runnerResult([](int, char**) -> int { throw 42; }),
           static_cast<int>(UNKNOWN_ERROR));
}
