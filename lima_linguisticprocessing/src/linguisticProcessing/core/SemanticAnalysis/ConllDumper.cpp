// Copyright 2002-2020 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "ConllDumper.h"
#include "common/MediaProcessors/DumperStream.h"
#include "common/time/traceUtils.h"
#include "common/tools/FileUtils.h"
#include "common/Data/strwstrtools.h"
#include "common/MediaticData/mediaticData.h"
#include "common/misc/AbstractAccessByString.h"
#include "common/misc/escaper.h"
#include "common/XMLConfigurationFiles/xmlConfigurationFileExceptions.h"
#include "common/AbstractFactoryPattern/SimpleFactory.h"
#include "linguisticProcessing/LinguisticProcessingCommon.h"
#include "linguisticProcessing/common/annotationGraph/AnnotationGraph.h"
#include "linguisticProcessing/common/annotationGraph/AnnotationData.h"
#include "linguisticProcessing/common/linguisticData/LimaStringText.h"
#include "linguisticProcessing/core/LinguisticProcessors/LinguisticMetaData.h"
#include "linguisticProcessing/core/LinguisticResources/LinguisticResources.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/LinguisticGraph.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/AnalysisGraph.h"
#include "linguisticProcessing/core/TextSegmentation/SegmentationData.h"
#include "linguisticProcessing/core/SyntacticAnalysis/SyntacticData.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/MorphoSyntacticData.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/MorphoSyntacticDataUtils.h"
#include "linguisticProcessing/core/Automaton/SpecificEntityAnnotation.h"
#include "linguisticProcessing/core/SemanticAnalysis/LimaConllTokenIdMapping.h"

#include <QQueue>
#include <QSet>
#include <QStringList>

#include <fstream>
#include <sstream>
#include <common/linguisticData/languageData.h>

using namespace Lima::Common;
using namespace Lima::Common::MediaticData;
using namespace Lima::Common::Misc;
using namespace Lima::Common::PropertyCode;
using namespace Lima::Common::XMLConfigurationFiles;
using namespace Lima::Common::AnnotationGraphs;
using namespace Lima::LinguisticProcessing::SpecificEntities;
using namespace Lima::LinguisticProcessing::SemanticAnalysis;
using namespace Lima::LinguisticProcessing::SyntacticAnalysis;
using namespace Lima::LinguisticProcessing::LinguisticAnalysisStructure;

using MedData = Lima::Common::MediaticData::MediaticData ;
using LangData = Lima::Common::MediaticData::LanguageData;

namespace Lima
{

namespace LinguisticProcessing
{

namespace AnalysisDumpers
{

QStringList FORMATS = {"CoNLL-U", "CoNLL-03"};

// A FORM or LEMMA on one line: a token can span a line break of the text (a
// tokenizer joining "27" and "000" across one), and a newline or a tab there
// breaks the line of the token. A space is valid in a CoNLL-U FORM or LEMMA.
// (Escaping the bytes that are not printable, as before, also escaped every
// non-ASCII UTF-8 byte and left the LEMMA as it was.)
static QString oneLine(QString field)
{
  return field.replace("\r\n", " ").replace('\r', ' ').replace('\n', ' ').replace('\t', ' ');
}

SimpleFactory<MediaProcessUnit,ConllDumper> conllDumperFactory(CONLLDUMPER_CLASSID);

class ConllDumperPrivate
{
  friend class ConllDumper;
  ConllDumperPrivate();

  ~ConllDumperPrivate() = default;

  LimaStatusCode dumpPosGraphVertex(
    std::shared_ptr<DumperStream>& dstream,
    LinguisticGraphVertex v,
    int& tokenId,
    LinguisticGraphVertex vEndDone,
    std::map<LinguisticGraphVertex,int>& segmentationMapping,
    const QString& neType,
    bool first,
    const Automaton::EntityFeatures* parentFeatures = nullptr);

  /** Returns the specific entity recognized on the PosGraph (e.g. by ModEx
   * rules applied after PoS tagging) held by @ref v, nullptr if none.
   */
  const SpecificEntityAnnotation* posGraphEntity(LinguisticGraphVertex v) const;

  /** The component vertices of the entity @ref se recognized on the PosGraph,
   * with the vertices that its rule matched without keeping them when they
   * are between two kept ones (the "-" of "two - year", matched by
   * [-?]): they are tokens of the text, inside the entity span, and the entity
   * vertex replaced them in the graph (#339).
   */
  std::vector<LinguisticGraphVertex> entityVertices(
    const SpecificEntityAnnotation* se) const;

  /** Appends to @ref out the token vertices dumped for the PosGraph vertex
   * @ref v: its component tokens (recursively) if it holds a specific entity
   * recognized on the PosGraph, @ref v itself otherwise.
   */
  void entityTokenVertices(LinguisticGraphVertex v,
                           std::vector<LinguisticGraphVertex>& out,
                           int depth = 0) const;

  /** Dumps an analysis graph vertex @ref v which is inside a specific entity
   * holded by pos graph vertex @ref posGraphVertex
   */
  LimaStatusCode dumpAnalysisGraphVertex(
    std::shared_ptr<DumperStream>& dstream,
    LinguisticGraphVertex v,
    LinguisticGraphVertex posGraphVertex,
    int& tokenId,
    LinguisticGraphVertex vEndDone,
    const QString& parentNeType,
    bool first,
    const Automaton::EntityFeatures& features);

  /** Gets the named entity type for the PosGraph vertex @ref posGraphVertex
   * if it is a specific entity. Return "_" otherwise
   */
  QString getNeType(LinguisticGraphVertex posGraphVertex);

  std::pair<QString, QString> getConllRelName(
    LinguisticGraphVertex v,
    std::map<LinguisticGraphVertex,int>& segmentationMapping);

  QStringList getPredicate(LinguisticGraphVertex v);

  bool hasSpaceAfter(LinguisticGraphVertex v, LinguisticGraph* graph);

  QString getMicro(MorphoSyntacticData* morphoData);

  QString getFeats(MorphoSyntacticData* morphoData);

  /** Writes the multiword token being collected, if any: its N-M line if it
   * has more than one word, then its words' lines */
  void flushMultiwordToken(std::shared_ptr<DumperStream>& dstream);

  /** Dumps the the named entity of type @ref neType associated to the PosGraph
   * vertex @ref v
   */
  void dumpNamedEntity(std::shared_ptr<DumperStream>& dstream,
                       LinguisticGraphVertex v,
                       int& tokenId,
                       LinguisticGraphVertex vEndDone,
                       std::map<LinguisticGraphVertex,int>& segmentationMapping,
                       const QString& neType);

  /**
   * @brief Collect all annotation tokens corresponding to a predicate of the
   * sentence starting at @ref sentenceBegin and finishing at @ref sentenceEnd
   */
  void  collectPredicateTokens(
    Lima::AnalysisContent& analysis,
    LinguisticGraphVertex sentenceBegin,
    LinguisticGraphVertex sentenceEnd);

  void dumpToken(
    std::shared_ptr<DumperStream>& dstream,
    int tokenId, // ID
    const QString& inflectedToken, // FORM
    const QString& lemmatizedToken, // LEMMA
    const QString& micro, // UPOS
    const QString& xpos, // XPOS
    const QString& features,// FEATS
    const QString& targetConllIdString, // HEAD
    const QString& conllRelName, // DEPREL
    const QString& deps, // DEPS @TODO
    const QStringList& miscField,
    const QString& neType,
    const QString& previousNeType,
    const Token* ft = nullptr);

  const SpecificEntityAnnotation* getSpecificEntityAnnotation(
    LinguisticGraphVertex v) const;

  QString m_format = "CoNLL-U";

  MediaId m_language;
  bool m_withColsHeader;
  QString m_graph;
  QMap<QString, QString> m_conllLimaDepMapping;
  const Common::PropertyCode::PropertyAccessor* m_propertyAccessor;
  LinguisticGraph* posGraph;
  LinguisticGraph* anaGraph;
  DependencyGraph* depGraph;
  AnnotationData* annotationData;
  const LanguageData* languageData;
  const PropertyCodeManager* propertyCodeManager;
  const PropertyManager* microManager;
  const std::map< std::string, PropertyManager >* managers;
  const FsaStringsPool* sp;
  QMultiMap<LinguisticGraphVertex, AnnotationGraphVertex> predicates;
  QString previousNeType;
  /** The multiword token being written (CoNLL-U): the words of a surface
   * split by the tokenizer (French "du" -> "de" "le"). Its first word carries
   * the surface as orthographic alternative, and the next words start inside
   * it. Their lines are held until the last one, to write the N-M line first.
   */
  struct MultiwordToken
  {
    int firstId = 0;
    uint64_t begin = 0;
    uint64_t end = 0;
    QString surface;
    std::vector<std::string> lines;
  };
  MultiwordToken m_multiword;
  std::map< LinguisticGraphVertex,
          std::pair<LinguisticGraphVertex,
                    std::string> > vertexDependencyInformations;
};

ConllDumperPrivate::ConllDumperPrivate():
  m_language(0),
  m_withColsHeader(false),
  m_graph("PosGraph"),
  m_conllLimaDepMapping(),
  posGraph(nullptr),
  anaGraph(nullptr),
  depGraph(nullptr),
  annotationData(nullptr),
  previousNeType("_")
{
}

ConllDumper::ConllDumper():
  AbstractTextualAnalysisDumper(),
  m_d(new ConllDumperPrivate())
{
}

ConllDumper::~ConllDumper()
{
  delete m_d;
}

void ConllDumper::init(GroupConfigurationStructure& unitConfiguration,
                       Manager* manager)
{
  DUMPERLOGINIT;
  AbstractTextualAnalysisDumper::init(unitConfiguration, manager);

  try
  {
    m_d->m_graph = QString::fromUtf8(unitConfiguration.getParamsValueAtKey("graph").c_str());
  }
  catch (NoSuchParam& ) {} // keep default value

  m_d->m_language = manager->getInitializationParameters().media;
  m_d->languageData = &static_cast<const LanguageData&>(MedData::single().mediaData(m_d->m_language));
  m_d->propertyCodeManager = &m_d->languageData->getPropertyCodeManager();
  m_d->microManager = &m_d->propertyCodeManager->getPropertyManager("MICRO");
  m_d->managers = &m_d->propertyCodeManager->getPropertyManagers();
  m_d->m_propertyAccessor = &m_d->propertyCodeManager->getPropertyAccessor("MICRO");
  m_d->sp = &MedData::single().stringsPool(m_d->m_language);

  try
  {
    m_d->m_withColsHeader= QString(
      unitConfiguration.getParamsValueAtKey(
        "withColsHeader").c_str() ).toLower() == "true";
  }
  catch (NoSuchParam& ) {} // keep default value

  try
  {
    auto resourcePath = MedData::single().getResourcesPath();
    auto mappingFile = findFileInPaths(resourcePath.c_str(),
                                       unitConfiguration.getParamsValueAtKey(
                                         "mappingFile").c_str());
    std::ifstream ifs(mappingFile.toStdString(), std::ifstream::binary);
    if (!ifs.good())
    {
      LERROR << "ERROR: cannot open" << mappingFile;
      throw InvalidConfiguration();
    }
    while (ifs.good() && !ifs.eof())
    {
      auto line = readLine(ifs);
      QStringList strs = QString::fromUtf8(line.c_str()).split('\t');
      if (strs.size() == 2)
      {
        m_d->m_conllLimaDepMapping.insert(strs[0],strs[1]);
      }
    }

  }
  catch (Common::XMLConfigurationFiles::NoSuchParam& )
  {
    LINFO << "no parameter 'mappingFile' in ConllDumper group" << " !";
//     throw InvalidConfiguration();
  }

  try
  {
    m_d->m_format = QString::fromStdString(
      unitConfiguration.getParamsValueAtKey("format") );
    if (!FORMATS.contains(m_d->m_format))
    {
      QString errorMessage;
      QTextStream qts(&errorMessage);
      qts << "Invalid CoNLL dumper configuration. Known formats are"
          << FORMATS.join(",") << ". Got" << m_d->m_format;
      DUMPERLOGINIT;
      LERROR << errorMessage;
      throw InvalidConfiguration(errorMessage.toStdString());
    }
  }
  catch (NoSuchParam& ) {} // keep default value
}

LimaStatusCode ConllDumper::process(AnalysisContent& analysis) const
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "ConllDumper::process";
#endif
  // The dumper is reused by the analyses of its pipeline, and the vertex ids
  // of a new analysis start again from 0: the relations of the previous one,
  // kept (std::map::insert does not replace), gave its heads and relations
  // to the next one
  m_d->vertexDependencyInformations.clear();

  auto metadata = std::dynamic_pointer_cast<LinguisticMetaData>(analysis.getData("LinguisticMetaData"));
  if (metadata == 0)
  {
    DUMPERLOGINIT;
    LERROR << "ConllDumper::process no LinguisticMetaData ! abort";
    return MISSING_DATA;
  }

  auto annotationData = std::dynamic_pointer_cast<AnnotationData>(analysis.getData("AnnotationData"));
  if (annotationData == nullptr)
  {
    DUMPERLOGINIT;
    LINFO << "ConllDumper::process no AnnotationData ! Will not contain NE nor predicates";
  }
  m_d->annotationData = annotationData.get();
  auto posGraphData=std::dynamic_pointer_cast<AnalysisGraph>(analysis.getData(m_d->m_graph.toStdString()));
  // posGraphData est de type PosGraph et non pas AnalysisGraph
  if (posGraphData==0)
  {
    DUMPERLOGINIT;
    LERROR << "ConllDumper::process graph" << m_d->m_graph << "has not been produced: check pipeline";
    return MISSING_DATA;
  }
  auto posGraph = posGraphData->getGraph();
  m_d->posGraph = posGraph;

  auto anaGraphData=std::dynamic_pointer_cast<AnalysisGraph>(analysis.getData("AnalysisGraph"));
  if (anaGraphData==0)
  {
    DUMPERLOGINIT;
    LERROR << "ConllDumper::process graph AnalysisGraph has not been produced: check pipeline";
    return MISSING_DATA;
  }
  auto anaGraph = anaGraphData->getGraph();
  m_d->anaGraph = anaGraph;

  auto sd = std::dynamic_pointer_cast<SegmentationData>(analysis.getData("SentenceBoundaries"));
  if (sd == nullptr)
  {
    DUMPERLOGINIT;
    LERROR << "ConllDumper::process no SentenceBoundaries! abort";
    return MISSING_DATA;
  }

  auto syntacticData = std::dynamic_pointer_cast<SyntacticData>(analysis.getData("SyntacticData"));
  if (syntacticData == nullptr)
  {
    syntacticData = std::make_shared<SyntacticData>(posGraphData.get(), nullptr);
    syntacticData->setupDependencyGraph();
    analysis.setData("SyntacticData", syntacticData);
  }
  auto depGraph = syntacticData-> dependencyGraph();
  m_d->depGraph = depGraph;

  auto dstream = initialize(analysis);

  uint64_t nbSentences((sd->getSegments()).size());
  if (nbSentences == 0)
  {
    DUMPERLOGINIT;
    LERROR << "ConllDumper::process 0 sentence to process";
    return SUCCESS_ID;
  }

  auto sbItr = sd->getSegments().begin();
#ifdef DEBUG_LP
  LDEBUG << "ConllDumper::process There are "<< nbSentences << " sentences";
#endif
  auto sentenceBegin = sbItr->getFirstVertex();
  auto sentenceEnd = sbItr->getLastVertex();

  auto limaConllTokenIdMapping = std::dynamic_pointer_cast<LimaConllTokenIdMapping>(
        analysis.getData("LimaConllTokenIdMapping"));
  if (limaConllTokenIdMapping == nullptr)
  {
    limaConllTokenIdMapping = std::make_shared<LimaConllTokenIdMapping>();
    analysis.setData("LimaConllTokenIdMapping", limaConllTokenIdMapping);
  }
  int sentenceNb = 0;
  LinguisticGraphVertex vEndDone = 0;

  // A specific entity recognized on the PosGraph replaces its tokens by a new
  // vertex, but the sentence boundaries still name these tokens: a sentence
  // ending on the last token of an entity would never meet its end vertex.
  // Map each token absorbed in an entity vertex to this vertex.
  std::map<LinguisticGraphVertex, LinguisticGraphVertex> entityHolders;
  {
    QQueue<LinguisticGraphVertex> toVisit;
    QSet<LinguisticGraphVertex> visited;
    toVisit.enqueue(posGraphData->firstVertex());
    visited.insert(posGraphData->firstVertex());
    while (!toVisit.empty())
    {
      auto v = toVisit.dequeue();
      std::vector<LinguisticGraphVertex> tokenVertices;
      m_d->entityTokenVertices(v, tokenVertices);
      for (auto tv : tokenVertices)
      {
        if (tv != v)
          entityHolders.insert(std::make_pair(tv, v));
      }
      LinguisticGraphOutEdgeIt outItr, outItrEnd;
      for (boost::tie(outItr, outItrEnd) = boost::out_edges(v, *posGraph);
           outItr != outItrEnd; outItr++)
      {
        auto next = boost::target(*outItr, *posGraph);
        if (!visited.contains(next))
        {
          visited.insert(next);
          toVisit.enqueue(next);
        }
      }
    }
    // A token still on the graph is its own boundary
    for (const auto& v : visited)
      entityHolders.erase(v);
  }
  auto onGraph = [&entityHolders](LinguisticGraphVertex v)
  {
    auto it = entityHolders.find(v);
    return it == entityHolders.end() ? v : it->second;
  };

  const auto originalText = std::dynamic_pointer_cast<LimaStringText>(analysis.getData("Text"));

  if (m_d->m_format == "CoNLL-U")
  {
  }
  else if (m_d->m_format == "CoNLL-03")
  {
    dstream->out() << "-DOCSTART- -X- O O" << std::endl << std::endl;
  }
  else
  {
    DUMPERLOGINIT;
    QString errorMessage;
    QTextStream qts(&errorMessage);
    qts << "ConllDumper::process unknown format"  << m_d->m_format;
    LERROR << errorMessage;
    return UNKNOWN_FORMAT;
  }
  while (sbItr != sd->getSegments().end()) //for each sentence
  {
    sentenceNb++;
    // The cols list below is optionnal
    if (m_d->m_format == "CoNLL-U")
    {
      if( sentenceNb==1 && m_d->m_withColsHeader )
      {
        dstream->out()
          << "# global.columns = ID\tFORM\tLEMMA\tUPOS\tXPOS\tFEATS\tHEAD\tDEPREL\tDEPS\tMISC"
          << std::endl;
      }
      dstream->out() << "# sent_id = " << sentenceNb << std::endl;
    }
    else if (m_d->m_format == "CoNLL-03")
    {
    }
    else
    {
      DUMPERLOGINIT;
      QString errorMessage;
      QTextStream qts(&errorMessage);
      qts << "ConllDumper::process unknown format"  << m_d->m_format;
      LERROR << errorMessage;
      return UNKNOWN_FORMAT;
    }
    sentenceBegin=onGraph(sbItr->getFirstVertex());
    sentenceEnd=onGraph(sbItr->getLastVertex());
    std::map<LinguisticGraphVertex,int> segmentationMapping;//mapping the two types of segmentations (Lima and conll)
    std::map<int,LinguisticGraphVertex> segmentationMappingReverse;
    // The parser attaches the root of the sentence to its begin vertex as
    // given by the sentence boundaries, which can be absorbed in an entity
    segmentationMapping.insert(std::make_pair(sbItr->getFirstVertex(), 0));

#ifdef DEBUG_LP
    LDEBUG << "ConllDumper::process begin - end: " << sentenceBegin
            << " - " << sentenceEnd;
#endif

    LinguisticGraphOutEdgeIt outItr,outItrEnd;
    QQueue<LinguisticGraphVertex> toVisit;
    QSet<LinguisticGraphVertex> visited;
    toVisit.enqueue(sentenceBegin);
    int vertexId = 0;
    LinguisticGraphVertex v = 0;
    while (v != sentenceEnd && !toVisit.empty())
    {
      v = toVisit.dequeue();
#ifdef DEBUG_LP
      LDEBUG << "ConllDumper::process Vertex index : " << v;
#endif
      visited.insert(v);
      // Collects the dependency relations of the token vertex tv
      auto collectDependencies = [&](LinguisticGraphVertex tv)
      {
        auto dcurrent = syntacticData->depVertexForTokenVertex(tv);
        DependencyGraphOutEdgeIt dit, dit_end;
        boost::tie(dit,dit_end) = boost::out_edges(dcurrent,*depGraph);
        for (; dit != dit_end; dit++)
        {
#ifdef DEBUG_LP
          LDEBUG << "ConllDumper::process Dumping dependency edge "
                  << (*dit).m_source << " -> " << (*dit).m_target;
#endif
          try
          {
            auto typeMap = get(edge_deprel_type, *depGraph);
            auto type = typeMap[*dit];
            auto syntRelName = m_d->languageData->getSyntacticRelationName(type);
#ifdef DEBUG_LP
            LDEBUG << "ConllDumper::process relation = " << syntRelName;
            LDEBUG << "ConllDumper::process Src  : Dep vertex= "
                    << boost::source(*dit, *depGraph);
            auto src = syntacticData->tokenVertexForDepVertex(
                boost::source(*dit, *depGraph));
            LDEBUG << "ConllDumper::process Src  : Morph vertex= " << src;
            LDEBUG << "ConllDumper::process Targ : Dep vertex= "
                    << boost::target(*dit, *depGraph);
#endif
            auto dest = syntacticData->tokenVertexForDepVertex(
              boost::target(*dit, *depGraph));
#ifdef DEBUG_LP
            LDEBUG << "ConllDumper::process Targ : Morph vertex= " << dest;
#endif
            if (syntRelName!="")
            {
#ifdef DEBUG_LP
              LDEBUG << "ConllDumper::process saving target for"
                      << tv << ":" << dest << syntRelName;
#endif
              m_d->vertexDependencyInformations.insert(
                  std::make_pair(tv, std::make_pair(dest, syntRelName)));
            }
          }
          catch (const std::range_error& )
          {
          }
          catch (...)
          {
#ifdef DEBUG_LP
            LDEBUG << "ConllDumper::process: catch others.....";
#endif
            throw;
          }
        }
      };
      // A specific entity recognized on the PosGraph (ModEx rules applied
      // after PoS tagging and parsing, as in the deepud pipelines) is dumped
      // as one line per component token, and the parser relations are attached
      // to these tokens: number them and collect their dependencies. Otherwise
      // (and for entities recognized on the AnalysisGraph), v is its only
      // token. The sentence begin, end of the previous sentence and numbered
      // 0, is not dumped: its tokens are not numbered.
      std::vector<LinguisticGraphVertex> tokenVertices;
      if (v == sentenceBegin)
        tokenVertices.push_back(v);
      else
        m_d->entityTokenVertices(v, tokenVertices);
      segmentationMapping.insert(std::make_pair(v,vertexId));
      for (size_t i = 0; i < tokenVertices.size(); ++i)
      {
        if (i > 0)
          ++vertexId;
        segmentationMapping.insert(std::make_pair(tokenVertices[i], vertexId));
        segmentationMappingReverse.insert(std::make_pair(vertexId, tokenVertices[i]));
#ifdef DEBUG_LP
        LDEBUG << "ConllDumper::process conll id : " << vertexId
                << " Lima id : " << tokenVertices[i];
#endif
        if (v != sentenceBegin)
          collectDependencies(tokenVertices[i]);
      }
      if (v == sentenceEnd)
      {
        continue;
      }
      LinguisticGraphOutEdgeIt outItr,outItrEnd;
      for (boost::tie(outItr,outItrEnd)=boost::out_edges(v, *posGraph);
           outItr!=outItrEnd; outItr++)
      {
        LinguisticGraphVertex next=boost::target(*outItr,*posGraph);
        if (!visited.contains(next) && next != posGraphData->lastVertex())
        {
          toVisit.enqueue(next);
        }
      }
      ++vertexId;
    }

    // instead of looking to all vertices, follow the graph (in
    // morphological graph, some vertices are not related to main graph:
    // idiomatic expressions parts and named entity parts)

    toVisit.clear();
    visited.clear();

    sentenceBegin=onGraph(sbItr->getFirstVertex());
    sentenceEnd=onGraph(sbItr->getLastVertex());

    // get the list of predicates for the current sentence
    m_d->collectPredicateTokens( analysis,
                                                   sentenceBegin,
                                                   sentenceEnd );
#ifdef DEBUG_LP
    LDEBUG << "ConllDumper::process predicates for sentence between"
            << sentenceBegin << "and" << sentenceEnd << "are:" << m_d->predicates;
#endif
    auto keys = m_d->predicates.keys();

    v = sentenceBegin;
    bool firstTime = true;
    uint64_t pStart = 0;
    uint64_t pEnd = 0;
    while (v != sentenceEnd)
    {
      auto vIn = v;
      //as long as there are vertices in the sentence
      auto ft = get(vertex_token,*posGraph,v);
      if( ft != nullptr && v != sentenceBegin )
      {
        if(firstTime)
        {
            pStart = ft->position();
            firstTime = false;
        }
        pEnd = ft->position() + ft->length();
      }
      LinguisticGraphOutEdgeIt outIter,outIterEnd;
      for (boost::tie(outIter,outIterEnd) = boost::out_edges(v,*posGraph);
           outIter!=outIterEnd; outIter++)
      {
        v = boost::target(*outIter,*posGraph);
      }
      if (v == vIn)
      {
        DUMPERLOGINIT;
        LERROR << "ConllDumper::process sentence traversal loop stalls on" << v << "; breaking out.";
        break;
      }
    }
    auto curSentenceText = originalText->mid(pStart-1, pEnd-pStart+1);

    if (m_d->m_format == "CoNLL-U")
    {
      // The text below is mandatory for CONLL-U format
      dstream->out() << "# text = "
                      << curSentenceText.replace("\r\n"," ").replace("\n"," ").toStdString()
                      << std::endl;
    }
    else if (m_d->m_format == "CoNLL-03") {}
    else
    {
      DUMPERLOGINIT;
      QString errorMessage;
      QTextStream qts(&errorMessage);
      qts << "ConllDumper::process unknown format"  << m_d->m_format;
      LERROR << errorMessage;
      return UNKNOWN_FORMAT;
    }

    toVisit.enqueue(sentenceBegin);
    int tokenId = 1;
    v = 0;
    while (!toVisit.empty() && v!=sentenceEnd)
    { //as long as there are vertices in the sentence
      v = toVisit.dequeue();

      m_d->dumpPosGraphVertex(dstream,
                              v,
                              tokenId,
                              vEndDone,
                              segmentationMapping,
                              "",
                              false);


#ifdef DEBUG_LP
      LDEBUG << "ConllDumper::process look at out edges of" << v;
#endif
      LinguisticGraphOutEdgeIt outIter,outIterEnd;
      for (boost::tie(outIter,outIterEnd) = boost::out_edges(v,*posGraph);
           outIter != outIterEnd; outIter++)
      {
        LinguisticGraphVertex next = boost::target(*outIter,*posGraph);
#ifdef DEBUG_LP
        LDEBUG << "ConllDumper::process looking out vertex" << next;
#endif
        if (!visited.contains(next))
        {
#ifdef DEBUG_LP
          LDEBUG << "ConllDumper::process enqueuing" << next;
#endif
          visited.insert(next);
          toVisit.enqueue(next);
        }
      }
      if (v == sentenceEnd)
      {
        vEndDone = v;
        continue;
      }
    }
    m_d->flushMultiwordToken(dstream);
    limaConllTokenIdMapping->insert(std::make_pair(sentenceNb,
                                                   segmentationMappingReverse));

    sbItr++;
    if (sbItr != sd->getSegments().end())
    {
      dstream->out() << std::endl;
    }
  }

  return SUCCESS_ID;
}

const SpecificEntityAnnotation* ConllDumperPrivate::posGraphEntity(
  LinguisticGraphVertex v) const
{
  if (annotationData == nullptr)
    return nullptr;
  for (const auto& vx: annotationData->matches(m_graph.toStdString(), v, "annot"))
  {
    if (annotationData->hasAnnotation(vx, QString::fromUtf8("SpecificEntity")))
    {
      auto se = annotationData->annotation(
        vx, QString::fromUtf8("SpecificEntity")).pointerValue<SpecificEntityAnnotation>();
      if (se != nullptr)
        return se;
    }
  }
  return nullptr;
}

std::vector<LinguisticGraphVertex> ConllDumperPrivate::entityVertices(
  const SpecificEntityAnnotation* se) const
{
  return se->spanVertices();
}

void ConllDumperPrivate::entityTokenVertices(
  LinguisticGraphVertex v,
  std::vector<LinguisticGraphVertex>& out,
  int depth) const
{
  // Mirrors dumpNamedEntity/dumpPosGraphVertex: an entity recognized on the
  // PosGraph is dumped as its component vertices, recursively.
  const auto se = (depth < 16) ? posGraphEntity(v) : nullptr;
  if (se == nullptr || se->vertices().empty())
  {
    out.push_back(v);
    return;
  }
  for (const auto& vse : entityVertices(se))
  {
    entityTokenVertices(vse, out, depth + 1);
  }
}

const SpecificEntityAnnotation* ConllDumperPrivate::getSpecificEntityAnnotation(
  LinguisticGraphVertex v) const
{
  // check only entity found in current graph (not previous graph such as AnalysisGraph)

  for (const auto& vx: annotationData->matches("PosGraph", v, "annot"))
  {
    if (annotationData->hasAnnotation(vx, QString::fromUtf8("SpecificEntity")))
    {
      //BoWToken* se = createSpecificEntity(v,*it, annotationData, anagraph, posgraph, offsetBegin);
      auto se = annotationData->annotation(
        vx,
        QString::fromUtf8("SpecificEntity")).pointerValue<SpecificEntityAnnotation>();
      if (se != nullptr)
      {
        return se;
      }
    }
  }
  return nullptr;

}

LimaStatusCode ConllDumperPrivate::dumpPosGraphVertex(
  std::shared_ptr<DumperStream>& dstream,
  LinguisticGraphVertex v,
  int& tokenId,
  LinguisticGraphVertex vEndDone,
  std::map<LinguisticGraphVertex,int>& segmentationMapping,
  const QString& parentNeType,
  bool first,
  const Automaton::EntityFeatures* parentFeatures)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "ConllDumperPrivate::dumpPosGraphVertex IN" << v;
#endif
  if (anaGraph == nullptr || posGraph == nullptr || depGraph == nullptr
    || annotationData == nullptr)
  {
    DUMPERLOGINIT;
    LERROR << "ConllDumperPrivate::dumpPosGraphVertex missing data";
    return MISSING_DATA;
  }
  bool notDone(true);
  if( v == vEndDone )
    notDone = false;

  auto ft = get(vertex_token, *posGraph, v);
  auto morphoData = get(vertex_data, *posGraph, v);
  if( morphoData != 0 && ft != 0
    && ((!morphoData->empty()) || ft->length() > 0) && notDone )
  {
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpPosGraphVertex PosGraph nb different LinguisticCode"
          << morphoData->size();
#endif

    auto micro = getMicro(morphoData);
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpPosGraphVertex graphTag:" << micro;
#endif

    auto feats = getFeats(morphoData);
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpPosGraphVertex feats:" << feats;
#endif

    // Made one line in dumpToken
    auto inflectedToken = ft->stringForm().toStdString();

    QString lemmatizedToken;
    if (morphoData != 0 && !morphoData->empty())
    {
      lemmatizedToken = (*sp)[(*morphoData)[0].lemma];
    }
    // @TODO Should follow instructions here to output all MWE:
    // https://universaldependencies.org/format.html#words-tokens-and-empty-nodes
    QString neType = getNeType(v);

    // Collect NE vertices and output them instead of a single line for
    // current v. NE vertices can not only be PosGraph
    // vertices (and thus can just call dumpPosGraphVertex
    // recursively) but also AnalysisGraph vertices. In the latter case, data
    // come partly from the AnalysisGraph and partly from the PosGraph
    // Furthermore, named entities can be recursive...
    const SpecificEntityAnnotation* nestedEntity = nullptr;
    if (neType != "_" && !parentNeType.isEmpty())
    {
      nestedEntity = posGraphEntity(v);
    }
    if (nestedEntity != nullptr)
    {
      // Entity recognized on the PosGraph inside another one (e.g. a number in
      // a date): its tokens are part of the enclosing entity.
      bool firstNested = first;
      for (const auto& vse : entityVertices(nestedEntity))
      {
        dumpPosGraphVertex(dstream, vse, tokenId, vEndDone, segmentationMapping,
                           parentNeType, firstNested, parentFeatures);
        firstNested = false;
      }
    }
    else if (neType != "_")
    {
      dumpNamedEntity(dstream, v, tokenId, vEndDone, segmentationMapping, neType);
    }
    else
    {
      if (!parentNeType.isEmpty())
      {
        neType = parentNeType;
      }

      QString conllRelName;
      QString targetConllIdString;
      std::tie(conllRelName,
              targetConllIdString) = getConllRelName(v, segmentationMapping);

      QStringList miscField;
      if (neType != "_")
      {
#ifdef DEBUG_LP
      LDEBUG << "ConllDumperPrivate::dumpPosGraphVertex specific entity type is"
              << neType;
#endif
        miscField << (QString("NE=") + (first?"B-":"I-") + neType);
        const auto annot = getSpecificEntityAnnotation(v);
#ifdef DEBUG_LP
        LDEBUG << "ConllDumperPrivate::dumpPosGraphVertex specific entity annotation is"
                << annot;
#endif
        // The tokens of an entity recognized on the PosGraph carry the
        // features of this entity
        const Automaton::EntityFeatures* entityFeatures =
            (annot != nullptr) ? &annot->getFeatures() : parentFeatures;
        if (entityFeatures != nullptr)
        {
          const auto& features = *entityFeatures;
          for (const auto& feature: features)
          {
            QString featureString;
            QTextStream qts(&featureString);
            if(feature.getPosition() == UNDEFPOSITION
               && !feature.getName().empty()
               && !feature.getValueString().empty())
            {
              qts << "NE-" << QString::fromStdString(feature.getName()) << "=";
              qts << Common::Misc::transcodeToXmlEntities(
                QString::fromStdString(feature.getValueString()));
            }
            qts.flush();
            if (!featureString.isEmpty())
            {
              miscField << featureString;
            }
          }
        }
      }

      miscField << (QString("Pos=") + QString::number(ft->position()) );
      miscField << (QString("Len=") +  QString::number(ft->length()) );

      if(!hasSpaceAfter(v, posGraph))
      {
        miscField << QString("SpaceAfter=No");
      }

      miscField << getPredicate(v);

      if (miscField.empty())
      {
        miscField << "_";
      }

      dumpToken(dstream,
                tokenId++, // ID
                QString::fromStdString(inflectedToken), // FORM
                lemmatizedToken, // LEMMA
                micro, // UPOS
                "_", // XPOS
                feats, // FEATS
                targetConllIdString, // HEAD
                conllRelName, // DEPREL
                "_", // DEPS @TODO
                miscField, // MISC
                neType,
                previousNeType,
                ft
      );
      previousNeType = neType;
    }
  }
  return SUCCESS_ID;
}

void ConllDumperPrivate::collectPredicateTokens(Lima::AnalysisContent& analysis,
                                           LinguisticGraphVertex sentenceBegin,
                                           LinguisticGraphVertex sentenceEnd)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
#endif
  QMultiMap<LinguisticGraphVertex, AnnotationGraphVertex> result;

  auto annotationData = std::dynamic_pointer_cast<AnnotationData>(analysis.getData("AnnotationData"));
  if (annotationData == nullptr)
  {
    DUMPERLOGINIT;
    LERROR << "No annotation data exists: check pipeline";
    predicates = result;
    return;
  }

  auto tokenList = std::dynamic_pointer_cast<AnalysisGraph>(analysis.getData(m_graph.toStdString()));
  if (tokenList == nullptr)
  {
    DUMPERLOGINIT;
    LERROR << "graph" << m_graph << "has not been produced: check pipeline";
    predicates = result;
    return;
  }
  auto graph = tokenList->getGraph();

  QQueue<LinguisticGraphVertex> toVisit;
  QSet<LinguisticGraphVertex> visited;
  toVisit.enqueue(sentenceBegin);
  LinguisticGraphVertex v = 0;
  while (v != sentenceEnd && !toVisit.empty())
  {
    v = toVisit.dequeue();
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::collectPredicateTokens vertex:" << v;
#endif
    visited.insert(v);

    auto vMatches = annotationData->matches(m_graph.toStdString(), v, "annot");
    for (const auto& vMatch : vMatches)
    {
      if (annotationData->hasStringAnnotation(vMatch, "Predicate"))
      {
#ifdef DEBUG_LP
        LDEBUG << "ConllDumperPrivate::collectPredicateTokens insert"
                << v << vMatch;
#endif
        result.insert(v, vMatch);
      }
    }
    LinguisticGraphOutEdgeIt outItr,outItrEnd;
    for (boost::tie(outItr,outItrEnd)=boost::out_edges(v,*graph);
         outItr!=outItrEnd; outItr++)
    {
      auto next = boost::target(*outItr, *graph);
      if (!visited.contains(next) && next != tokenList->lastVertex())
      {
        toVisit.enqueue(next);
      }
    }
  }
  predicates = result;
}

QString ConllDumperPrivate::getNeType(LinguisticGraphVertex posGraphVertex)
{
  auto neType = QString::fromUtf8("_") ;
  if (annotationData != nullptr)
  {
    // Check if the PosGraph vertex holds a specific entity
    auto matches = annotationData->matches(m_graph.toStdString(), posGraphVertex, "annot");
    for (const auto& vx: matches)
    {
      if (annotationData->hasAnnotation(
        vx, QString::fromUtf8("SpecificEntity")))
      {
        auto se = annotationData->annotation(vx, QString::fromUtf8("SpecificEntity")).
          pointerValue<SpecificEntityAnnotation>();
        neType = MedData::single().getEntityName(se->getType());
        break;
      }
    }
    if (neType == "_")
    {
      // The PosGraph vertex did not hold a specific entity,
      // check if the AnalysisGraph vertex does
      auto anaVertices = annotationData->matches(m_graph.toStdString(), posGraphVertex,
                                                  "AnalysisGraph");
      // note: anaVertices size should be 0 or 1
      for (const auto& anaVertex: anaVertices)
      {
        auto matches = annotationData->matches("AnalysisGraph",
                                              anaVertex,
                                              "annot");
        for (const auto& vx: matches)
        {
          if (annotationData->hasAnnotation(
            vx, QString::fromUtf8("SpecificEntity")))
          {
            auto se = annotationData->annotation(
              vx, QString::fromUtf8("SpecificEntity"))
                .pointerValue<SpecificEntityAnnotation>();
            neType = MedData::single().getEntityName(se->getType());
            break;
          }
        }
        if (neType != "_") break;
      }
    }
  }
  return neType;
}

std::pair<QString, QString> ConllDumperPrivate::getConllRelName(
  LinguisticGraphVertex v,
  std::map<LinguisticGraphVertex,int>& segmentationMapping)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "ConllDumperPrivate::getConllRelName" << v;
#endif
  QString conllRelName = "_";
  int targetConllId = 0;
  if (vertexDependencyInformations.count(v) != 0)
  {
    auto target = vertexDependencyInformations.find(v)->second.first;
#ifdef DEBUG_LP
    LDEBUG << "ConllDumper::process target saved for"
            << v << "is" << target;
#endif
    if (segmentationMapping.find(target) != segmentationMapping.end())
    {
      targetConllId =  segmentationMapping.find(target)->second;
    }
    else
    {
      DUMPERLOGINIT;
      LERROR << "ConllDumper::process target" << target
              << "not found in segmentation mapping";
    }
#ifdef DEBUG_LP
    LDEBUG << "ConllDumper::process conll target saved for "
            << v << " is " << targetConllId;
#endif
    auto relName = QString::fromUtf8(
      vertexDependencyInformations.find(v)->second.second.c_str());
#ifdef DEBUG_LP
    LDEBUG << "ConllDumper::process the lima dependency tag for "
            << v << " is " << relName;
#endif
    if (m_conllLimaDepMapping.contains(relName))
    {
      conllRelName = m_conllLimaDepMapping[relName];
    }
    else
    {
      conllRelName = relName;
//             LERROR << "ConllDumper::process" << relName << "not found in mapping";
    }

    // There is no way for vertex to have 0 as head.
    if (conllRelName == "root")
    {
      targetConllId = 0;
    }
  }
  QString targetConllIdString = QString(QLatin1String("%1")).arg(targetConllId);

  return { conllRelName, targetConllIdString };
}

QStringList ConllDumperPrivate::getPredicate(LinguisticGraphVertex v)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "ConllDumperPrivate::getPredicate" << v;
#endif
  QStringList miscField;
  if (annotationData != nullptr && predicates.contains(v))
  {
    auto keys = predicates.keys();
    auto predicate = annotationData->stringAnnotation(predicates.value(v),
                                                      "Predicate");

    // Now output the roles supported by the current PoS graph token
#ifdef DEBUG_LP
    LDEBUG << "ConllDumper::process output the roles for the"
            << keys.size() << "predicates";
#endif
    for (int i = 0; i < keys.size(); i++)
    {
      auto predicateVertex = predicates.value(keys[keys.size()-1-i]);

      auto vMatches = annotationData->matches(m_graph.toStdString(), v, "annot");
      if (!vMatches.empty())
      {
#ifdef DEBUG_LP
        LDEBUG << "ConllDumper::process there is" << vMatches.size()
                << "nodes matching PoS graph vertex" << v
                << "in the annotation graph.";
#endif
        QString roleAnnotation;
        for (auto it = vMatches.begin(); it != vMatches.end(); it++)
        {
          auto vMatch = *it;
          AnnotationGraphInEdgeIt vMatchInEdgesIt, vMatchInEdgesIt_end;
          boost::tie(vMatchInEdgesIt, vMatchInEdgesIt_end) =
              boost::in_edges(vMatch,annotationData->getGraph());
          for (; vMatchInEdgesIt != vMatchInEdgesIt_end; vMatchInEdgesIt++)
          {
            auto inVertex = boost::source(*vMatchInEdgesIt,
                                          annotationData->getGraph());
            auto inVertexAnnotPosGraphMatches = annotationData->matches(
              "annot",inVertex,m_graph.toStdString());
            if (inVertex == predicateVertex
                && !inVertexAnnotPosGraphMatches.empty())
            {
              // Current edge is holding a role of the current predicate
              roleAnnotation =
                  annotationData->stringAnnotation(*vMatchInEdgesIt,
                                                    "SemanticRole");
              break;
            }
          }
        }
        if (!roleAnnotation.isEmpty() )
          predicate = roleAnnotation + ":" + predicate;
      }
    }
    if (!predicate.isEmpty())
    {
      miscField << predicate;
    }
  }
  return miscField;
}

bool ConllDumperPrivate::hasSpaceAfter(LinguisticGraphVertex v,
                                       LinguisticGraph* graph)
{
  auto ft = get(vertex_token, *graph, v);
  bool SpaceAfter = true;
  LinguisticGraphOutEdgeIt outIter, outIterEnd;
  for (boost::tie(outIter,outIterEnd) = boost::out_edges(v, *graph);
        outIter!=outIterEnd; outIter++)
  {
      auto next = boost::target(*outIter, *graph);
      auto nt = get(vertex_token, *graph, next);
      if( nt != nullptr
        && (nt->position() == ft->position()+ft->length()) )
      {
          SpaceAfter = false;
          break;
      }
  }
  return SpaceAfter;
}

QString ConllDumperPrivate::getMicro(MorphoSyntacticData* morphoData)
{
  return QString::fromUtf8(static_cast<const LangData&>(
      MedData::single().mediaData(m_language)).getPropertyCodeManager()
        .getPropertyManager("MICRO")
        .getPropertySymbolicValue(morphoData->firstValue(
          *m_propertyAccessor)).c_str());
}

QString ConllDumperPrivate::getFeats(MorphoSyntacticData* morphoData)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
#endif

  QStringList featuresList;
  for (auto i = managers->cbegin(); i != managers->cend(); i++)
  {
    auto key = QString::fromUtf8(i->first.c_str());
    if (key != "MACRO" && key != "MICRO")
    {
      const auto& pa = propertyCodeManager->getPropertyAccessor(key.toStdString());
      LinguisticCode lc = morphoData->firstValue(pa);
      auto value = QString::fromUtf8(i->second.getPropertySymbolicValue(lc).c_str());
      if (value != "NONE")
      {
        featuresList << QString("%1=%2").arg(key).arg(value);
      }
    }
  }

  featuresList.sort();
  QString features;
  QTextStream featuresStream(&features);
  if (featuresList.isEmpty())
  {
    features = "_";
  }
  else
  {
    for (auto featuresListIt = featuresList.cbegin(); featuresListIt != featuresList.cend(); featuresListIt++)
    {
      if (featuresListIt != featuresList.cbegin())
      {
        featuresStream << "|";
      }
      featuresStream << *featuresListIt;
    }
  }
#ifdef DEBUG_LP
  LDEBUG << "ConllDumper::process features:" << features;
#endif

  return features;
}

QString matchesS(const std::set<AnnotationGraphVertex>& s)
{
  QString result;
  QTextStream qts(&result);
  for (auto i: s) {qts << i << ",";}
  return result;
}

void ConllDumperPrivate::dumpNamedEntity(std::shared_ptr<DumperStream>& dstream,
                                         LinguisticGraphVertex v,
                                         int& tokenId,
                                         LinguisticGraphVertex vEndDone,
                                         std::map<LinguisticGraphVertex,int>& segmentationMapping,
                                         const QString& neType)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "ConllDumperPrivate::dumpNamedEntity" << v << tokenId << vEndDone
          << neType;
#endif
  // Check if the named entity is on AnalysisGraph.
  // If so, then we have to recursively get all analysis graph tokens and
  // collect the information about them, chosing randomly the "right" category
  // Otherwise, will retrieve the pos graph tokens and recursively do the same.
  // For final tokens that are on pos graph, the category will be unique.

  if (annotationData != nullptr)
  {
    // Check if the PosGraph vertex holds a specific entity
    auto matches = annotationData->matches(m_graph.toStdString(), v, "annot");
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpNamedEntity matches PosGraph" << v
            << "annot:" << matchesS(matches);
#endif
    for (const auto& vx: matches)
    {
      if (annotationData->hasAnnotation(
        vx, QString::fromUtf8("SpecificEntity")))
      {
        auto se = annotationData->annotation(vx,
                                             QString::fromUtf8("SpecificEntity"))
          .pointerValue<SpecificEntityAnnotation>();
        previousNeType = "O";
        bool first = true;
        for (const auto& vse : entityVertices(se))
        {
          dumpPosGraphVertex(dstream, vse, tokenId, vEndDone,
                             segmentationMapping, neType, first,
                             &se->getFeatures());
          first = false;
        }
#ifdef DEBUG_LP
        LDEBUG << "ConllDumperPrivate::dumpNamedEntity return after SpecificEntity annotation on PosGraph";
#endif
        return;
      }
    }
    auto anaVertices = annotationData->matches(m_graph.toStdString(), v, "AnalysisGraph");
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpNamedEntity anaVertices for" << v
           << ":" << matchesS(anaVertices);
#endif

    assert(anaVertices.size() == 1);
    auto anaVertex = *anaVertices.begin();
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpNamedEntity anaVertex is" << anaVertex;
#endif
    if (annotationData->hasAnnotation(
      anaVertex, QString::fromUtf8("SpecificEntity")))
    {
      auto se = annotationData->annotation(anaVertex,
                                            QString::fromUtf8("SpecificEntity"))
        .pointerValue<SpecificEntityAnnotation>();
#ifdef DEBUG_LP
      LDEBUG << "ConllDumperPrivate::dumpNamedEntity anaVertex se ("
              << (*sp)[se->getString()]
              << ") annotation vertices are" << se->vertices()
              << "and normalized form:" << (*sp)[se->getNormalizedForm()]
               << "and features:" << se->getFeatures();
#endif
      // All retrieved lines/tokens have the same netype. Depending on the
      // output style (CoNLL 2003, CoNLL-U, …), the generated line is different
      // and the ne-Type includes or not BIO information using in this case the
      // previousNeType member.
      previousNeType = "O";
      bool first = true;
      for (const auto& vse : se->vertices())
      {
        dumpAnalysisGraphVertex(dstream, vse, v, tokenId, vEndDone, neType,
                                first, se->getFeatures());
        first = false;
      }
      previousNeType = neType;
    }
  }
}

// TODO Split idiomatic alternative tokens and compound tokens
LimaStatusCode ConllDumperPrivate::dumpAnalysisGraphVertex(
  std::shared_ptr<DumperStream>& dstream,
  LinguisticGraphVertex v,
  LinguisticGraphVertex posGraphVertex,
  int& tokenId,
  LinguisticGraphVertex vEndDone,
  const QString& neType,
  bool first,
  const Automaton::EntityFeatures& features)
{
  LIMA_UNUSED(posGraphVertex);
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "ConllDumperPrivate::dumpAnalysisGraphVertex" << v << posGraphVertex
          << neType;
#endif
  if (anaGraph == nullptr || posGraph == nullptr || depGraph == nullptr
    || annotationData == nullptr)
  {
    DUMPERLOGINIT;
    LERROR << "ConllDumperPrivate::dumpAnalysisGraphVertex missing data";
    return MISSING_DATA;
  }
  bool notDone(true);
  if( v == vEndDone )
    notDone = false;

  auto ft = get(vertex_token, *anaGraph, v);
  auto morphoData = get(vertex_data, *anaGraph, v);
#ifdef DEBUG_LP
  LDEBUG << "ConllDumperPrivate::dumpAnalysisGraphVertex PosGraph token" << v;
#endif
  if( morphoData != 0 && ft != 0
    && ((!morphoData->empty()) || ft->length() > 0) && notDone )
  {
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpAnalysisGraphVertex PosGraph nb different LinguisticCode"
          << morphoData->size();
#endif

    auto micro = getMicro(morphoData);
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpAnalysisGraphVertex micro:" << micro;
#endif

    auto feats = getFeats(morphoData);
#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpAnalysisGraphVertex feats:" << feats;
#endif

    // Made one line in dumpToken
    auto inflectedToken = ft->stringForm().toStdString();

    QString lemmatizedToken;
    if (morphoData != 0 && !morphoData->empty())
    {
      lemmatizedToken = (*sp)[(*morphoData)[0].lemma];
    }
    // @TODO Should follow instructions here to output all MWE:
    // https://universaldependencies.org/format.html#words-tokens-and-empty-nodes

    // TODO Get correct UD dep relation for relations inside the named entity
    // and for the token that must be linked to the outside. For this one, the
    // relation is the one which links to posGraphVertex to the rest of the pos
    // graph.
    QString conllRelName = "_";
    QString targetConllIdString = "_";

    QStringList miscField;
    if (neType != "_")
    {
#ifdef DEBUG_LP
      LDEBUG << "ConllDumperPrivate::dumpAnalysisGraphVertex specific entity type is" << neType;
      LDEBUG << "ConllDumperPrivate::dumpAnalysisGraphVertex posGraphVertex is" << posGraphVertex;
#endif
      miscField << (QString("NE=") + (first?"B-":"I-") + neType);
      for (const auto& feature: features)
      {
        if(!feature.getName().empty()
           && !feature.getValueString().empty())
        {
          QString featureString;
          QTextStream qts(&featureString);
          qts << "NE-" << QString::fromStdString(feature.getName()) << "=";
          qts << Common::Misc::transcodeToXmlEntities(
            QString::fromStdString(feature.getValueString()));
          miscField << featureString;
        }
      }
    }

    miscField << (QString("Pos=") + QString::number(ft->position()) );
    miscField << (QString("Len=") +  QString::number(ft->length()) );

    if(!hasSpaceAfter(v, anaGraph))
    {
      miscField << QString("SpaceAfter=No");
    }

    miscField << getPredicate(v);

    if (miscField.empty())
    {
      miscField << "_";
    }
    dumpToken(dstream,
              tokenId++, // ID
              QString::fromStdString(inflectedToken), // FORM
              lemmatizedToken, // LEMMA
              micro, // UPOS
              "_", // XPOS
              feats, // FEATS
              targetConllIdString, // HEAD
              conllRelName, // DEPREL
              "_", // DEPS @TODO
              miscField, // MISC
              neType,
              previousNeType,
              ft
    );
  }
  return SUCCESS_ID;
}

void ConllDumperPrivate::flushMultiwordToken(std::shared_ptr<DumperStream>& dstream)
{
  if (m_multiword.lines.empty())
  {
    return;
  }
  if (m_multiword.lines.size() > 1)
  {
    // SpaceAfter=No belongs to the multiword token (UD), not to its words:
    // the token's is the last word's
    bool noSpaceAfter = false;
    for (size_t k = 0; k < m_multiword.lines.size(); ++k)
    {
      auto& line = m_multiword.lines[k];
      const auto tab = line.rfind('\t');
      if (tab == std::string::npos)
        continue;
      auto misc = QString::fromStdString(line.substr(tab + 1)).trimmed().split('|');
      const bool had = misc.removeAll(QString("SpaceAfter=No")) > 0;
      if (k + 1 == m_multiword.lines.size())
        noSpaceAfter = had;
      if (misc.isEmpty())
        misc << "_";
      line = line.substr(0, tab + 1) + misc.join('|').toStdString() + "\n";
    }
    dstream->out() << m_multiword.firstId << "-"
                   << (m_multiword.firstId + m_multiword.lines.size() - 1)
                   << "\t" << oneLine(m_multiword.surface).toStdString() // FORM
                   << "\t_\t_\t_\t_\t_\t_\t_"
                   << "\t" << (noSpaceAfter ? "SpaceAfter=No" : "_") // MISC
                   << std::endl;
  }
  for (const auto& line : m_multiword.lines)
  {
    dstream->out() << line;
  }
  m_multiword = MultiwordToken();
}

void ConllDumperPrivate::dumpToken(
  std::shared_ptr<DumperStream>& dstream,
  int tokenId, // ID
  const QString& inflectedToken, // FORM
  const QString& lemmatizedToken, // LEMMA
  const QString& micro, // UPOS
  const QString& xpos, // XPOS
  const QString& features,// FEATS @TODO
  const QString& targetConllIdString, // HEAD
  const QString& conllRelName, // DEPREL
  const QString& deps, // DEPS @TODO
  const QStringList& miscField,
  const QString& neType,
  const QString& previousNeType,
  const Token* ft)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "ConllDumperPrivate::dumpToken" << tokenId;
#endif
  if (m_format == "CoNLL-U")
  {
    // CONLL-U format
    // https://universaldependencies.org/format.html
    //
    // ID: Word index, integer starting at 1 for each new sentence; may be a
    //      range for multiword tokens; may be a decimal number for empty
    //      nodes (decimal numbers can be lower than 1 but must be greater
    //      than 0).
    // FORM: Word form or punctuation symbol.
    // LEMMA: Lemma or stem of word form.
    // UPOS: Universal part-of-speech tag.
    // XPOS: Language-specific part-of-speech tag; underscore if not
    //        available.
    // FEATS: List of morphological features from the universal feature
    //        inventory or from a defined language-specific extension;
    //        underscore if not available (this is the case currently in
    //        LIMA).
    // HEAD: Head of the current word, which is either a value of ID or
    //        zero (0).
    // DEPREL: Universal dependency relation to the HEAD (root iff HEAD = 0)
    //          or a defined language-specific subtype of one.
    // DEPS: Enhanced dependency graph in the form of a list of head-deprel
    //        pairs. Currently unavailable in LIMA, thus underscore.
    // MISC: Any other annotation. In LIMA, named entities and SRL
    //        information.

    std::ostringstream line;
    line  << tokenId // ID
          << "\t" << oneLine(inflectedToken).toStdString() // FORM
          << "\t" << oneLine(lemmatizedToken).toStdString() // LEMMA
          << "\t" << micro.toStdString() // UPOS
          << "\t" << xpos.toStdString() // XPOS
          << "\t" << features.toStdString() // FEATS @TODO
          << "\t" << targetConllIdString.toStdString() // HEAD
          << "\t" << conllRelName.toStdString() // DEPREL
          << "\t" << deps.toStdString() // DEPS @TODO
          << "\t" << miscField.join('|').toStdString() // MISC
          << "\n";

    // A word of the multiword token being collected: it starts inside the
    // surface
    if (!m_multiword.lines.empty())
    {
      if (ft != nullptr && ft->position() >= m_multiword.begin
          && ft->position() < m_multiword.end)
      {
        m_multiword.lines.push_back(line.str());
        return;
      }
      flushMultiwordToken(dstream);
    }
    // The first word of a multiword token carries its surface
    if (ft != nullptr && !ft->orthographicAlternatives().empty())
    {
      const auto surface = (*sp)[*(ft->orthographicAlternatives().begin())];
      m_multiword.firstId = tokenId;
      m_multiword.begin = ft->position();
      m_multiword.end = ft->position() + surface.size();
      m_multiword.surface = surface;
      m_multiword.lines.push_back(line.str());
      return;
    }
    dstream->out() << line.str();
  }
  else if (m_format == "CoNLL-03")
  {
    // CONLL 2003 format
    //
    // -DOCSTART- -X- O O
    //
    // CRICKET NNP I-NP O
    // - : O O
    // LEICESTERSHIRE NNP I-NP I-ORG
    // TAKE NNP I-NP O


#ifdef DEBUG_LP
    LDEBUG << "ConllDumperPrivate::dumpToken" << tokenId
            << inflectedToken.toStdString() << neType << previousNeType;
#endif
    QString inflectedTokenEscaped = oneLine(inflectedToken);
    inflectedTokenEscaped.replace(" ", "_");
    dstream->out()  << inflectedTokenEscaped.toStdString() // FORM
                    << " " << micro.toStdString() // UPOS
                    << " " << "I-NP";
    if (neType.isEmpty() || neType == "_")
    {
      dstream->out() << " " << "O";
    }
    else
    {
      if (neType == previousNeType)
      {
        dstream->out() << " " << "I-";
      }
      else
      {
        dstream->out() << " " << "B-";
      }
      dstream->out() << neType.toStdString();
    }
    dstream->out() << std::endl;
  }
  else
  {
    DUMPERLOGINIT;
    QString errorMessage;
    QTextStream qts(&errorMessage);
    qts << "ConllDumper::dumpToken unknown format"  << m_format;
    LERROR << errorMessage;
    throw std::runtime_error(errorMessage.toStdString());
  }
}

} // end namespace
} // end namespace
} // end namespace
