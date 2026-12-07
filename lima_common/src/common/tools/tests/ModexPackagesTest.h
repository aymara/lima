// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef MODEXPACKAGESTEST_H
#define MODEXPACKAGESTEST_H

#include <QObject>
#include <QTemporaryDir>

/** The discovery of the ModEx packages and their place in the configuration
 * and resources directories lists (#125) */
class ModexPackagesTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();
    void packagesAreFound();
    void firstPackageOfANameWins();
    void packagesComeLastInTheLists();
    void packagesKeepTheInstalledConfiguration();

private:
    QTemporaryDir* m_dir = nullptr;
};

#endif // MODEXPACKAGESTEST_H
