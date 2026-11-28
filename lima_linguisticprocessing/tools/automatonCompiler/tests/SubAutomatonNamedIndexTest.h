// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#ifndef SUBAUTOMATONNAMEDINDEXTEST_H
#define SUBAUTOMATONNAMEDINDEXTEST_H

#include <QObject>

// Compiles with compile-rules the same rule written with a numeric index
// (right.1.2) and with a named index of its sub-automaton (head=2 or
// index head=2, then right.1.head): the compiled rules must be identical.
class SubAutomatonNamedIndexTest : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void namedIndexes_data();
  void namedIndexes();
  void otherIndexDiffers();
};

#endif
