// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#include "PythonModexTest.h"

#include "CompileRules.h"

#include "linguisticProcessing/core/Automaton/pythonRuntime.h"

#include <QtTest/QTest>
#include <QTemporaryDir>

#include <algorithm>

using namespace Lima::LinguisticProcessing::Automaton::Python;

QTEST_GUILESS_MAIN(PythonModexTest)

namespace {

TokenInfo token(const std::string& text, uint64_t position,
                const std::string& lemma = {}, const std::string& pos = {})
{
  TokenInfo t;
  t.text = text;
  t.lemma = lemma;
  t.pos = pos;
  t.position = position;
  t.length = text.size();
  return t;
}

MatchInfo match()
{
  MatchInfo m;
  m.text = "petit chien";
  m.type = "TEST.A";
  m.language = "ud";
  m.position = 1;
  m.length = 11;
  m.tokens = {token("petit", 1), token("chien", 7)};
  m.features = {{"old", "x"}, {"kept", "y"}};
  m.storedFeatures = {{"animal", "dog"}};
  return m;
}

const FeatureChange* findChange(const CallResult& result, const std::string& name)
{
  auto it = std::find_if(result.changes.begin(), result.changes.end(),
                         [&name](const FeatureChange& c) { return c.name == name; });
  return it == result.changes.end() ? nullptr : &*it;
}

} // namespace

void PythonModexTest::initTestCase()
{
  // The embedded interpreter is used: skip if there is no Python library
  auto result = callConstraint("pymodex_test:is_short", {token("chien", 1)});
  if (result.status == Status::Error
      && result.message.find("Python is not available") != std::string::npos)
  {
    QSKIP(result.message.c_str());
  }
  QVERIFY2(result.status == Status::True, result.message.c_str());
}

void PythonModexTest::rulesCompile()
{
  // The functions are created when the rules are compiled, without Python
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());
  QString errors;
  QCOMPARE(compileRulesWithErrors("python.rules", outputDir.path(), errors), 0);
  auto dump = dumpRules("python.rules", outputDir.path());
  QVERIFY2(dump.contains("PythonConstraint"), qPrintable(dump));
  QVERIFY2(dump.contains("pymodex_test:ordered"), qPrintable(dump));
  QVERIFY2(dump.contains("PythonAction"), qPrintable(dump));
  QVERIFY2(dump.contains("pymodex_test:normalize"), qPrintable(dump));
}

void PythonModexTest::constraint_data()
{
  QTest::addColumn<QString>("function");
  QTest::addColumn<QString>("text");
  QTest::addColumn<bool>("expected");

  QTest::newRow("true") << "pymodex_test:is_short" << "chien" << true;
  QTest::newRow("false") << "pymodex_test:is_short" << "chienne" << false;
  QTest::newRow("dotted name") << "pymodex_test.is_short" << "chien" << true;
}

void PythonModexTest::constraint()
{
  QFETCH(QString, function);
  QFETCH(QString, text);
  QFETCH(bool, expected);
  auto result = callConstraint(function.toStdString(), {token(text.toStdString(), 1)});
  QVERIFY2(result.status != Status::Error, result.message.c_str());
  QCOMPARE(result.status == Status::True, expected);
}

void PythonModexTest::binaryConstraintOrder()
{
  // the arguments are given in their order
  auto result = callConstraint("pymodex_test:ordered",
                               {token("petit", 1), token("chien", 7)});
  QVERIFY2(result.status == Status::True, result.message.c_str());
  result = callConstraint("pymodex_test:ordered",
                          {token("chien", 7), token("petit", 1)});
  QVERIFY2(result.status == Status::False, result.message.c_str());
  // the token attributes
  result = callConstraint("pymodex_test:describe",
                          {token("chien", 7, "chien", "NOUN")});
  QVERIFY2(result.status == Status::True, result.message.c_str());
}

void PythonModexTest::actionChangesFeatures()
{
  auto result = callAction("pymodex_test:normalize", match());
  QVERIFY2(result.status == Status::True, result.message.c_str());
  // only the changes: "kept" is not changed
  QCOMPARE(result.changes.size(), size_t(5));
  QVERIFY(findChange(result, "kept") == nullptr);
  auto change = findChange(result, "old");
  QVERIFY(change != nullptr);
  QCOMPARE(change->kind, 'x');
  change = findChange(result, "value");
  QVERIFY(change != nullptr);
  QCOMPARE(change->kind, 's');
  QCOMPARE(change->value, std::string("PETIT CHIEN"));
  change = findChange(result, "count");
  QVERIFY(change != nullptr);
  QCOMPARE(change->kind, 'i');
  QCOMPARE(change->value, std::string("2"));
  change = findChange(result, "ratio");
  QVERIFY(change != nullptr);
  QCOMPARE(change->kind, 'f');
  QCOMPARE(change->value, std::string("0.5"));
  change = findChange(result, "day");
  QVERIFY(change != nullptr);
  QCOMPARE(change->kind, 'd');
  QCOMPARE(change->value, std::string("2026-12-07"));
}

void PythonModexTest::actionReadsStoredFeatures()
{
  auto result = callAction("pymodex_test:from_stored", match());
  QVERIFY2(result.status == Status::True, result.message.c_str());
  QCOMPARE(result.changes.size(), size_t(1));
  QCOMPARE(result.changes[0].name, std::string("animal"));
  QCOMPARE(result.changes[0].value, std::string("dog"));
  // they are read only
  result = callAction("pymodex_test:write_stored", match());
  QVERIFY(result.status == Status::Error);
  QVERIFY2(result.message.find("TypeError") != std::string::npos,
           result.message.c_str());
}

void PythonModexTest::actionAcceptsByDefault()
{
  // None is not a rejection
  auto result = callAction("pymodex_test:keep", match());
  QVERIFY2(result.status == Status::True, result.message.c_str());
  QVERIFY(result.changes.empty());
}

void PythonModexTest::actionRejects()
{
  auto result = callAction("pymodex_test:reject", match());
  QVERIFY2(result.status == Status::False, result.message.c_str());
}

void PythonModexTest::exceptionReportedOnce()
{
  auto result = callConstraint("pymodex_test:fails", {token("chien", 1)});
  QVERIFY(result.status == Status::Error);
  QVERIFY2(result.message.find("RuntimeError: boom") != std::string::npos,
           result.message.c_str());
  result = callConstraint("pymodex_test:fails", {token("chien", 1)});
  QVERIFY(result.status == Status::Error);
  QVERIFY2(result.message.empty(), result.message.c_str());
}

void PythonModexTest::missingModuleReportedOnce()
{
  auto result = callAction("no_such_module_251:f", match());
  QVERIFY(result.status == Status::Error);
  QVERIFY2(result.message.find("ModuleNotFoundError") != std::string::npos,
           result.message.c_str());
  result = callAction("no_such_module_251:f", match());
  QVERIFY(result.status == Status::Error);
  QVERIFY2(result.message.empty(), result.message.c_str());
  result = callConstraint("not_a_function", {token("chien", 1)});
  QVERIFY(result.status == Status::Error);
  QVERIFY2(result.message.find("'module:function' expected") != std::string::npos,
           result.message.c_str());
}
