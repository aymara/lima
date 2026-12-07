// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#ifndef REGEXUNITTEST_H
#define REGEXUNITTEST_H

#include <QObject>

// Issue #64: the units re"<regex>", matching the tokens whose form matches a
// regex, and the negated units they rely on.
class RegexUnitTest : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void regexTransitions_data();
  void regexTransitions();
  void notALiteral();
  void errorsAreLocated_data();
  void errorsAreLocated();
  void negatedUnits();
};

#endif
