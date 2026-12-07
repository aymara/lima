// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "LimaAnalyzerTestModexPackage.h"
#include "client/lima.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <algorithm>

QTEST_GUILESS_MAIN(LimaAnalyzerTestModexPackage)

namespace
{
const QByteArray packageConfig = R"(<?xml version='1.0' encoding='UTF-8'?>
<modulesConfig>
  <module name="entities">
    <group name="PKGTEST">
      <list name="entityList">
        <item value="THING"/>
      </list>
    </group>
  </module>
  <module name="Processors">
    <group name="PkgTestModex" class="ProcessUnitPipeline">
      <list name="processUnitSequence">
        <item value="PkgTestRecognition"/>
      </list>
    </group>
    <group name="PkgTestRecognition" class="ApplyRecognizer">
      <param key="automaton" value="PkgTestRules"/>
      <param key="applyOnGraph" value="PosGraph"/>
      <param key="useSentenceBounds" value="no"/>
    </group>
  </module>
  <module name="resources-ud">
    <group name="PkgTestRules" class="AutomatonRecognizer">
      <param key="rules" value="ModexPackageTest/rules-ud.bin"/>
    </group>
    <group name="PKGTESTMicros" class="SpecificEntitiesMicros">
      <list name="PKGTEST.THING">
        <item value="NOUN"/>
      </list>
    </group>
  </module>
  <module name="pipelines">
    <group name="deepud-pkgtest">
      <param key="base" value="deepud"/>
      <param key="after" value="RnnDependencyParser"/>
      <list name="units">
        <item value="PkgTestModex"/>
      </list>
    </group>
  </module>
</modulesConfig>
)";

// The Python functions of the rules, in the package directory (#251)
const QByteArray packageActions = R"(
def is_gizmo(token):
    return token.text.startswith("gizmo")


def mark(match):
    match.features["origin"] = "python-" + match.tokens[0].lemma
)";

const std::string text = "We bought a gizmotron yesterday.";
const std::string meta = "udlang:eng-UD_English-EWT";
}

void LimaAnalyzerTestModexPackage::test_package_pipeline()
{
  // The deepud pipeline needs the eng-UD_English-EWT models
  const QString tagger = "RnnTagger/ud/tagger-eng-UD_English-EWT.pt";
  QStringList dirs = qEnvironmentVariable("LIMA_RESOURCES").split(
    ':', Qt::SkipEmptyParts);
  dirs << qEnvironmentVariable("XDG_DATA_HOME",
                               QDir::homePath() + "/.local/share")
            + "/lima/resources";
  if (std::none_of(dirs.begin(), dirs.end(), [&tagger](const QString& d) {
        return QFile::exists(d + "/" + tagger);
      }))
    QSKIP("eng-UD_English-EWT model not installed "
          "(lima_models -i eng-UD_English-EWT)");

  // The package, its rules compiled by an analyzer created before LIMA_MODEX
  // is set (it would otherwise look for the rules to compile)
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QDir(dir.path()).mkpath("ModexPackageTest/resources/ModexPackageTest");
  const auto package = dir.filePath("ModexPackageTest");
  QFile conf(package + "/ModexPackageTest-modex.xml");
  QVERIFY(conf.open(QIODevice::WriteOnly));
  conf.write(packageConfig);
  conf.close();
  QFile rules(dir.filePath("rules-ud.rules"));
  QVERIFY(rules.open(QIODevice::WriteOnly));
  rules.write("set encoding=utf8\nusing groups PKGTEST\n"
              "set defaultAction=>CreateSpecificEntity()\n"
              "gizmotron:::PKGTEST.THING:\n"
              "+PythonConstraint(trigger.1,\"modexpackagetest_actions:is_gizmo\")\n"
              "=>PythonAction(\"modexpackagetest_actions:mark\")\n");
  rules.close();
  QFile actions(package + "/modexpackagetest_actions.py");
  QVERIFY(actions.open(QIODevice::WriteOnly));
  actions.write(packageActions);
  actions.close();
  qunsetenv("LIMA_MODEX");
  {
    LimaAnalyzer compiler("ud", "empty", "");
    QVERIFY2(!compiler.error, compiler.errorMessage.c_str());
    QVERIFY(compiler.addEntityType("PKGTEST", "THING"));
    QVERIFY2(compiler.compileRules(
               "ud", rules.fileName().toStdString(),
               (package + "/resources/ModexPackageTest/rules-ud.bin").toStdString()),
             compiler.errorMessage.c_str());
  }

  qputenv("LIMA_MODEX", package.toUtf8());
  // Twice: an analyzer created again finds the package and its pipeline too
  for (int i = 0; i < 2; i++)
  {
    LimaAnalyzer lima("ud", "deepud,deepud-pkgtest", "", "", "", meta);
    QVERIFY2(!lima.error, lima.errorMessage.c_str());

    auto result = lima.analyzeText(text, "ud", "deepud-pkgtest", meta);
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(result.find("NE=B-PKGTEST.THING") != std::string::npos,
             result.c_str());
    // The Python functions of the package are found and set a feature
    QVERIFY2(result.find("NE-origin=python-gizmotron") != std::string::npos,
             result.c_str());

    // The pipelines of LIMA are not changed
    result = lima.analyzeText(text, "ud", "deepud", meta);
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY(!result.empty());
    QVERIFY2(result.find("PKGTEST") == std::string::npos, result.c_str());
  }
  qunsetenv("LIMA_MODEX");
}
