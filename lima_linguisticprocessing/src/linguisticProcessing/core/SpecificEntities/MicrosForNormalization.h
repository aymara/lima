// Copyright 2002-2013 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/************************************************************************
 *
 * @file       MicrosForNormalization.h
 * @author     Romaric Besancon (romaric.besancon@cea.fr)
 * @date       Tue Mar 13 2007
 * copyright   Copyright (C) 2007 by CEA LIST
 * Project     s2lp
 * 
 * @brief      micro categories used for named entity normalization
 * 
 * 
 ***********************************************************************/

#ifndef MICROSFORNORMALIZATION_H
#define MICROSFORNORMALIZATION_H

#include "SpecificEntitiesExport.h"
#include "linguisticProcessing/core/LinguisticResources/AbstractResource.h"
#include <QtCore/QChar>
#include <QtCore/QHash>
#include <QtCore/QString>
#include <map>
#include <set>


namespace Lima {
namespace LinguisticProcessing {
namespace SpecificEntities {

#define MICROSFORNORMALIZATION_CLASSID "MicrosForNormalization"

class LIMA_SPECIFICENTITIES_EXPORT MicrosForNormalization : public AbstractResource
{
  Q_OBJECT
 public:
  MicrosForNormalization(); 
  ~MicrosForNormalization();
  
  void init(Common::XMLConfigurationFiles::GroupConfigurationStructure& unitConfiguration,
            Manager* manager) override;
  
  const std::set<LinguisticCode>* getMicros(const std::string& group);

  /** The decimal separator of the language ('.' or ','), given by the optional
   * decimalSeparator param, or a null char if it is not configured */
  QChar decimalSeparator() const { return m_decimalSeparator; }

  /** The value of a number word ("million": 1000000), from the optional
   * numberWords map, whose keys are lowercase. Used when the lemma of the word
   * is not its numeric value, as with the UD lemmas. 0 if @p word is unknown */
  double numberWordValue(const QString& word) const
  {
    return m_numberWords.value(word.toLower(), 0);
  }

 private:
  std::map<std::string,std::set<LinguisticCode> > m_micros;
  QChar m_decimalSeparator;
  QHash<QString, double> m_numberWords;
};

} // end namespace
} // end namespace
} // end namespace

#endif
