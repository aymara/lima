// Copyright 2002-2013 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/************************************************************************
 *
 * @file       NormalizeNumber.h
 * @author     Besancon Romaric (romaric.besancon@cea.fr)
 * @date       Tue Jun 13 2006
 * copyright   Copyright (C) 2006-2012 by CEA LIST
 * Project     s2lp
 * 
 * @brief      action for normalization of number expressions
 * 
 * 
 ***********************************************************************/

#ifndef NORMALIZENUMBER_H
#define NORMALIZENUMBER_H

#include "SpecificEntitiesExport.h"
#include "linguisticProcessing/core/Automaton/constraintFunction.h"

#include <memory>

namespace Lima {
namespace LinguisticProcessing {
namespace SpecificEntities {

class MicrosForNormalization;

//**********************************************************************
// ids of actions defined in this file
#define NormalizeNumberId "NormalizeNumber"

class LIMA_SPECIFICENTITIES_NUMBER_EXPORT NormalizeNumber : public Automaton::ConstraintFunction
{
public:
  NormalizeNumber(MediaId language,
                  const LimaString& complement=LimaString());
  ~NormalizeNumber() {}

  bool operator()(Automaton::RecognizerMatch& m,
                  AnalysisContent& analysis) const override;

  bool actionNeedsRecognizedExpression() override { return true; }

  /** The value of a number written with digits, possibly with groups of three
   * digits separated by spaces, commas or dots, and with a decimal part.
   * A single separator followed by three digits ("1,234", "1.234") is
   * ambiguous: it is a decimal separator if it is @p decimalSeparator and a
   * group separator otherwise (a group separator if @p decimalSeparator is
   * null). */
  static double digitsValue(const LimaString& str, QChar decimalSeparator);

private:
  MediaId m_language;
  QChar m_decimalSeparator;
  std::shared_ptr<MicrosForNormalization> m_normalizationResource;
  const std::set<LinguisticCode>* m_microsForNumber;
  const std::set<LinguisticCode>* m_microsForUnit;
  const std::set<LinguisticCode>* m_microsForConjunction;
  const Common::PropertyCode::PropertyAccessor* m_microAccessor;

  // private member functions
  double getNumberValue(LinguisticAnalysisStructure::Token* t,
                        LinguisticAnalysisStructure::MorphoSyntacticData* data) const;
  double hyphenatedNumberValue(const LimaString& form) const;
};

} // end namespace
} // end namespace
} // end namespace

#endif
