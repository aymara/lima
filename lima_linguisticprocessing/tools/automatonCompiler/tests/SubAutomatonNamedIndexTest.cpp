// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#include "SubAutomatonNamedIndexTest.h"

#include "CompileRules.h"

#include <QtTest/QTest>
#include <QTemporaryDir>

QTEST_GUILESS_MAIN(SubAutomatonNamedIndexTest)

void SubAutomatonNamedIndexTest::namedIndexes_data()
{
  QTest::addColumn<QString>("rules");

  // define subautomaton Pair { pattern=grand chien  head=2 }
  QTest::newRow("head=2") << "subautomaton-named.rules";
  // define subautomaton Pair { pattern=grand chien  index head=2 }
  QTest::newRow("index head=2") << "subautomaton-index-named.rules";
}

void SubAutomatonNamedIndexTest::namedIndexes()
{
  QFETCH(QString, rules);
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());

  // +LengthInInterval(right.1.2,"1,5")
  auto numeric = compileRules("subautomaton-numeric.rules", outputDir.path());
  QVERIFY(!numeric.isEmpty());
  // +LengthInInterval(right.1.head,"1,5")
  auto named = compileRules(rules, outputDir.path());
  QVERIFY(!named.isEmpty());
  QCOMPARE(named, numeric);
}

void SubAutomatonNamedIndexTest::otherIndexDiffers()
{
  // Checks that the comparison above is meaningful: a constraint on another
  // element of the sub-automaton (right.1.1) gives other compiled rules.
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());
  auto numeric = compileRules("subautomaton-numeric.rules", outputDir.path());
  QVERIFY(!numeric.isEmpty());
  auto other = compileRules("subautomaton-other.rules", outputDir.path());
  QVERIFY(!other.isEmpty());
  QVERIFY(other != numeric);
}
