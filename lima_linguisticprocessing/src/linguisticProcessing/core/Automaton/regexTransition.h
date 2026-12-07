// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/************************************************************************
 *
 * @file       regexTransition.h
 * @brief      transition matching the tokens whose surface form matches a
 *             regular expression (rules syntax: re"<regex>", issue #64)
 *
 ***********************************************************************/

#ifndef REGEXTRANSITION_H
#define REGEXTRANSITION_H

#include "AutomatonExport.h"
#include "transitionUnit.h"

#include <QRegularExpression>

namespace Lima {
namespace LinguisticProcessing {
namespace Automaton {

class LIMA_AUTOMATON_EXPORT RegexTransition : public TransitionUnit
{
 public:
  RegexTransition();
  // the regex is searched in the surface form of the tokens (it is not
  // anchored: use ^ and $ to match the beginning or the end of the form)
  explicit RegexTransition(const LimaString& pattern);
  RegexTransition(const RegexTransition&) = default;
  ~RegexTransition() override = default;
  RegexTransition& operator=(const RegexTransition&) = default;

  // functions inherited from TransitionUnit
  RegexTransition* clone() const override;
  RegexTransition* create() const override;

  TypeTransition type() const override;

  std::string printValue() const override;
  bool operator== (const TransitionUnit&) const override;

  // comparison with elements of texts (tokens)
  bool compare(const LinguisticAnalysisStructure::AnalysisGraph& graph,
               const LinguisticGraphVertex& vertex,
               AnalysisContent& analysis,
               const LinguisticAnalysisStructure::Token* token,
               const LinguisticAnalysisStructure::MorphoSyntacticData* data) const override;

  // specific member functions
  const LimaString& pattern() const { return m_pattern; }

  // the options with which the patterns are compiled (also used by the rules
  // compiler to check them)
  static QRegularExpression compile(const LimaString& pattern);

 private:
  LimaString m_pattern;
  QRegularExpression m_regex;
};

} // end namespace
} // end namespace
} // end namespace

#endif
