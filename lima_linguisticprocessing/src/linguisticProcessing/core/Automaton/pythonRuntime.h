// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/**
 * @file       pythonRuntime.h
 * @brief      access to a Python interpreter for the Python ModEx functions
 *
 * LIMA is not linked with libpython: the functions of the stable ABI it uses
 * are looked up at run time. In a Python process (aymara.lima), the running
 * interpreter is used. Otherwise (analyzeText...), a libpython is loaded and
 * initialized at the first call of a Python function (LIMA_PYTHON_LIBRARY
 * names it, otherwise the usual names are tried).
 *
 * Python.h is not included: the Python objects are opaque and all the values
 * crossing the boundary are strings or integers. The conversions are done by a
 * small Python module run at initialization (see pythonRuntime.cpp).
 */

#ifndef LIMA_AUTOMATON_PYTHONRUNTIME_H
#define LIMA_AUTOMATON_PYTHONRUNTIME_H

#include "AutomatonExport.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Lima {
namespace LinguisticProcessing {
namespace Automaton {
namespace Python {

/** The token information given to the Python functions */
struct TokenInfo
{
  std::string text;
  std::string lemma;
  std::string pos;
  uint64_t position = 0;
  uint64_t length = 0;
};

/** The match information given to the Python actions */
struct MatchInfo
{
  std::string text;
  std::string type;
  std::string language;
  uint64_t position = 0;
  uint64_t length = 0;
  std::vector<TokenInfo> tokens;
  /** the features of the entity, as (name, value as a string) */
  std::vector<std::pair<std::string, std::string>> features;
  /** the features stored for the normalization actions by SetEntityFeature
   * and the like (RecognizerData), as (name, value as a string) */
  std::vector<std::pair<std::string, std::string>> storedFeatures;
};

/** A change of the entity features made by a Python action */
struct FeatureChange
{
  std::string name;
  /** 's' string, 'i' integer, 'f' float, 'd' date (ISO), 't' time (ISO),
   * 'x' removed */
  char kind = 's';
  std::string value;
};

enum class Status { False, True, Error };

/** The result of a call: status and, on error, the message to log (empty
 * when the same error of the same function was already reported) */
struct CallResult
{
  Status status = Status::Error;
  std::string message;
  std::vector<FeatureChange> changes;
};

/** Calls the constraint @p spec ("module:function") on one or two tokens.
 * Never throws: a missing Python or a Python exception gives Status::Error. */
LIMA_AUTOMATON_EXPORT CallResult callConstraint(const std::string& spec,
                                                const std::vector<TokenInfo>& tokens);

/** Calls the action @p spec ("module:function") on a match. The changes of
 * match.features made by the function are returned in CallResult::changes. */
LIMA_AUTOMATON_EXPORT CallResult callAction(const std::string& spec,
                                            const MatchInfo& match);

} // namespace Python
} // namespace Automaton
} // namespace LinguisticProcessing
} // namespace Lima

#endif
