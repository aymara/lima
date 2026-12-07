// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#ifndef AUTOMATONCOMPILER_TESTS_COMPILERULES_H
#define AUTOMATONCOMPILER_TESTS_COMPILERULES_H

#include <QByteArray>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

// The compile-rules built with this test (set by CMake), else from PATH
inline QString compileRulesProgram()
{
  return qEnvironmentVariable("COMPILE_RULES", "compile-rules");
}

// The rules file declares "using modex TEST-modex.xml", found in LIMA_CONF.
// The directories are given explicitly, as when LIMA compiles its own
// rules: by default, compile-rules would also search the user's directories
// (e.g. ~/.local/share/lima), whose plugins may not match this build.
inline QStringList compileRulesConfigArguments()
{
  return {"--configDir=" + qEnvironmentVariable("LIMA_CONF"),
          "--resourcesDir=" + qEnvironmentVariable("LIMA_RESOURCES"),
          "--language=ud", "--modex=TEST-modex.xml"};
}

// Compiles the rules file tests/src/rules/<rules> into <outputDir>/<rules>.bin
// and returns the content of the compiled file (empty on failure).
inline QByteArray compileRules(const QString& rules, const QString& outputDir)
{
  auto rulesDir = qEnvironmentVariable("RULES_DIR");
  auto output = QDir(outputDir).filePath(rules + ".bin");
  QProcess process;
  process.setProgram(compileRulesProgram());
  process.setArguments(compileRulesConfigArguments()
                       << "-o" + output << QDir(rulesDir).filePath(rules));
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

// Compiles the rules file tests/src/rules/<rules> into <outputDir>/<rules>.bin
// and returns the exit code of compile-rules (-1 if it did not finish), with
// its error output in <errors>.
inline int compileRulesWithErrors(const QString& rules, const QString& outputDir,
                                  QString& errors)
{
  auto rulesDir = qEnvironmentVariable("RULES_DIR");
  QProcess process;
  process.setProgram(compileRulesProgram());
  process.setArguments(compileRulesConfigArguments()
                       << "-o" + QDir(outputDir).filePath(rules + ".bin")
                       << QDir(rulesDir).filePath(rules));
  process.start();
  if (!process.waitForFinished(120000)
      || process.exitStatus() != QProcess::NormalExit)
  {
    errors = process.errorString();
    return -1;
  }
  errors = QString::fromUtf8(process.readAllStandardError());
  return process.exitCode();
}

// Compiles the rules file tests/src/rules/<rules> and returns the text
// representation of the compiled rules (compile-rules --bin), e.g.
// "0 -> 1['right.1'#wordT:'2']" for each transition. Empty on failure.
inline QString dumpRules(const QString& rules, const QString& outputDir)
{
  if (compileRules(rules, outputDir).isEmpty())
  {
    return {};
  }
  QProcess process;
  process.setProgram(compileRulesProgram());
  process.setArguments(compileRulesConfigArguments()
                       << "--bin" << QDir(outputDir).filePath(rules + ".bin"));
  process.start();
  if (!process.waitForFinished(120000)
      || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
  {
    qWarning() << "compile-rules --bin failed on" << rules << ":"
               << process.readAllStandardError().right(2000);
    return {};
  }
  return QString::fromUtf8(process.readAllStandardOutput());
}

// Compiles the rules file tests/src/rules/<rules> and returns, for the
// transitions that carry a constraint, the capture <capture> of
// 'right.3'#wordT:'6'+[ (1: the transition id, used by the actions with an
// element argument; 2: the word), sorted and without duplicates. Empty on
// failure.
inline QStringList constrainedTransitions(const QString& rules,
                                          const QString& outputDir, int capture)
{
  auto dump = dumpRules(rules, outputDir);
  if (dump.isEmpty())
  {
    return {};
  }
  // e.g. 3 -> 4['right.3'#wordT:'6'+[LengthInInterval,TEST,1,5]], with
  // underscores around the word of a transition not kept: #_wordT:'6'_, and
  // for a gazeteer: 0 -> 1['right.1'#gazetteerT(chiens:(chat,chien)+[...]]
  static const QRegularExpression constrained(
      R"('([a-z0-9.]+)'#(_?(?:wordT:'\d+'|gazetteerT\(\w+:\([^)]*\))_?)\+\[)");
  QStringList result;
  auto it = constrained.globalMatch(dump);
  while (it.hasNext())
  {
    result << it.next().captured(capture);
  }
  result.sort();
  result.removeDuplicates();
  return result;
}

// The words (as their numbers in the compiled rules, e.g. "wordT:'4'", or
// "_wordT:'4'_" when the word is not kept) of
// the transitions that carry a constraint: it tells on which elements the
// constraints have been placed, independently of the structure of the
// automaton. The words are numbered by order of appearance in the rule, so
// two rules with the same words in the same order have the same numbers.
inline QStringList constrainedWords(const QString& rules, const QString& outputDir)
{
  return constrainedTransitions(rules, outputDir, 2);
}

// The ids of the transitions that carry a constraint (e.g. "right.1.3"),
// which the actions with an element argument designate
inline QStringList constrainedIds(const QString& rules, const QString& outputDir)
{
  return constrainedTransitions(rules, outputDir, 1);
}

#endif
