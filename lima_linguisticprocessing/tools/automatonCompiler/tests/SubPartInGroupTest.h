// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#ifndef SUBPARTINGROUPTEST_H
#define SUBPARTINGROUPTEST_H

#include <QObject>

// Issue #43: the index of an element of a group or of a sub-automaton
// (right.1.3 is the third element of the group or sub-automaton right.1),
// wherever the group or sub-automaton is in the context and whatever its
// pattern. Each rule is compared to the same rule written without the group
// or sub-automaton: the constraint must be on the same word.
// Before the fix:
// - a group whose parsing met a '|' (in it or after it) was flattened in the
//   context: right.1.3 failed with "trying to get a subpart in a unit element"
//   or designated another element;
// - a sub-automaton with other elements in the context was wrapped in an
//   additional level: right.1.2 failed with "subpart index 1 out of group".
class SubPartInGroupTest : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void subPartInGroup_data();
  void subPartInGroup();
  void transitionIdIsConstraintIndex_data();
  void transitionIdIsConstraintIndex();
  void otherSubPartDiffers();
};

#endif
