// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#include "RepetitionInAlternativeTest.h"

#include "CompileRules.h"

#include <QtTest/QTest>
#include <QTemporaryDir>

QTEST_GUILESS_MAIN(RepetitionInAlternativeTest)

void RepetitionInAlternativeTest::repetitionOfOneElement()
{
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());
  // ($NOUN|$PROPN|t_capital_1st{1-3})
  auto inAlternative = compileRules("repetition-in-alternative.rules",
                                    outputDir.path());
  QVERIFY(!inAlternative.isEmpty());
  // ($NOUN|$PROPN|(t_capital_1st){1-3})
  auto grouped = compileRules("repetition-in-alternative-grouped.rules",
                              outputDir.path());
  QVERIFY(!grouped.isEmpty());
  QCOMPARE(inAlternative, grouped);
}

void RepetitionInAlternativeTest::repetitionOfTheAlternativeDiffers()
{
  // Checks that the comparison above is meaningful: the repetition of the
  // whole alternative gives other compiled rules.
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());
  auto inAlternative = compileRules("repetition-in-alternative.rules",
                                    outputDir.path());
  QVERIFY(!inAlternative.isEmpty());
  // ($NOUN|$PROPN|t_capital_1st){1-3}
  auto ofAlternative = compileRules("repetition-of-alternative.rules",
                                    outputDir.path());
  QVERIFY(!ofAlternative.isEmpty());
  QVERIFY(inAlternative != ofAlternative);
}
