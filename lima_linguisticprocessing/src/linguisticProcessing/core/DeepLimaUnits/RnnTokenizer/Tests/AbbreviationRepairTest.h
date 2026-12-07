// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef ABBREVIATIONREPAIRTEST_H
#define ABBREVIATIONREPAIRTEST_H

#include <QtTest/QTest>

class AbbreviationRepairTest: public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void test_load();
  void test_split_then_break();
  void test_break_between_split();
  void test_whole_token_break();
  void test_mid_sentence_split();
  void test_not_contiguous();
  void test_other_abbreviations_untouched();
  void test_end_of_text();
};

#endif // ABBREVIATIONREPAIRTEST_H
