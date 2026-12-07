// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef LIMAANALYZERTESTMODEXPACKAGE_H
#define LIMAANALYZERTESTMODEXPACKAGE_H

#include <QtTest/QTest>

/** A ModEx package found through LIMA_MODEX by the analyzers (#125). In its
 * own program: LIMA_MODEX must be set before the analyzers are created, and
 * they share the process-wide configuration. Its rules call Python functions
 * of the package (#251). */
class LimaAnalyzerTestModexPackage: public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void test_package_pipeline();
};

#endif // LIMAANALYZERTESTMODEXPACKAGE_H
