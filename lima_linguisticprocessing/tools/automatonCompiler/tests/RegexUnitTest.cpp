// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#include "RegexUnitTest.h"

#include "CompileRules.h"

#include <QtTest/QTest>
#include <QTemporaryDir>

QTEST_GUILESS_MAIN(RegexUnitTest)

void RegexUnitTest::regexTransitions_data()
{
  QTest::addColumn<QString>("rules");
  QTest::addColumn<QStringList>("transitions");

  // re"ing$" as trigger
  QTest::newRow("trigger")
    << "regex-trigger.rules"
    << QStringList{R"(trigger='trigger'#regexT:"ing$")"};
  // the characters of the rules syntax in the regexes are not interpreted,
  // \" is a quote
  QTest::newRow("syntax characters")
    << "regex-syntax-characters.rules"
    << QStringList{R"('right.1'#regexT:"^(Mc|Mac)[A-Z]\w+$")",
                   R"('right.2'#regexT:"a:b {1-2} "c"")"};
  // [^re"\d"] ^re"x"? : &re"^chien"{1-2}
  QTest::newRow("modifiers")
    << "regex-modifiers.rules"
    << QStringList{R"([^'left.1'#_regexT:"\d"_])",
                   R"([^'left.2'#regexT:"x"])",
                   R"([H'right.1'#regexT:"^chien"])"};
  // pattern=re"^gr(an|os)d$" ($ADJ|re"x+")
  QTest::newRow("sub-automaton")
    << "regex-subautomaton.rules"
    << QStringList{R"(#regexT:"^gr(an|os)d$")", R"(#regexT:"x+")"};
}

void RegexUnitTest::regexTransitions()
{
  QFETCH(QString, rules);
  QFETCH(QStringList, transitions);
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());

  auto dump = dumpRules(rules, outputDir.path());
  QVERIFY(!dump.isEmpty());
  for (const auto& transition: transitions)
  {
    QVERIFY2(dump.contains(transition), qPrintable(transition + " not in: " + dump));
  }
}

void RegexUnitTest::notALiteral()
{
  // re Pierre"x ~ /H/ are four words
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());
  auto dump = dumpRules("regex-not-a-literal.rules", outputDir.path());
  QVERIFY(!dump.isEmpty());
  QVERIFY2(!dump.contains("regexT"), qPrintable(dump));
  for (const auto& element: {"right.1", "right.2", "right.3", "right.4"})
  {
    auto word = QString("'%1'#wordT:").arg(element);
    QVERIFY2(dump.contains(word), qPrintable(word + " not in: " + dump));
  }
}

void RegexUnitTest::errorsAreLocated_data()
{
  QTest::addColumn<QString>("rules");
  QTest::addColumn<QString>("error");

  QTest::newRow("not closed")
    << "regex-not-closed.rules"
    << R"(line 7: regex not closed by " in re"chien:A:)";
  QTest::newRow("invalid")
    << "regex-invalid.rules"
    << "line 7: invalid regex (chien: missing closing parenthesis";
}

void RegexUnitTest::errorsAreLocated()
{
  QFETCH(QString, rules);
  QFETCH(QString, error);
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());

  QString errors;
  auto exitCode = compileRulesWithErrors(rules, outputDir.path(), errors);
  QVERIFY2(exitCode > 0, qPrintable(errors));
  QVERIFY2(errors.contains(error), qPrintable(error + " not in: " + errors));
}

void RegexUnitTest::negatedUnits()
{
  // [^grand] ^grand? ^grand{1-2} grand: the same word (the first word of
  // the rule after the trigger), with its modifiers
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());
  auto dump = dumpRules("negation.rules", outputDir.path());
  QVERIFY(!dump.isEmpty());
  for (const auto& transition: {"[^'left.1'#_wordT:'2'_]", // [^grand]
                                "[^'left.2'#wordT:'2']", // ^grand?
                                "[^'left.3'#wordT:'2']", // ^grand{1-2}
                                "['left.4'#wordT:'2']"})
  {
    QVERIFY2(dump.contains(transition),
             qPrintable(QString(transition) + " not in: " + dump));
  }
  QVERIFY2(!dump.contains("wordT:'3'"), qPrintable(dump));
  // the left context is read backwards: 0 -left.4-> 1 -left.3-> 2, then
  // left.1 directly (^grand? is optional) and left.3 again (^grand{1-2})
  for (const auto& transition: {"2 -> 3[^'left.1'#_wordT:'2'_]",
                                "2 -> 4[^'left.3'#wordT:'2']"})
  {
    QVERIFY2(dump.contains(transition),
             qPrintable(QString(transition) + " not in: " + dump));
  }
}
