// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "pythonConstraintFunctions.h"
#include "pythonRuntime.h"
#include "constraintFunctionFactory.h"
#include "recognizerData.h"

#include "common/Data/strwstrtools.h"
#include "common/MediaticData/mediaticData.h"
#include "linguisticProcessing/LinguisticProcessingCommon.h"
#include "linguisticProcessing/common/linguisticData/languageData.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/MorphoSyntacticData.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/Token.h"

#include <QtCore/QDate>
#include <QtCore/QTime>

#include <algorithm>

using namespace Lima::LinguisticProcessing::LinguisticAnalysisStructure;
using namespace Lima::Common::MediaticData;

namespace Lima {
namespace LinguisticProcessing {
namespace Automaton {

ConstraintFunctionFactory<PythonConstraint> PythonConstraintFactory(PythonConstraintId);
ConstraintFunctionFactory<PythonAction> PythonActionFactory(PythonActionId);

namespace {

std::string functionName(const LimaString& complement, const char* kind)
{
  auto name = complement.trimmed();
  if (name.isEmpty())
  {
    AULOGINIT;
    LIMA_EXCEPTION(kind << ": the Python function to call is missing (\"module:function\")");
  }
  return name.toStdString();
}

Python::TokenInfo tokenInfo(const AnalysisGraph& graph,
                            LinguisticGraphVertex vertex,
                            MediaId language)
{
  Python::TokenInfo info;
  auto token = get(vertex_token, *graph.getGraph(), vertex);
  if (token == nullptr)
    return info;
  info.text = token->stringForm().toStdString();
  info.position = token->position();
  info.length = token->length();
  auto data = get(vertex_data, *graph.getGraph(), vertex);
  if (data != nullptr && !data->empty())
  {
    const auto& sp = MediaticData::single().stringsPool(language);
    info.lemma = sp[(*data)[0].lemma].toStdString();
    const auto& codeManager = static_cast<const Common::MediaticData::LanguageData&>(
        MediaticData::single().mediaData(language)).getPropertyCodeManager();
    info.pos = codeManager.getPropertyManager("MICRO").getPropertySymbolicValue(
        data->firstValue(codeManager.getPropertyAccessor("MICRO")));
  }
  return info;
}

/** Logs the error of a call, once per function and cause */
void logError(const char* kind, const std::string& function,
              const Python::CallResult& result)
{
  if (result.message.empty())
    return;
  AULOGINIT;
  LERROR << kind << function << "failed:" << result.message;
}

bool constraintResult(const std::string& function,
                      const Python::CallResult& result)
{
  logError("PythonConstraint", function, result);
  return result.status == Python::Status::True;
}

} // namespace

PythonConstraint::PythonConstraint(MediaId language, const LimaString& complement)
    : ConstraintFunction(language, complement),
      m_function(functionName(complement, "PythonConstraint"))
{
}

bool PythonConstraint::operator()(const AnalysisGraph& graph,
                                  const LinguisticGraphVertex& vertex,
                                  AnalysisContent& /*analysis*/) const
{
  return constraintResult(m_function, Python::callConstraint(
      m_function, {tokenInfo(graph, vertex, m_language_id)}));
}

bool PythonConstraint::operator()(const AnalysisGraph& graph,
                                  const LinguisticGraphVertex& v1,
                                  const LinguisticGraphVertex& v2,
                                  AnalysisContent& /*analysis*/) const
{
  return constraintResult(m_function, Python::callConstraint(
      m_function, {tokenInfo(graph, v1, m_language_id),
                   tokenInfo(graph, v2, m_language_id)}));
}

PythonAction::PythonAction(MediaId language, const LimaString& complement)
    : ConstraintFunction(language, complement),
      m_function(functionName(complement, "PythonAction"))
{
}

bool PythonAction::operator()(RecognizerMatch& match, AnalysisContent& analysis) const
{
  auto recoData = std::dynamic_pointer_cast<ApplyRecognizer::RecognizerData>(
      analysis.getData("RecognizerData"));

  Python::MatchInfo info;
  info.text = match.getString().toStdString();
  try
  {
    info.type = MediaticData::single().getEntityName(match.getType()).toStdString();
  }
  catch (const LimaException&)
  {
    // no type (yet)
  }
  info.language = MediaticData::single().media(m_language_id);
  info.position = match.positionBegin();
  info.length = match.length();
  const auto& graph = *match.getGraph();
  for (const auto& element: match)
  {
    if (element.isKept())
      info.tokens.push_back(tokenInfo(graph, element.getVertex(), m_language_id));
  }
  for (const auto& feature: match.features())
    info.features.emplace_back(feature.getName(), feature.getValueString());
  if (recoData != nullptr)
  {
    for (const auto& feature: recoData->getEntityFeatures())
      info.storedFeatures.emplace_back(feature.getName(), feature.getValueString());
  }

  auto result = Python::callAction(m_function, info);
  logError("PythonAction", m_function, result);
  if (result.status == Python::Status::Error)
    return false;

  // The changes of match.features are applied to the features of the entity
  auto& features = match.features();
  for (const auto& change: result.changes)
  {
    auto value = QString::fromStdString(change.value);
    // the value of the entity, its normalized form, is always a string
    auto kind = change.name == DEFAULT_ATTRIBUTE && change.kind != 'x'
        ? 's' : change.kind;
    switch (kind)
    {
      case 'x':
        features.erase(std::remove_if(features.begin(), features.end(),
                                      [&change](const EntityFeature& f)
                                      { return f.getName() == change.name; }),
                       features.end());
        break;
      case 'i':
        features.setFeature(change.name, value.toInt());
        break;
      case 'f':
        features.setFeature(change.name, value.toDouble());
        break;
      case 'd':
        features.setFeature(change.name, QDate::fromString(value, Qt::ISODate));
        break;
      case 't':
        features.setFeature(change.name, QTime::fromString(value, Qt::ISODate));
        break;
      default:
        features.setFeature(change.name, value);
    }
  }
  return result.status == Python::Status::True;
}

} // namespace Automaton
} // namespace LinguisticProcessing
} // namespace Lima
