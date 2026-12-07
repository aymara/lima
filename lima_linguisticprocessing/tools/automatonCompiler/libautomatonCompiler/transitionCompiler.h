// Copyright 2002-2013 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/************************************************************************
*
* File        : transitionCompiler.h
* Project     : Named Entities
* Author      : Besancon Romaric (besanconr@zoe.cea.fr)
* Created on  : Tue Apr  8 2003
* Copyright   : (c) 2003 by CEA
* Version     : $Id: transitionCompiler.h 9081 2008-02-25 18:34:51Z de-chalendarg $
*
* Description : a namespace for functions to build transitions from a
* string
*
************************************************************************/

#ifndef TRANSITIONCOMPILER_H
#define TRANSITIONCOMPILER_H

#include "common/MediaticData/EntityType.h"
#include "linguisticProcessing/core/Automaton/transitionUnit.h"
#include "automatonString.h"

namespace Lima {
namespace LinguisticProcessing {
namespace Automaton {
namespace AutomatonCompiler {

Lima::LinguisticProcessing::Automaton::TransitionUnit* 
  createTransition(const AutomatonString& automatonString,
                   MediaId language, const std::string& id,
                   const std::vector<LimaString>& activeEntityGroups);

/**
 * Lima::LinguisticProcessing::Automaton::TransitionUnit*
  createGazeteerTransition(const AutomatonString& automatonString,
                 MediaId language, const std::string& id,
                 const std::vector<LimaString>& activeEntityGroups,
                 const std::vector<LimaString>& gazeteerAsVectorOfString,
                 const bool keepTrigger);
*/
Lima::LinguisticProcessing::Automaton::TransitionUnit*
  createGazeteerTransition(const LimaString& gazeteerName,
                 MediaId language, const std::string& id,
                 const std::vector<LimaString>& activeEntityGroups,
                 const std::vector<Gazeteer>& gazeteers,
                 const bool keep=true,
                 const bool head=false);

Lima::LinguisticProcessing::Automaton::TransitionUnit* 
  createTransition(const LimaString,
                   MediaId language, const std::string& id,
                   const std::vector<LimaString>& activeEntityGroups,
                   const bool keep=true,
                   const bool neg=false,
                   const std::vector<Constraint>& constraints=
                   std::vector<Constraint>(0),
                   const std::vector<LimaString>& gazeteerAsVectorOfString = std::vector<LimaString>(0) );

/**
 * Regex units re"<regex>" (issue #64).
 *
 * A regex can contain characters of the rules syntax (':', ' ', '(', '|',
 * '{', '$'...): each re"<regex>" literal is therefore replaced, as soon as a
 * line of a rules file is read, by a placeholder re"<n>" that contains none of
 * them, and the regex is kept in a table, where createTransition finds it.
 *
 * A literal begins with re" at the beginning of the line or after one of
 * the characters ' ', '\t', '(', '|', '[', '^', '&', ':', '=' and ends at
 * the next '"' not escaped by a '\' (\" is a '"' in the regex, the other
 * escape sequences are given unchanged to the regex).
 *
 * @param line the line read
 * @param error set to the description of the error if a literal is not
 * closed or is not a valid regex (the line is then returned unchanged)
 * @return the line with its regex literals replaced by placeholders
 */
LimaString replaceRegexLiterals(const LimaString& line, std::string& error);

/** the line with its placeholders replaced by the regex literals (for the
 * error messages) */
LimaString restoreRegexLiterals(const LimaString& line);

Common::MediaticData::EntityType
  resolveEntityName(const LimaString str,
                    const std::vector<LimaString>& activeEntityGroups);
Common::MediaticData::EntityGroupId
  resolveGroupName(const LimaString s,
                   const std::vector<LimaString>& activeEntityGroups);
 
} // end namespace
} // end namespace
} // end namespace
} // end namespace

#endif
