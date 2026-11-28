// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#include "SubAutomatonNamedIndexTest.h"

#include <QtTest/QTest>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>

QTEST_GUILESS_MAIN(SubAutomatonNamedIndexTest)

namespace
{

// Compiles the rules file tests/src/rules/<rules> into <outputDir>/<rules>.bin
// and returns the content of the compiled file (empty on failure).
QByteArray compile(const QString& rules, const QString& outputDir)
{
  // The compile-rules built with this test (set by CMake), else from PATH
  auto compileRules = qEnvironmentVariable("COMPILE_RULES", "compile-rules");
  auto rulesDir = qEnvironmentVariable("RULES_DIR");
  auto output = QDir(outputDir).filePath(rules + ".bin");
  QProcess process;
  process.setProgram(compileRules);
  // The rules file declares "using modex TEST-modex.xml", found in LIMA_CONF.
  // The directories are given explicitly, as when LIMA compiles its own
  // rules: by default, compile-rules would also search the user's directories
  // (e.g. ~/.local/share/lima), whose plugins may not match this build.
  process.setArguments({"--configDir=" + qEnvironmentVariable("LIMA_CONF"),
                        "--resourcesDir=" + qEnvironmentVariable("LIMA_RESOURCES"),
                        "--language=ud", "--modex=TEST-modex.xml",
                        "-o" + output, QDir(rulesDir).filePath(rules)});
  process.start();
  if (!process.waitForFinished(120000))
  {
    qWarning() << "compile-rules did not finish:" << process.errorString();
    return {};
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
  {
    qWarning() << "compile-rules failed on" << rules << ":"
               << process.readAllStandardError().right(2000);
    return {};
  }
  QFile file(output);
  if (!file.open(QIODevice::ReadOnly))
  {
    qWarning() << "cannot read" << output;
    return {};
  }
  return file.readAll();
}

}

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
  auto numeric = compile("subautomaton-numeric.rules", outputDir.path());
  QVERIFY(!numeric.isEmpty());
  // +LengthInInterval(right.1.head,"1,5")
  auto named = compile(rules, outputDir.path());
  QVERIFY(!named.isEmpty());
  QCOMPARE(named, numeric);
}

void SubAutomatonNamedIndexTest::otherIndexDiffers()
{
  // Checks that the comparison above is meaningful: a constraint on another
  // element of the sub-automaton (right.1.1) gives other compiled rules.
  QTemporaryDir outputDir;
  QVERIFY(outputDir.isValid());
  auto numeric = compile("subautomaton-numeric.rules", outputDir.path());
  QVERIFY(!numeric.isEmpty());
  auto other = compile("subautomaton-other.rules", outputDir.path());
  QVERIFY(!other.isEmpty());
  QVERIFY(other != numeric);
}
