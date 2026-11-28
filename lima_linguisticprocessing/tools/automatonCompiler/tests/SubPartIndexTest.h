// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#ifndef SUBPARTINDEXTEST_H
#define SUBPARTINDEXTEST_H

#include <QObject>

// Tests of the indexes of the rule elements used in the constraints (e.g.
// right.1.4), in particular the named indexes defined in the sub-automatons
// (e.g. head=4 in a "define subautomaton" block, then right.1.head).
class SubPartIndexTest : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void initTestCase();
  void numericIndexes_data();
  void numericIndexes();
  void namedIndexes_data();
  void namedIndexes();
  void namedIndexFollowedBySubIndex();
  void unknownNamedIndex();
};

#endif
