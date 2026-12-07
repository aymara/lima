// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/**
 * @file       pythonConstraintFunctions.h
 * @brief      ModEx constraints and actions written in Python (#251)
 *
 * In a rules file:
 *
 *     +PythonConstraint(trigger.1,"mymodule:is_valid")
 *     +PythonConstraint(left.1,trigger.1,"mymodule:agree")
 *     =>PythonAction("mymodule:normalize")
 *
 * The complement names the Python function, "module:function" (or
 * "module.function"). The module is searched in sys.path, PYTHONPATH and the
 * ModEx packages directories. See docs/reference/modex-rules.md.
 *
 * Python is used only when a rule calls the function: compiling rules does
 * not need it.
 */

#ifndef LIMA_AUTOMATON_PYTHONCONSTRAINTFUNCTIONS_H
#define LIMA_AUTOMATON_PYTHONCONSTRAINTFUNCTIONS_H

#include "AutomatonExport.h"
#include "constraintFunction.h"

namespace Lima {
namespace LinguisticProcessing {
namespace Automaton {

#define PythonConstraintId "PythonConstraint"
#define PythonActionId "PythonAction"

/** Calls a Python function on one or two tokens of the match: it returns
 * whether the constraint holds (truth value). An exception is logged and
 * makes the constraint fail. */
class LIMA_AUTOMATON_EXPORT PythonConstraint : public ConstraintFunction
{
public:
  PythonConstraint(MediaId language, const LimaString& complement);
  ~PythonConstraint() override = default;

  bool operator()(const LinguisticAnalysisStructure::AnalysisGraph& graph,
                  const LinguisticGraphVertex& vertex,
                  AnalysisContent& analysis) const override;
  bool operator()(const LinguisticAnalysisStructure::AnalysisGraph& graph,
                  const LinguisticGraphVertex& v1,
                  const LinguisticGraphVertex& v2,
                  AnalysisContent& analysis) const override;

private:
  std::string m_function;
};

/** Calls a Python function on the recognized expression. The function may
 * change match.features, the features of the entity to be created; it
 * rejects the match by returning False. An exception is logged and rejects
 * the match. */
class LIMA_AUTOMATON_EXPORT PythonAction : public ConstraintFunction
{
public:
  PythonAction(MediaId language, const LimaString& complement);
  ~PythonAction() override = default;

  bool operator()(RecognizerMatch& match, AnalysisContent& analysis) const override;
  bool actionNeedsRecognizedExpression() override { return true; }

private:
  std::string m_function;
};

} // namespace Automaton
} // namespace LinguisticProcessing
} // namespace Lima

#endif
