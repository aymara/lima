// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#include "SubPartIndexTest.h"

#include "libautomatonCompiler/subAutomaton.h"
#include "libautomatonCompiler/subPartIndex.h"
#include "common/QsLog/QsLogCategories.h"

#include <QtTest/QTest>

#include <vector>

using namespace Lima::LinguisticProcessing::Automaton;

QTEST_GUILESS_MAIN(SubPartIndexTest)

namespace
{

// The index as written in the rules: "1.4", "first.2"...
QString toString(const SubPartIndex& index)
{
  QString result;
  const auto& part = index.getPartIndex();
  switch (part.first)
  {
    case SUB_FIRST: result = QStringLiteral("first"); break;
    case SUB_CURRENT: result = QStringLiteral("current"); break;
    case SUB_NEXT: result = QStringLiteral("next"); break;
    case SUB_LAST: result = QStringLiteral("last"); break;
    case SUB_NONE: result = QString::number(part.second); break;
  }
  if (index.hasSubPart())
  {
    result += QLatin1Char('.') + toString(*index.getSubPartIndex());
  }
  return result;
}

// define subautomaton NounGroup {
//  pattern=$DET? ($ADV{0-2} $ADJ){0-2} ($NC){0-2} $NC
//  head=4
//  index det=1
// }
// define subautomaton VerbGroup {
//  pattern=$ADV? $V
//  verb=2
// }
// define subautomaton AdjGroup {
//  pattern=$ADV? $ADJ
//  head=2
// }
// The compiler stores the pattern apart and every other name=value line as an
// attribute, removing the "index " prefix (RecognizerCompiler).
std::vector<SubAutomaton> subAutomatons()
{
  SubAutomaton nounGroup;
  nounGroup.setAutomatonName(QStringLiteral("NounGroup"));
  nounGroup.setPattern(QStringLiteral("($DET? ($ADV{0-2} $ADJ){0-2} ($NC){0-2} $NC)"));
  nounGroup.addAttribute(QStringLiteral("head"), QStringLiteral("4"));
  nounGroup.addAttribute(QStringLiteral("det"), QStringLiteral("1"));
  SubAutomaton verbGroup;
  verbGroup.setAutomatonName(QStringLiteral("VerbGroup"));
  verbGroup.setPattern(QStringLiteral("($ADV? $V)"));
  verbGroup.addAttribute(QStringLiteral("verb"), QStringLiteral("2"));
  SubAutomaton adjGroup;
  adjGroup.setAutomatonName(QStringLiteral("AdjGroup"));
  adjGroup.setPattern(QStringLiteral("($ADV? $ADJ)"));
  adjGroup.addAttribute(QStringLiteral("head"), QStringLiteral("2"));
  return {nounGroup, verbGroup, adjGroup};
}

}

void SubPartIndexTest::initTestCase()
{
  QsLogging::initQsLog();
}

void SubPartIndexTest::numericIndexes_data()
{
  QTest::addColumn<QString>("index");
  QTest::addColumn<QString>("expected");

  QTest::newRow("element") << "2" << "2";
  QTest::newRow("element of a group") << "1.4" << "1.4";
  QTest::newRow("three levels") << "1.2.3" << "1.2.3";
  QTest::newRow("first") << "first" << "first";
  QTest::newRow("last of a group") << "2.last" << "2.last";
  QTest::newRow("current") << "current" << "current";
  QTest::newRow("next") << "next" << "next";
  QTest::newRow("empty") << "" << "0";
}

void SubPartIndexTest::numericIndexes()
{
  QFETCH(QString, index);
  QFETCH(QString, expected);
  QCOMPARE(toString(SubPartIndex(index, subAutomatons())), expected);
}

void SubPartIndexTest::namedIndexes_data()
{
  QTest::addColumn<QString>("index");
  QTest::addColumn<QString>("expected");

  // right.1.head: the head of the sub-automaton matched by the 1st element
  QTest::newRow("head of the 1st element") << "1.head" << "1.4";
  QTest::newRow("another name") << "1.det" << "1.1";
  QTest::newRow("name of another sub-automaton") << "3.verb" << "3.2";
  QTest::newRow("deeper level") << "2.1.head" << "2.1.4";
  // The names are not bound to the sub-automaton at this position: head is
  // also defined by AdjGroup (head=2), but the first definition (NounGroup,
  // head=4) is used whatever the sub-automaton.
  QTest::newRow("name defined twice") << "3.head" << "3.4";
  // The name is replaced by its value at its own level: right.head is
  // right.4, the 4th element of the right part, not the head of a
  // sub-automaton of this part.
  QTest::newRow("name at the first level") << "head" << "4";
}

void SubPartIndexTest::namedIndexes()
{
  QFETCH(QString, index);
  QFETCH(QString, expected);
  QCOMPARE(toString(SubPartIndex(index, subAutomatons())), expected);
}

void SubPartIndexTest::namedIndexFollowedBySubIndex()
{
  // head.2 is 4.2: the value of the name and the rest of the index are
  // separated as in the index (it was 42 in LIMA 3.2 and before)
  QCOMPARE(toString(SubPartIndex(QStringLiteral("1.head.2"), subAutomatons())),
           QStringLiteral("1.4.2"));
}

void SubPartIndexTest::unknownNamedIndex()
{
  // An unknown name is logged as an error and gives the index 0.
  QCOMPARE(toString(SubPartIndex(QStringLiteral("1.nohead"), subAutomatons())),
           QStringLiteral("1.0"));
  QCOMPARE(toString(SubPartIndex(QStringLiteral("1.nohead"), {})),
           QStringLiteral("1.0"));
  // A name standing for a name is an error too (head=head would loop).
  SubAutomaton loop;
  loop.setAutomatonName(QStringLiteral("Loop"));
  loop.setPattern(QStringLiteral("($ADV? $ADJ)"));
  loop.addAttribute(QStringLiteral("head"), QStringLiteral("head"));
  QCOMPARE(toString(SubPartIndex(QStringLiteral("1.head"), {loop})),
           QStringLiteral("1.0"));
}
