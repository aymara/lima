// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "AbbreviationRepairTest.h"

#include "AbbreviationRepair.h"

#include <QtCore/QStringList>

#include <initializer_list>
#include <utility>

using namespace Lima::LinguisticProcessing::DeepLimaUnits::RnnTokenizer;

QTEST_GUILESS_MAIN(AbbreviationRepairTest)

namespace
{

struct Token
{
  QString wordText;
  QString originalText;
  int start;
};

using Sentences = std::vector<std::vector<Token>>;
using Words = std::initializer_list<std::pair<const char*, int>>;

const QSet<QString> abbreviations = {QStringLiteral("Mr."), QStringLiteral("Mrs.")};

// Sentences built from words and their positions, e.g. {{"Mr", 0}, {".", 2}}
Sentences make(std::initializer_list<Words> sentences)
{
  Sentences result;
  for (const auto& s : sentences)
  {
    result.emplace_back();
    for (const auto& w : s)
    {
      result.back().push_back(Token{QString::fromUtf8(w.first), QString(), w.second});
    }
  }
  return result;
}

// "Mr.@0 Best@4 | ...": the words and their positions, sentences separated by "|"
QString dump(const Sentences& sentences)
{
  QStringList parts;
  for (const auto& s : sentences)
  {
    QStringList words;
    for (const auto& t : s)
    {
      words << QString("%1@%2").arg(t.wordText).arg(t.start);
    }
    parts << words.join(' ');
  }
  return parts.join(" | ");
}

}

void AbbreviationRepairTest::test_load()
{
  const auto loaded = load_abbreviations(QStringLiteral(ABBREVIATIONS_ENG));
  QVERIFY(loaded.contains(QStringLiteral("Mr.")));
  QVERIFY(loaded.contains(QStringLiteral("Dr.")));
  QVERIFY(!loaded.contains(QStringLiteral("St.")));
  for (const auto& a : loaded)
  {
    QVERIFY2(a.endsWith('.') && !a.contains('#') && a == a.trimmed(), qPrintable(a));
  }
  QVERIFY(load_abbreviations(QStringLiteral("/nonexistent/abbreviations.txt")).isEmpty());
}

// "Mr. Best flew." segmented "Mr ." | "Best flew ."
void AbbreviationRepairTest::test_split_then_break()
{
  auto s = make({{{"Mr", 0}, {".", 2}}, {{"Best", 4}, {"flew", 9}, {".", 13}}});
  repair_abbreviations(s, abbreviations);
  QCOMPARE(dump(s), QStringLiteral("Mr.@0 Best@4 flew@9 .@13"));
}

// "Mr" | "." | "Best ."
void AbbreviationRepairTest::test_break_between_split()
{
  auto s = make({{{"Mr", 0}}, {{".", 2}}, {{"Best", 4}, {".", 8}}});
  repair_abbreviations(s, abbreviations);
  QCOMPARE(dump(s), QStringLiteral("Mr.@0 Best@4 .@8"));
}

// "It rained ." | "Mr." | "Best .": the whole token ends a sentence
void AbbreviationRepairTest::test_whole_token_break()
{
  auto s = make({{{"It", 0}, {"rained", 3}, {".", 9}}, {{"Mr.", 11}}, {{"Best", 15}, {".", 19}}});
  repair_abbreviations(s, abbreviations);
  QCOMPARE(dump(s), QStringLiteral("It@0 rained@3 .@9 | Mr.@11 Best@15 .@19"));
}

// "Mrs . Brown said ." in one sentence (no break)
void AbbreviationRepairTest::test_mid_sentence_split()
{
  auto s = make({{{"Mrs", 0}, {".", 3}, {"Brown", 5}, {"said", 11}, {".", 15}}});
  repair_abbreviations(s, abbreviations);
  QCOMPARE(dump(s), QStringLiteral("Mrs.@0 Brown@5 said@11 .@15"));
}

// "Mr ." with a space: not an abbreviation, nothing changes
void AbbreviationRepairTest::test_not_contiguous()
{
  auto s = make({{{"Mr", 0}, {".", 3}}, {{"Best", 5}}});
  const auto before = dump(s);
  repair_abbreviations(s, abbreviations);
  QCOMPARE(dump(s), before);
}

// "etc." may end a sentence: not in the list, nothing changes; nor without a list
void AbbreviationRepairTest::test_other_abbreviations_untouched()
{
  auto s = make({{{"apples", 0}, {"etc", 7}, {".", 10}}, {{"Then", 12}}});
  const auto before = dump(s);
  repair_abbreviations(s, abbreviations);
  QCOMPARE(dump(s), before);
  auto t = make({{{"Mr", 0}, {".", 2}}, {{"Best", 4}}});
  const auto before_t = dump(t);
  repair_abbreviations(t, QSet<QString>());
  QCOMPARE(dump(t), before_t);
}

// The abbreviation ends the text: merged, nothing to join
void AbbreviationRepairTest::test_end_of_text()
{
  auto s = make({{{"I", 0}, {"saw", 2}, {"Mr", 6}}, {{".", 8}}});
  repair_abbreviations(s, abbreviations);
  QCOMPARE(dump(s), QStringLiteral("I@0 saw@2 Mr.@6"));
}
