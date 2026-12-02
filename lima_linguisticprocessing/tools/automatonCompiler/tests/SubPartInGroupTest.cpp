// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#include "SubPartInGroupTest.h"

#include "CompileRules.h"

#include <QtTest/QTest>
#include <QTemporaryDir>

QTEST_GUILESS_MAIN(SubPartInGroupTest)

// In the rules below, NounGroup is
//   define subautomaton NounGroup {
//    pattern=le? (très{0-2} grand|chat|et){0-n} chien
//   }
// and "chien" is its third element. The constraints are compared by their
// words, so each word occurs only once in a rule.
void SubPartInGroupTest::subPartInGroup_data()
{
  QTest::addColumn<QString>("rules");
  QTest::addColumn<QString>("reference");

  // petit::(le? (...){0-n} chien):A:  right.1.3
  QTest::newRow("group")
      << "subpart-in-group.rules" << "subpart-in-group-flat.rules";
  // petit::%NounGroup:A:  right.1.3
  QTest::newRow("sub-automaton")
      << "subpart-in-subautomaton.rules" << "subpart-in-group-flat.rules";
  // petit::(le? (...){0-n} chien) et:A:  right.1.3
  QTest::newRow("group in a sequence")
      << "subpart-in-sequence-group.rules" << "subpart-in-sequence-flat.rules";
  // petit::%NounGroup et:A:  right.1.3
  QTest::newRow("sub-automaton in a sequence")
      << "subpart-in-sequence-subautomaton.rules"
      << "subpart-in-sequence-flat.rules";
  // define subautomaton Pair { pattern=grand chien }
  // petit::%Pair et:A:  right.1.2
  QTest::newRow("sub-automaton without alternative in a sequence")
      << "subpart-in-sequence-pair.rules" << "subpart-in-sequence-pair-flat.rules";
  // petit:gros %NounGroup et::A:  left.2.3
  QTest::newRow("sub-automaton in the left context")
      << "subpart-in-left-subautomaton.rules" << "subpart-in-left-flat.rules";
  // petit::(très grand) (chien|et) le:A:  right.3 is "le"
  QTest::newRow("group before an alternative")
      << "subpart-before-alternative.rules"
      << "subpart-before-alternative-flat.rules";
}

void SubPartInGroupTest::subPartInGroup()
{
  QFETCH(QString, rules);
  QFETCH(QString, reference);
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());

  auto expected = constrainedWords(reference, outputDir.path());
  QVERIFY(!expected.isEmpty());
  auto words = constrainedWords(rules, outputDir.path());
  QVERIFY(!words.isEmpty());
  QCOMPARE(words, expected);
}

// The actions with an element argument (e.g. SetEntityFeature(right.1.3,...))
// designate the element by the id of its transition: it must be the index of
// the constraint on this element
void SubPartInGroupTest::transitionIdIsConstraintIndex_data()
{
  QTest::addColumn<QString>("rules");
  QTest::addColumn<QString>("index");

  QTest::newRow("group") << "subpart-in-group.rules" << "right.1.3";
  QTest::newRow("sub-automaton") << "subpart-in-subautomaton.rules" << "right.1.3";
  QTest::newRow("sub-automaton without alternative")
      << "subpart-in-pair.rules" << "right.1.2";
  QTest::newRow("group in a sequence")
      << "subpart-in-sequence-group.rules" << "right.1.3";
  QTest::newRow("sub-automaton in a sequence")
      << "subpart-in-sequence-subautomaton.rules" << "right.1.3";
  QTest::newRow("sub-automaton without alternative in a sequence")
      << "subpart-in-sequence-pair.rules" << "right.1.2";
  QTest::newRow("sub-automaton in the left context")
      << "subpart-in-left-subautomaton.rules" << "left.2.3";
  QTest::newRow("group before an alternative")
      << "subpart-before-alternative.rules" << "right.3";
  QTest::newRow("flat") << "subpart-in-group-flat.rules" << "right.3";
  QTest::newRow("single token") << "element-single.rules" << "right.1";
  QTest::newRow("single alternative") << "element-alternative.rules" << "right.1";
  QTest::newRow("single gazeteer") << "element-gazeteer.rules" << "right.1";
  QTest::newRow("named index with a sub-index")
      << "element-named-subindex.rules" << "right.1.2.2";
  QTest::newRow("no-keep group without parentheses")
      << "element-nokeep-group.rules" << "right.1.2";
}

void SubPartInGroupTest::transitionIdIsConstraintIndex()
{
  QFETCH(QString, rules);
  QFETCH(QString, index);
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());

  QCOMPARE(constrainedIds(rules, outputDir.path()), QStringList{index});
}

void SubPartInGroupTest::otherSubPartDiffers()
{
  // Checks that the comparison above is meaningful: a constraint on another
  // element of the group (right.1.1) is on another word.
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());
  auto words = constrainedWords("subpart-in-group.rules", outputDir.path());
  QVERIFY(!words.isEmpty());
  auto other = constrainedWords("subpart-in-group-other.rules", outputDir.path());
  QVERIFY(!other.isEmpty());
  QVERIFY(other != words);
}
