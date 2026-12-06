// Copyright 2002-2013 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/************************************************************************
 *
 * @file       NormalizeNumber.cpp
 * @author     Besancon Romaric (romaric.besancon@cea.fr)
 * @date       Tue Jun 13 2006
 * copyright   Copyright (C) 2006-2012 by CEA LIST
 *
 ***********************************************************************/

#include "NormalizeNumber.h"
#include "NormalizationUtils.h"
#include "MicrosForNormalization.h"
#include "linguisticProcessing/core/Automaton/SpecificEntityAnnotation.h"
#include "common/Data/strwstrtools.h"
#include "linguisticProcessing/common/annotationGraph/AnnotationData.h"
#include "linguisticProcessing/core/LinguisticResources/LinguisticResources.h"
#include "linguisticProcessing/core/Automaton/automatonCommon.h"
#include "linguisticProcessing/core/Automaton/constraintFunctionFactory.h"
#include <cmath>

#include <QtCore/QRegularExpression>

using namespace Lima::Common::MediaticData;
using namespace Lima::Common::AnnotationGraphs;
using namespace Lima::LinguisticProcessing::LinguisticAnalysisStructure;
using namespace Lima::LinguisticProcessing::Automaton;
using namespace std;

namespace Lima {
namespace LinguisticProcessing {
namespace SpecificEntities {

#define NUMVALUE_FEATURE_NAME "numvalue"
#define UNIT_FEATURE_NAME "unit"

//**********************************************************************
// factories for actions defined in this file
Automaton::ConstraintFunctionFactory<NormalizeNumber>
NormalizeNumberFactory(NormalizeNumberId);

//**********************************************************************
NormalizeNumber::
NormalizeNumber(MediaId language,
                const LimaString& complement):
Automaton::ConstraintFunction(language,complement),
m_language(language),
m_normalizationResource(nullptr),
m_microsForNumber(nullptr),
m_microsForUnit(nullptr),
m_microsForConjunction(nullptr),
m_microAccessor(nullptr)
{
  m_microAccessor=&(static_cast<const Common::MediaticData::LanguageData&>(Common::MediaticData::MediaticData::single().mediaData(language)).getPropertyCodeManager().getPropertyAccessor("MICRO"));

  if (language != UNDEFLANG) {
    try {
      auto res = LinguisticResources::single().getResource(language,"microsForNumberNormalization");
      auto micros = std::dynamic_pointer_cast<MicrosForNormalization>(res);
      m_microsForNumber=micros->getMicros("NumberMicros");
      m_microsForUnit=micros->getMicros("UnitMicros");
      m_microsForConjunction=micros->getMicros("ConjCoordMicros");
      m_decimalSeparator=micros->decimalSeparator();
      m_normalizationResource=micros;
    }
    catch (exception& e) {
      SELOGINIT;
      LWARN << "Exception caught: " << e.what();
      LWARN << "-> micros for number normalization are not initialized";
    }
  }
}

/***********************************************************************/
// specific helper functions for the normalization of numbers
// not part of the class: are language independant

// some local typedefs
 // use a single double: is 0, indicates it is a conjunction
typedef double NumberPart;
// current state: must add or multiply with following value
typedef enum { ADDITIVE, MULTIPLICATIVE } NumberNormalizationMode;

bool isFraction(Token* t);
bool isDigitsNumber(Token* t);
bool isGroupedNumber(const LimaString& str);
int leadingDigitsCount(const LimaString& str);
bool isMultiplierNumber(double n);
double computeNumberValue(vector<NumberPart>& m,
                          vector<NumberPart>::iterator itBegin,
                          vector<NumberPart>::iterator itEnd,
                          NumberNormalizationMode mode=ADDITIVE);
void addWordValue(vector<NumberPart>& values, double value,
                  bool previousIsWord);

double NormalizeNumber::
getNumberValue(Token* t,MorphoSyntacticData* data) const
{
  if (isDigitsNumber(t))
  { // t is in numeric format
    return digitsValue(t->stringForm(), m_decimalSeparator);
  }

  // get the normalized form : contains the numeric form
  // (normalized form corresponding to a macro_micro identifying a number)
  MorphoSyntacticData::const_iterator
    it=data->begin(),
    it_end=data->end();
  for (; it!=it_end; it++) {
    if (testMicroCategory(m_microsForNumber,m_microAccessor,(*it).properties)) {
      const LimaString& str=
        Common::MediaticData::MediaticData::single().stringsPool(m_language)[(*it).normalizedForm];
      bool ok;
      double d = str.toDouble(&ok);
      if(ok) {
#ifdef DEBUG_LP
        SELOGINIT;
        LDEBUG << "getNumberValue of " << t->stringForm() << ". Found number "<< d;
#endif
        return d;
      }
    }
  }

  // the lemma is not the numeric value (UD lemmas: "millions" -> "million"):
  // value of the form or of a lemma in the number words of the language
  if (m_normalizationResource != nullptr) {
    double d = m_normalizationResource->numberWordValue(t->stringForm());
    for (it=data->begin(); d == 0 && it!=it_end; it++) {
      d = m_normalizationResource->numberWordValue(
        Common::MediaticData::MediaticData::single().stringsPool(m_language)[(*it).normalizedForm]);
    }
    if (d == 0) {
      d = hyphenatedNumberValue(t->stringForm());
    }
    if (d != 0) {
#ifdef DEBUG_LP
      SELOGINIT;
      LDEBUG << "getNumberValue of " << t->stringForm() << ". Found number word "<< d;
#endif
      return d;
    }
  }
#ifdef DEBUG_LP
  SELOGINIT;
  LDEBUG << "getNumberValue of " << t->stringForm() << ". Could not read number.";
#endif
  return 0;
}

// The value of a compound number word (twenty-one, quatre-vingt-dix-neuf,
// vingt-et-un) from the values of its parts. A part that is not a number word
// is a conjunction, except the first and the last ones: then the word is not
// a number (0)
double NormalizeNumber::
hyphenatedNumberValue(const LimaString& form) const
{
  const auto parts = form.split(QChar('-'));
  if (parts.size() < 2) {
    return 0;
  }
  vector<NumberPart> values;
  bool previousIsWord = false;
  for (int i = 0; i < parts.size(); i++) {
    double value = m_normalizationResource->numberWordValue(parts[i]);
    if (value == 0) {
      if (i == 0 || i == parts.size() - 1) {
        return 0;
      }
      values.push_back(0.0);
      previousIsWord = false;
    }
    else {
      addWordValue(values, value, previousIsWord);
      previousIsWord = true;
    }
  }
  return computeNumberValue(values, values.begin(), values.end());
}

/***********************************************************************/
// normalization of a number
/***********************************************************************/
bool NormalizeNumber::
operator()(RecognizerMatch& m,
           AnalysisContent& analysis) const
{
#ifdef DEBUG_LP
  SELOGINIT;
  LDEBUG << "NormalizeNumber " << m;
#endif

  // annotation data is used to get numeric value of already recognized number entities
  auto annotationData = std::dynamic_pointer_cast< AnnotationData >(analysis.getData("AnnotationData"));

  vector<NumberPart> values;
  // the last value is the one of a number word (not of digits, nor of an
  // entity): the next word can be joined to it (vingt deux)
  bool previousIsWord = false;

  // Consecutive numbers written with digits that are groups of three digits
  // of the same number ("12 345,6"), or separated by a comma or dot token
  // ("1,234 , 567", "338.967 , 50"), are concatenated before being valued,
  // if they form a well-formed number. Otherwise ("2.5 , 3", "1 23,456"),
  // they are valued separately.
  LimaString digits; // the tokens, digit ones separated by a space
  std::vector<LimaString> digitParts; // the digit tokens
  auto endsWithSeparator = [&]() {
    return digits.endsWith(QChar(',')) || digits.endsWith(QChar('.'));
  };
  auto flushDigits = [&]() {
    if (endsWithSeparator()) {
      digits.chop(1);
    }
    if (digitParts.size() == 1 || isGroupedNumber(digits)) {
      values.push_back(digitsValue(digits, m_decimalSeparator));
    }
    else {
      for (const auto& part: digitParts) {
        values.push_back(digitsValue(part, m_decimalSeparator));
      }
    }
    if (!digits.isEmpty()) {
      previousIsWord = false;
    }
    digits.clear();
    digitParts.clear();
  };

  // a first pass on the match to eliminate what isn't a number
  for (RecognizerMatch::iterator it=m.begin(),it_end=m.end();
       it!=it_end; it++) {

    if (! (*it).isKept()) {
      continue;
    }

    // find if vertex is a specific entity of type number
    // in this case, get the numeric value from the features
    bool hasNumericValue(false);
    std::vector<NumberPart> entityValues;
    std::set< AnnotationGraphVertex > matches = annotationData->matches(m.getGraph()->getGraphId(),(*it).m_elem.first,"annot");
    for (std::set< AnnotationGraphVertex >::const_iterator annot = matches.begin(),
           annot_end=matches.end(); annot != annot_end; annot++) {
      if (annotationData->hasAnnotation(*annot, Common::Misc::utf8stdstring2limastring("SpecificEntity"))) {
#ifdef DEBUG_LP
        LDEBUG << "NormalizeNumber: vertex " << (*it).m_elem.first << " has specific entity annotation";
#endif
        const SpecificEntityAnnotation* se =
          annotationData->annotation(*annot, Common::Misc::utf8stdstring2limastring("SpecificEntity")).
          pointerValue<SpecificEntityAnnotation>();
        const EntityFeatures& features=se->getFeatures();
        for (EntityFeatures::const_iterator f=features.begin(),f_end=features.end();
             f!=f_end; f++) {
#ifdef DEBUG_LP
          LDEBUG << "NormalizeNumber: looking at feature " << (*f).getName();
#endif
          if ((*f).getName()==NUMVALUE_FEATURE_NAME) {
            try {
              double value=boost::any_cast<double>((*f).getValue());
#ifdef DEBUG_LP
              LDEBUG << "NormalizeNumber: add value " << value;
#endif
              entityValues.push_back(value);
              hasNumericValue=true;
            }
            catch (const boost::bad_any_cast& e) {
              // check if it is a string containing a number (may be the case if a setEntityFeature
              // has been used explicitely in a rule
              std::string strval=(*f).getValueString();
              char *end;
              double val = std::strtod(strval.c_str(), &end);
              if (val!=0 || strval=="0") {
                entityValues.push_back(val);
                hasNumericValue=true;
              }
              else {
                SELOGINIT;
                LERROR << "Error: failed to get numeric value for feature" << (*f).getName() << ":" << (*f).getValueString();
              }
            }
          }
        }
      }
    }
    if (hasNumericValue) {
      // the digits before the entity come before its value
      flushDigits();
      values.insert(values.end(), entityValues.begin(), entityValues.end());
      previousIsWord = false;
      continue;
    }
    // find the numeric value in the normalization form of tokens
    Token* t = m.getToken(it);
    MorphoSyntacticData* data = m.getData(it);
    const auto& form = t->stringForm();
    if (isDigitsNumber(t)) {
      // a group continues the number if this one has no decimal part yet
      if (!digits.isEmpty() && !endsWithSeparator()
          && (digits.contains(QChar(',')) || digits.contains(QChar('.'))
              || leadingDigitsCount(form) != 3)) {
        flushDigits();
      }
      if (!digits.isEmpty() && !endsWithSeparator()) {
        digits += QChar(' ');
      }
      digits += form;
      digitParts.push_back(form);
      continue;
    }
    if (!digits.isEmpty() && !endsWithSeparator()
        && (form == QLatin1String(",") || form == QLatin1String("."))) {
      digits += form;
      continue;
    }
    flushDigits();
    double value=getNumberValue(t,data);
    if (value != 0.0) { // it is a number
      addWordValue(values, value, previousIsWord);
      previousIsWord = true;
    }
    else if (testMicroCategory(m_microsForConjunction,m_microAccessor,data)) {
      // conjunction needed to compute the value
      values.push_back(0.0);
      previousIsWord = false;
    }
    else if (testMicroCategory(m_microsForUnit,m_microAccessor,data)) {
#ifdef DEBUG_LP
      LDEBUG << "NormalizeNumber: add feature UNIT " << t->stringForm();
#endif
      m.features().addFeature(UNIT_FEATURE_NAME,t->stringForm());
    }
    // ignore other non numbers (can be % or "de"...)
  }

  flushDigits();

  if (values.empty()) {
    SELOGINIT;
    LWARN << "Warning: cannot normalize number \"" <<  m.getString()
          << "\": no numeric information available for components";
    m.features().setFeature(NUMVALUE_FEATURE_NAME,(double)0.0);
    // return true even if value could not be computed: a value has been set in
    // features
    return true;
  }

  // then compute the number
  double number=computeNumberValue(values,values.begin(),values.end());
#ifdef DEBUG_LP
  LDEBUG << "NormalizeNumber: add feature NUMVALUE " << number;
#endif
  m.features().setFeature(NUMVALUE_FEATURE_NAME,number);
  // the recognizer has already set the value (normalized form of the match):
  // keep it, it is the one the annotation and the completion use (#258)
  if (m.features().find(DEFAULT_ATTRIBUTE) == m.features().end()) {
    m.features().setFeature(DEFAULT_ATTRIBUTE,m.getString());
  }
  return true;
}

//**********************************************************************
// definitions of helper functions
bool isDigitsNumber(Token* t) {
  switch(t->status().getNumeric()) {
  case T_INTEGER:
  case T_COMMA_NUMBER:
  case T_DOT_NUMBER: return true;
  default: return false;
  }
}

// A number of several tokens: digits with an optional decimal part, or groups
// of three digits after a first one of one to three digits, all separated by
// the same space, comma or dot, with an optional decimal part whose separator
// is not the group one (12 345,6 1,234,567 338.967,50; not 2.5,3 nor 1 23,456)
bool isGroupedNumber(const LimaString& str) {
  static const QRegularExpression reSimple("^\\d+([.,]\\d+)?$");
  static const QRegularExpression reGroups(
    "^\\d{1,3}([ \\x{00A0}\\x{202F},.])\\d{3}(\\1\\d{3})*(([.,])\\d+)?$");
  if (reSimple.match(str).hasMatch()) {
    return true;
  }
  auto match = reGroups.match(str);
  return match.hasMatch() && match.captured(1) != match.captured(4).left(1);
}

int leadingDigitsCount(const LimaString& str) {
  int i = 0;
  while (i < str.size() && str.at(i).isDigit()) {
    i++;
  }
  return i;
}

bool isFraction(Token* t) {
  const TStatus& status=t->status();
  return (status.getNumeric() == T_FRACTION);
}

double NormalizeNumber::digitsValue(const LimaString& str,
                                    QChar decimalSeparator)
{
  LimaString number;
  for (const auto& c: str) {
    if (c != QChar(' ') && c != QChar(0x00A0) && c != QChar(0x202F)) {
      number += c;
    }
  }
  const auto commas = number.count(QChar(','));
  const auto dots = number.count(QChar('.'));
  QChar decimal;
  if (commas > 0 && dots > 0) {
    // 1,234.5 or 1.234,5: the last separator is the decimal one
    decimal = number.lastIndexOf(QChar(',')) > number.lastIndexOf(QChar('.'))
        ? QChar(',') : QChar('.');
  }
  else if (commas == 1 || dots == 1) {
    QChar separator = commas == 1 ? QChar(',') : QChar('.');
    // 1,234 is a number with a group separator, unless the comma is the
    // decimal separator of the language
    if (number.size() - number.indexOf(separator) - 1 != 3
        || separator == decimalSeparator) {
      decimal = separator;
    }
  }
  // else no separator, or several ones: they are group separators
  for (const auto& separator: {QChar(','), QChar('.')}) {
    if (separator != decimal) {
      number.remove(separator);
    }
  }
  if (!decimal.isNull()) {
    number.replace(decimal, QChar('.'));
  }
  bool ok = false;
  double value = number.toDouble(&ok);
  return ok ? value : 0;
}

// Adds the value of a number word to the parts of a number. The sequences of
// words without multiplier nor conjunction are joined to the previous word: a
// unit after a ten (vingt deux, twenty-seven, dix-sept), 10 to 19 after 60 or
// 80 (soixante-dix-neuf, quatre-vingt-onze) and 20 after 4 (quatre-vingts).
// The other parts are kept apart, as computeNumberValue does not add them up
void addWordValue(vector<NumberPart>& values, double value,
                  bool previousIsWord)
{
  if (previousIsWord && !values.empty()) {
    double& previous = values.back();
    const bool isTen = previous >= 10 && previous <= 90
        && std::fmod(previous, 10) == 0;
    const bool isUnit = value >= 1 && value <= 9 && std::floor(value) == value;
    const bool isTeen = value >= 10 && value <= 19
        && std::floor(value) == value;
    if ((isTen && isUnit)
        || ((previous == 60 || previous == 80) && isTeen)) {
      previous += value;
      return;
    }
    if (previous == 4 && value == 20) {
      previous = 80;
      return;
    }
  }
  values.push_back(value);
}

// !!! I doubt that this is language independant !!!...
bool isMultiplierNumber(double n) {
  if (n==100     ||
      n==1000    ||
      n==1000000 ||
      n==1000000000 ||
      n==1000000000000) {
    return true;
  }
  return false;
}

// recursive function to compute the value of a composed number
// (for instance "trente trois mille vingt et un" or "22 millions")
double computeNumberValue(vector<NumberPart>& m,
                          vector<NumberPart>::iterator itBegin,
                          vector<NumberPart>::iterator itEnd,
                          NumberNormalizationMode mode)
{

  if (itBegin == itEnd) { // neutral element
    switch(mode) {
    case ADDITIVE: return 0;
    case MULTIPLICATIVE: return 1;
    }
  }

  vector<NumberPart>::iterator tmp(itBegin);
  if (++tmp == itEnd) { // single element
    return *itBegin;
  }

  // search for multipliers -> find the biggest
  // (the biggest is not always the first : trois cent douze mille)
  vector<NumberPart>::iterator ConjunctionPosition(itEnd);
  vector<NumberPart>::iterator biggestMultiplier(itEnd);
  double biggestMultiplierValue(0);

  for (vector<NumberPart>::iterator i(itBegin); i!=itEnd; i++) {
    double value=*i;
    if (*i==0) {
      // is conjunction
      ConjunctionPosition=i;
    }
    if (isMultiplierNumber(value)) {
      if (value > biggestMultiplierValue) {
        biggestMultiplier = i;
        biggestMultiplierValue = value;
      }
    }
  }

  // if there is a multiplier
  if (biggestMultiplier != itEnd) {
    const double d= (computeNumberValue(m,itBegin,biggestMultiplier,MULTIPLICATIVE)*
            biggestMultiplierValue
            +computeNumberValue(m,biggestMultiplier+1,itEnd));
    return d;
  }

  // if there is a conjunction
  if (ConjunctionPosition != itEnd) {
    const double d= ( computeNumberValue(m,itBegin,ConjunctionPosition) +
             computeNumberValue(m,ConjunctionPosition+1,itEnd) );
    return d;
  }
  return 0;
}


} // end namespace
} // end namespace
} // end namespace
