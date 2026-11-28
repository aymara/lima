// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#ifndef REPETITIONINALTERNATIVETEST_H
#define REPETITIONINALTERNATIVETEST_H

#include <QObject>

// Issue #34: a repetition on one element of an alternative,
// ($NOUN|$PROPN|t_capital_1st{1-3}), must compile as if this element were
// parenthesized, ($NOUN|$PROPN|(t_capital_1st){1-3}), and not as a repetition
// of the whole alternative, ($NOUN|$PROPN|t_capital_1st){1-3}.
class RepetitionInAlternativeTest : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void repetitionOfOneElement();
  void repetitionOfTheAlternativeDiffers();
};

#endif
