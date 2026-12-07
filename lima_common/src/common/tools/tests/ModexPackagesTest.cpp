// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "ModexPackagesTest.h"
#include "common/tools/FileUtils.h"

#include <QtTest/QTest>
#include <QDir>
#include <QFile>

using namespace Lima::Common::Misc;

QTEST_GUILESS_MAIN ( ModexPackagesTest );

namespace
{
// Creates the package name in the directory parent, with a resources
// subdirectory if resources is true, and returns its path
QString makePackage(const QString& parent, const QString& name,
                    bool resources = true)
{
  QDir dir(parent);
  dir.mkpath(name);
  QFile conf(dir.absoluteFilePath(name + "/" + name + "-modex.xml"));
  conf.open(QIODevice::WriteOnly);
  conf.write("<modulesConfig/>\n");
  conf.close();
  if (resources)
  {
    dir.mkpath(name + "/resources/" + name);
  }
  return QDir::cleanPath(dir.absoluteFilePath(name));
}
}

void ModexPackagesTest::init()
{
  m_dir = new QTemporaryDir();
  QVERIFY(m_dir->isValid());
  qputenv("XDG_DATA_HOME", m_dir->filePath("xdg").toUtf8());
  qunsetenv("LIMA_MODEX");
  qunsetenv("LIMA_CONF");
  qunsetenv("LIMA_RESOURCES");
  qunsetenv("LIMA_DIST");
}

void ModexPackagesTest::cleanup()
{
  delete m_dir;
  m_dir = nullptr;
}

void ModexPackagesTest::packagesAreFound()
{
  QVERIFY(modexPackagesDirectories().isEmpty());

  auto installed = m_dir->filePath("xdg/lima/modex");
  auto b = makePackage(installed, "B");
  auto a = makePackage(installed, "A");
  // not a package: no NotAPackage-modex.xml
  QDir(installed).mkpath("NotAPackage");
  // LIMA_MODEX: a package directly, then a directory of packages
  auto own = makePackage(m_dir->filePath("own"), "Own");
  auto other = makePackage(m_dir->filePath("others"), "Other");
  qputenv("LIMA_MODEX", (own + LIMA_PATH_SEPARATOR
                         + m_dir->filePath("others")).toUtf8());

  QCOMPARE(modexPackagesDirectories(), QStringList({own, other, a, b}));
}

void ModexPackagesTest::firstPackageOfANameWins()
{
  makePackage(m_dir->filePath("xdg/lima/modex"), "A");
  auto mine = makePackage(m_dir->filePath("mine"), "A");
  qputenv("LIMA_MODEX", mine.toUtf8());

  QCOMPARE(modexPackagesDirectories(), QStringList({mine}));
}

void ModexPackagesTest::packagesComeLastInTheLists()
{
  auto installed = m_dir->filePath("xdg/lima/modex");
  auto a = makePackage(installed, "A");
  auto b = makePackage(installed, "B", false);
  QDir(m_dir->path()).mkpath("conf");
  QDir(m_dir->path()).mkpath("res");
  auto conf = m_dir->filePath("conf");
  auto res = m_dir->filePath("res");

  auto configDirs = buildConfigurationDirectoriesList(QStringList({"lima"}),
                                                      QStringList({conf}));
  QCOMPARE(configDirs, QStringList({conf, a, b}));

  auto resourcesDirs = buildResourcesDirectoriesList(QStringList({"lima"}),
                                                     QStringList({res}));
  // B has no resources directory
  QCOMPARE(resourcesDirs.mid(resourcesDirs.indexOf(res)),
           QStringList({res, a + "/resources"}));
}

void ModexPackagesTest::packagesKeepTheInstalledConfiguration()
{
  // Without LIMA_CONF nor explicit directories, the installed configuration
  // is used: the packages must not make LIMA believe it got a directory
  auto a = makePackage(m_dir->filePath("xdg/lima/modex"), "A");
  auto dist = m_dir->filePath("dist");
  QDir(m_dir->path()).mkpath("dist/share/config/lima");
  qputenv("LIMA_DIST", dist.toUtf8());

  auto configDirs = buildConfigurationDirectoriesList(QStringList({"lima"}));
  QCOMPARE(configDirs.size(), 2);
  QCOMPARE(QDir::cleanPath(configDirs.at(0)),
           QDir::cleanPath(dist + "/share/config/lima"));
  QCOMPARE(configDirs.at(1), a);
}
