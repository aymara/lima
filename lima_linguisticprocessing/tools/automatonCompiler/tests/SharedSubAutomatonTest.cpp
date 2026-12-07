// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#include "SharedSubAutomatonTest.h"

#include "CompileRules.h"

#include <QtTest/QTest>
#include <QTemporaryDir>

QTEST_GUILESS_MAIN(SharedSubAutomatonTest)

void SharedSubAutomatonTest::sharedSameAsInline_data()
{
  QTest::addColumn<QString>("rules");

  // use subautomatons shared-pair.sub (Pair { pattern=grand chien head=2 })
  QTest::newRow("shared") << "subautomaton-shared.rules";
  // the same, followed by a local definition of Pair without head=2, which
  // is ignored (with a warning): the first definition is used
  QTest::newRow("shared then redefined") << "subautomaton-shared-redefined.rules";
}

void SharedSubAutomatonTest::sharedSameAsInline()
{
  QFETCH(QString, rules);
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());

  // the same sub-automaton defined in the rules file
  auto inlineDefinition = compileRules("subautomaton-named.rules", outputDir.path());
  QVERIFY(!inlineDefinition.isEmpty());
  auto shared = compileRules(rules, outputDir.path());
  QVERIFY(!shared.isEmpty());
  QCOMPARE(shared, inlineDefinition);
}

void SharedSubAutomatonTest::sharedUsesClassOfRulesFile()
{
  // the shared sub-automaton uses the class @Grand, defined in the rules
  // file before the "use subautomatons" line
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());
  QVERIFY(!compileRules("subautomaton-shared-class.rules", outputDir.path()).isEmpty());
}

void SharedSubAutomatonTest::errorsAreLocated_data()
{
  QTest::addColumn<QString>("rules");
  QTest::addColumn<QString>("location");
  QTest::addColumn<QString>("error");

  // a rule in the sub-automatons file: the error is in this file, which is
  // used on line 6 of the rules file (%1 is the rules file)
  QTest::newRow("not a definition")
    << "subautomaton-shared-bad.rules"
    << "shared-bad.sub, line 7, included from file %1, line 6"
    << "can only contain sub-automaton definitions";
  // the class @Grand used by the shared sub-automaton is defined after the
  // "use subautomatons" line
  QTest::newRow("unknown class")
    << "subautomaton-shared-class-unknown.rules"
    << "shared-class.sub, line 6, included from file %1, line 6"
    << "unknown class Grand";
  // the error is on the "use subautomatons" line
  QTest::newRow("missing file")
    << "subautomaton-shared-missing.rules"
    << "%1, line 6: no file"
    << "no-such-file.sub";
}

void SharedSubAutomatonTest::errorsAreLocated()
{
  QFETCH(QString, rules);
  QFETCH(QString, location);
  QFETCH(QString, error);
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());

  QString errors;
  auto exitCode = compileRulesWithErrors(rules, outputDir.path(), errors);
  QVERIFY2(exitCode > 0, qPrintable(errors));
  location = location.arg(QDir(qEnvironmentVariable("RULES_DIR")).filePath(rules));
  QVERIFY2(errors.contains(location), qPrintable(location + " not in: " + errors));
  QVERIFY2(errors.contains(error), qPrintable(error + " not in: " + errors));
}
