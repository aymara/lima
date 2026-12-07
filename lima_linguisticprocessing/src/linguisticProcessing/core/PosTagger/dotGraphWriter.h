// Copyright 2002-2013 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef LIMA_MORPHOLOGICANALYSIS_DOTGRAPHWRITER_H
#define LIMA_MORPHOLOGICANALYSIS_DOTGRAPHWRITER_H

#include "PosTaggerExport.h"
#include "common/MediaProcessors/MediaProcessUnit.h"
#include "ngramMatrices.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/GraphvizWriters.h"

namespace Lima
{
namespace LinguisticProcessing
{

#define DOTGRAPHWRITER_CLASSID "DotGraphWriter"

class LIMA_POSTAGGER_EXPORT DotGraphWriter : public MediaProcessUnit
{

public:
  DotGraphWriter();
  virtual ~DotGraphWriter() = default;

  void init(
    Common::XMLConfigurationFiles::GroupConfigurationStructure& unitConfiguration,
    Manager* manager) override;

  LimaStatusCode process(AnalysisContent& analysis) const override;

protected:

  std::string m_outputSuffix;
  MediaId m_language;
  std::shared_ptr<Lima::LinguisticProcessing::PosTagger::TrigramMatrix> m_trigramMatrix;
  std::shared_ptr<Lima::LinguisticProcessing::PosTagger::BigramMatrix> m_bigramMatrix;
  std::deque<std::string> m_vertexDisplay;
  std::string m_graphId;

  std::map<std::string,std::string> m_graphDotOptions;
  std::map<std::string,std::string> m_nodeDotOptions;
  std::map<std::string,std::string> m_edgeDotOptions;
  
};

} // LinguisticProcessing
} // Lima

#endif
