// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/************************************************************************
 *
 * @file       regexTransition.cpp
 * @brief      transition matching the tokens whose surface form matches a
 *             regular expression (rules syntax: re"<regex>", issue #64)
 *
 ***********************************************************************/

#include "regexTransition.h"
#include "common/Data/strwstrtools.h"
#include "linguisticProcessing/LinguisticProcessingCommon.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/Token.h"

#include <sstream>

using namespace Lima::LinguisticProcessing::LinguisticAnalysisStructure;

namespace Lima {
namespace LinguisticProcessing {
namespace Automaton {

QRegularExpression RegexTransition::compile(const LimaString& pattern)
{
  // \w, \d, [[:alpha:]]... cover the letters and digits of all scripts
  return QRegularExpression(pattern,
                            QRegularExpression::UseUnicodePropertiesOption);
}

RegexTransition::RegexTransition():
TransitionUnit(),
m_pattern(),
m_regex()
{
}

RegexTransition::RegexTransition(const LimaString& pattern):
TransitionUnit(),
m_pattern(pattern),
m_regex(compile(pattern))
{
  if (!m_regex.isValid())
  {
    // the rules compiler rejects invalid regexes: the compiled rules file
    // is corrupted or was not produced by it
    AULOGINIT;
    LERROR << "RegexTransition: invalid regex" << pattern << ":"
           << m_regex.errorString() << "; it will match no token";
  }
}

RegexTransition* RegexTransition::clone() const {
  return new RegexTransition(*this);
}

RegexTransition* RegexTransition::create() const {
  return new RegexTransition();
}

TypeTransition RegexTransition::type() const {
  return T_REGEX;
}

std::string RegexTransition::printValue() const {
  std::ostringstream oss;
  oss << "regexT:\"" << Common::Misc::limastring2utf8stdstring(m_pattern) << "\"";
  return oss.str();
}

bool RegexTransition::operator== (const TransitionUnit& t) const {
  if (type() == t.type()
      && m_pattern == static_cast<const RegexTransition&>(t).pattern()) {
    return compareProperties(t);
  }
  return false;
}

bool RegexTransition::
compare(const LinguisticAnalysisStructure::AnalysisGraph& /*graph*/,
        const LinguisticGraphVertex& /*vertex*/,
        AnalysisContent& /*analysis*/,
        const LinguisticAnalysisStructure::Token* token,
        const LinguisticAnalysisStructure::MorphoSyntacticData* /*data*/) const
{
  if (token == nullptr || !m_regex.isValid()) {
    return false;
  }
  return m_regex.match(token->stringForm()).hasMatch();
}

} // end namespace
} // end namespace
} // end namespace
