// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef LIMA_DEEPLIMAUNITS_RNNTOKENIZER_ABBREVIATIONREPAIR_H
#define LIMA_DEEPLIMAUNITS_RNNTOKENIZER_ABBREVIATIONREPAIR_H

#include <QtCore/QFile>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QTextStream>

#include <vector>

namespace Lima
{
namespace LinguisticProcessing
{
namespace DeepLimaUnits
{
namespace RnnTokenizer
{

/**
 * Abbreviations that never end a sentence ("Mr.", "Dr."), one per line with
 * their period, '#' starting a comment. Returns an empty set when the file
 * can't be read.
 */
inline QSet<QString> load_abbreviations(const QString& file_name)
{
  QSet<QString> abbreviations;
  QFile file(file_name);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
  {
    return abbreviations;
  }
  QTextStream in(&file);
  while (!in.atEnd())
  {
    auto line = in.readLine();
    const auto comment = line.indexOf(QLatin1Char('#'));
    if (comment >= 0)
    {
      line.truncate(comment);
    }
    line = line.trimmed();
    if (!line.isEmpty())
    {
      abbreviations.insert(line);
    }
  }
  return abbreviations;
}

/**
 * Repairs the segmenter's errors on abbreviations that never end a sentence
 * (aymara/lima#235: sentence-initial "Mr. Best" gave "Mr" "." then a sentence
 * break, so a one-word sentence):
 * - a token followed, without space, by a "." token, the two spelling one of
 *   the abbreviations, are merged into one token;
 * - a sentence ending with one of the abbreviations is joined to the next one.
 *
 * Token has a QString wordText, a QString originalText (the surface of a
 * multiword token, on its first word) and an int start (its position, in
 * QString units). Sentences may come out empty and are then removed.
 */
template <typename Token>
void repair_abbreviations(std::vector<std::vector<Token>>& sentences,
                          const QSet<QString>& abbreviations)
{
  if (abbreviations.isEmpty())
  {
    return;
  }
  const QString dot(QStringLiteral("."));
  auto is_dot_after = [&dot](const Token& tok, const Token& next)
  {
    return next.wordText == dot && next.originalText.isEmpty()
        && next.start == tok.start + tok.wordText.size();
  };

  for (size_t s = 0; s < sentences.size(); ++s)
  {
    auto& sentence = sentences[s];
    for (size_t i = 0; i < sentence.size(); ++i)
    {
      if (!sentence[i].originalText.isEmpty())
      {
        continue;
      }
      if (abbreviations.contains(sentence[i].wordText + dot))
      {
        if (i + 1 < sentence.size())
        {
          if (is_dot_after(sentence[i], sentence[i + 1]))
          {
            sentence[i].wordText += dot;
            sentence.erase(sentence.begin() + i + 1);
          }
        }
        else if (s + 1 < sentences.size() && !sentences[s + 1].empty()
                 && is_dot_after(sentence[i], sentences[s + 1].front()))
        {
          sentence[i].wordText += dot;
          sentences[s + 1].erase(sentences[s + 1].begin());
        }
      }
      // The abbreviation ends its sentence: the next non-empty one continues
      // it (erasing after s keeps the reference to sentence valid)
      if (i + 1 == sentence.size() && abbreviations.contains(sentence[i].wordText))
      {
        while (s + 1 < sentences.size() && sentences[s + 1].empty())
        {
          sentences.erase(sentences.begin() + s + 1);
        }
        if (s + 1 < sentences.size())
        {
          auto& next = sentences[s + 1];
          sentence.insert(sentence.end(), next.begin(), next.end());
          sentences.erase(sentences.begin() + s + 1);
        }
      }
    }
  }

  for (auto it = sentences.begin(); it != sentences.end();)
  {
    it = it->empty() ? sentences.erase(it) : it + 1;
  }
}

} // namespace RnnTokenizer
} // namespace DeepLimaUnits
} // namespace LinguisticProcessing
} // namespace Lima

#endif
