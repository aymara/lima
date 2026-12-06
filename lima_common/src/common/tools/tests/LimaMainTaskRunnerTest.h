// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef LIMAMAINTASKRUNNERTEST_H
#define LIMAMAINTASKRUNNERTEST_H

#include <QObject>

class LimaMainTaskRunnerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void returnsTheResult();
    void exceptionIsAnError();
    void unknownExceptionIsAnError();
};

#endif // LIMAMAINTASKRUNNERTEST_H
