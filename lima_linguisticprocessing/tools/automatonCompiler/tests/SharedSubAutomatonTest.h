// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#ifndef SHAREDSUBAUTOMATONTEST_H
#define SHAREDSUBAUTOMATONTEST_H

#include <QObject>

// Issue #42: sub-automatons defined in a file shared by several rules files
// ("use subautomatons <file>"), and the location of the errors in such a
// file.
class SharedSubAutomatonTest : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void sharedSameAsInline_data();
  void sharedSameAsInline();
  void sharedUsesClassOfRulesFile();
  void errorsAreLocated_data();
  void errorsAreLocated();
};

#endif
