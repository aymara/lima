// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// clazy:skip

#ifndef PYTHONMODEXTEST_H
#define PYTHONMODEXTEST_H

#include <QObject>

// Issue #251: ModEx constraints and actions written in Python
// (PythonConstraint, PythonAction). Rules using them compile without Python;
// the calls go through the Python runtime of the Automaton library, here an
// interpreter embedded in the test (as in analyzeText). The functions are in
// src/python/pymodex_test.py.
class PythonModexTest : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void initTestCase();
  void rulesCompile();
  void constraint_data();
  void constraint();
  void binaryConstraintOrder();
  void actionChangesFeatures();
  void actionReadsStoredFeatures();
  void actionAcceptsByDefault();
  void actionRejects();
  void exceptionReportedOnce();
  void missingModuleReportedOnce();
};

#endif
