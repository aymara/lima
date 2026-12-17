// Copyright 2002-2022 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include <QtCore/QFile>
#include <QtCore/QTextStream>

#include "common/AbstractFactoryPattern/SimpleFactory.h"
#include "common/misc/Exceptions.h"
#include "common/tools/FileUtils.h"
#include "common/Data/strwstrtools.h"
#include "common/MediaticData/mediaticData.h"
#include "common/time/timeUtilsController.h"

#include "linguisticProcessing/common/helpers/ConfigurationHelper.h"
#include "linguisticProcessing/common/helpers/LangCodeHelpers.h"
#include "linguisticProcessing/common/annotationGraph/AnnotationData.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/AnalysisGraph.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/Token.h"
#include "linguisticProcessing/core/Automaton/recognizerMatch.h"
#include "linguisticProcessing/core/Automaton/recognizerData.h"
#include "linguisticProcessing/core/Automaton/SpecificEntityAnnotation.h"
#include "linguisticProcessing/core/Automaton/EntityFeatures.h"
#include "linguisticProcessing/core/SpecificEntities/SpecificEntitiesConstraints.h"
#include "linguisticProcessing/core/TextSegmentation/SegmentationData.h"

#include "RnnNER.h"
#include "deeplima/token_sequence_analyzer.h"
#include "deeplima/token_type.h"
#include "helpers/path_resolver.h"

#include <set>

#define DEBUG_THIS_FILE true

using namespace Lima::Common::XMLConfigurationFiles;
using namespace Lima::Common::MediaticData;
using namespace Lima::Common::Misc;
using namespace Lima::Common::AnnotationGraphs;
using namespace Lima::LinguisticProcessing::LinguisticAnalysisStructure;
using namespace Lima::LinguisticProcessing::Automaton;
using namespace Lima::LinguisticProcessing::ApplyRecognizer;
using namespace deeplima;


namespace Lima::LinguisticProcessing::DeepLimaUnits::RnnNER
{

#if defined(DEBUG_LP) && defined(DEBUG_THIS_FILE)
#define LOG_MESSAGE(stream, msg) stream << msg;
#define LOG_MESSAGE_WITH_PROLOG(stream, msg) PTLOGINIT; LOG_MESSAGE(stream, msg);
#else
#define LOG_MESSAGE(stream, msg) ;
#define LOG_MESSAGE_WITH_PROLOG(stream, msg) ;
#endif

static SimpleFactory<MediaProcessUnit, RnnNER> rnnnerFactory(RNNNER_CLASSID); // clazy:exclude=non-pod-global-static

CONFIGURATIONHELPER_LOGGING_INIT(PTLOGINIT);

/** A span of tokens tagged with one entity type */
struct EntitySpan
{
  size_t begin; // index of the first token
  size_t end;   // index after the last token
  QString type; // model entity type, e.g. PER
};

/** Decodes IOB tags into spans.
 *
 * Lenient: an I- tag that does not continue an entity of the same type starts
 * a new one (IOB1 style), and the tokens flagged as blocked (already entities)
 * end the current span and never start one. A span ends at the last token of
 * a sentence: an entity across a sentence boundary breaks the sentences of the
 * dumpers.
 */
std::vector<EntitySpan> decodeIob(const std::vector<std::string>& tags,
                                  const std::vector<bool>& blocked,
                                  const std::vector<bool>& sentenceEnd)
{
  std::vector<EntitySpan> spans;
  bool inSpan = false;
  EntitySpan current{0, 0, QString()};
  for (size_t i = 0; i < tags.size(); ++i)
  {
    const auto tag = QString::fromStdString(tags[i]);
    const bool isEntityTag = !blocked[i] && tag.size() > 2
        && (tag.startsWith("B-") || tag.startsWith("I-"));
    const auto type = isEntityTag ? tag.mid(2) : QString();
    const bool continues = inSpan && isEntityTag && tag.startsWith("I-")
        && type == current.type;
    if (continues)
    {
      current.end = i + 1;
      if (sentenceEnd[i])
      {
        spans.push_back(current);
        inSpan = false;
      }
      continue;
    }
    if (inSpan)
    {
      spans.push_back(current);
      inSpan = false;
    }
    if (isEntityTag)
    {
      current = EntitySpan{i, i + 1, type};
      inSpan = true;
    }
    if (inSpan && sentenceEnd[i])
    {
      spans.push_back(current);
      inSpan = false;
    }
  }
  if (inSpan)
  {
    spans.push_back(current);
  }
  return spans;
}

class RnnNERPrivate: public ConfigurationHelper
{
public:
  RnnNERPrivate();
  ~RnnNERPrivate() = default;

  void init(GroupConfigurationStructure& unitConfiguration);
  void loadTypeMap(const QString& filepath);
  /** Runs the model on the tokens and returns one tag per token */
  std::vector<std::string> tag(std::vector<segmentation::token_pos>& buffer);

  MediaId m_language;
  std::string m_graphName;
  QString m_data;
  std::shared_ptr< TokenSequenceAnalyzer<> > m_tagger;
  std::function<void()> m_load_fn;
  PathResolver m_pResolver;
  std::vector<std::string> m_tags;
  std::map<QString, EntityType> m_typeMap;
  bool m_loaded;
};

RnnNERPrivate::RnnNERPrivate():
    ConfigurationHelper("RnnNERPrivate", THIS_FILE_LOGGING_CATEGORY()),
    m_language(0),
    m_graphName("PosGraph"),
    m_tagger(nullptr),
    // The embeddings are found in the analyzer's resources path, as in
    // RnnTokensAnalyzer, not only in LIMA_RESOURCES and the user data directory
    m_pResolver(MediaticData::single().getResourcesPath()),
    m_loaded(false)
{
}

RnnNER::RnnNER(): m_d(new RnnNERPrivate())
{
}

RnnNER::~RnnNER()
{
  delete m_d;
}

void RnnNER::init(GroupConfigurationStructure& unitConfiguration, Manager* manager)
{
  LOG_MESSAGE_WITH_PROLOG(LDEBUG, "RnnNER::init");

  m_d->m_language = manager->getInitializationParameters().media;
  m_d->init(unitConfiguration);
}

LimaStatusCode RnnNER::process(AnalysisContent& analysis) const
{
  TimeUtils::updateCurrentTime();
  TimeUtilsController RnnNERProcessTime("RnnNER");
  LOG_MESSAGE_WITH_PROLOG(LDEBUG, "start RnnNER");
  m_d->m_load_fn();

  auto anagraph = std::dynamic_pointer_cast<AnalysisGraph>(analysis.getData(m_d->m_graphName));
  if (anagraph == nullptr)
  {
    PTLOGINIT;
    LERROR << "Can't process RnnNER: missing data" << m_d->m_graphName;
    return MISSING_DATA;
  }
  auto annotationData = std::dynamic_pointer_cast<AnnotationData>(analysis.getData("AnnotationData"));
  if (annotationData == nullptr)
  {
    PTLOGINIT;
    LERROR << "Can't process RnnNER: missing data AnnotationData";
    return MISSING_DATA;
  }
  const auto graphId = anagraph->getGraphId();
  auto graph = anagraph->getGraph();
  auto vTokens = get(vertex_token, *graph);

  // The tokens, in order. The graph is linear at this point.
  std::vector<LinguisticGraphVertex> vertices;
  {
    auto v = anagraph->firstVertex();
    const auto last = anagraph->lastVertex();
    while (v != last)
    {
      if (v != anagraph->firstVertex() && vTokens[v] != nullptr)
      {
        vertices.push_back(v);
      }
      LinguisticGraphOutEdgeIt it, it_end;
      boost::tie(it, it_end) = boost::out_edges(v, *graph);
      v = (it != it_end) ? boost::target(*it, *graph) : last;
    }
  }
  if (vertices.empty())
  {
    return SUCCESS_ID;
  }

  // Sentence-final tokens, from the sentence boundaries, which may be defined
  // on another graph (the AnalysisGraph, when working on the PosGraph)
  std::set<LinguisticGraphVertex> sentenceFinal;
  auto sb = std::dynamic_pointer_cast<SegmentationData>(analysis.getData(m_d->m_data.toStdString()));
  if (sb != nullptr)
  {
    const auto sbGraphId = sb->getGraphId();
    auto sbGraph = std::dynamic_pointer_cast<AnalysisGraph>(analysis.getData(sbGraphId));
    if (sbGraph != nullptr)
    {
      auto g = sbGraph->getGraph();
      auto sbTokens = get(vertex_token, *g);
      for (const auto& segment : sb->getSegments())
      {
        std::set<LinguisticGraphVertex> ends;
        const auto endV = segment.getLastVertex();
        if (sbTokens[endV] != nullptr)
        {
          ends.insert(endV);
        }
        else
        {
          // getLastVertex() is the boundary after the last token
          LinguisticGraphInEdgeIt ie, ie_end;
          for (boost::tie(ie, ie_end) = boost::in_edges(endV, *g); ie != ie_end; ++ie)
          {
            ends.insert(boost::source(*ie, *g));
          }
        }
        for (auto e : ends)
        {
          if (sbGraphId == graphId)
          {
            sentenceFinal.insert(e);
          }
          else
          {
            for (auto m : annotationData->matches(sbGraphId, e, graphId))
            {
              sentenceFinal.insert(m);
            }
          }
        }
      }
    }
  }

  // Tokens already recognized as entities: the model sees them but no entity
  // is created over them
  std::vector<bool> blocked(vertices.size(), false);
  const auto seAnnotation = QString::fromUtf8("SpecificEntity");
  for (size_t i = 0; i < vertices.size(); ++i)
  {
    for (auto agv : annotationData->matches(graphId, vertices[i], "annot"))
    {
      if (annotationData->hasAnnotation(agv, seAnnotation))
      {
        blocked[i] = true;
        break;
      }
    }
  }

  // deeplima's token_pos::m_len is a byte length: keep the UTF-8 forms alive
  std::vector<std::string> forms;
  forms.reserve(vertices.size());
  std::vector<segmentation::token_pos> buffer(vertices.size());
  for (size_t i = 0; i < vertices.size(); ++i)
  {
    forms.push_back(vTokens[vertices[i]]->stringForm().toStdString());
  }
  for (size_t i = 0; i < vertices.size(); ++i)
  {
    auto& token = buffer[i];
    token.m_offset = vTokens[vertices[i]]->position();
    token.m_len = forms[i].size();
    token.m_pch = forms[i].c_str();
    token.m_flags = (sentenceFinal.count(vertices[i]) > 0)
        ? token_flags_t::sentence_brk : token_flags_t::none;
  }

  const auto tags = m_d->tag(buffer);
  if (tags.size() != vertices.size())
  {
    PTLOGINIT;
    LERROR << "RnnNER: got" << tags.size() << "tags for" << vertices.size()
           << "tokens: no entity created";
    return SUCCESS_ID;
  }

  std::vector<bool> sentenceEnd(vertices.size(), false);
  for (size_t i = 0; i < vertices.size(); ++i)
  {
    sentenceEnd[i] = sentenceFinal.count(vertices[i]) > 0;
  }
  LOG_MESSAGE(LDEBUG, "RnnNER:" << vertices.size() << "tokens,"
                          << sentenceFinal.size() << "sentence ends");
  const auto spans = decodeIob(tags, blocked, sentenceEnd);
  if (spans.empty())
  {
    return SUCCESS_ID;
  }

  // CreateSpecificEntity needs a RecognizerData on the graph it works on
  auto previousRecoData = analysis.getData("RecognizerData");
  auto recoData = std::make_shared<RecognizerData>();
  auto resultData = new RecognizerResultData(graphId);
  recoData->setResultData(resultData);
  analysis.setData("RecognizerData", recoData);

  SpecificEntities::CreateSpecificEntity createEntity(m_d->m_language);
  // The ModEx rules that run after (ner-fusion) may build larger entities on
  // the neural ones, but not re-type them
  createEntity.setProtectEntities(true);
  for (const auto& span : spans)
  {
    auto typeIt = m_d->m_typeMap.find(span.type);
    if (typeIt == m_d->m_typeMap.end())
    {
      LOG_MESSAGE_WITH_PROLOG(LDEBUG, "RnnNER: no LIMA entity type for" << span.type);
      continue;
    }
    RecognizerMatch match(anagraph.get());
    LimaString str;
    uint64_t previousEnd = 0;
    for (auto i = span.begin; i < span.end; ++i)
    {
      const auto token = vTokens[vertices[i]];
      match.addBackVertex(vertices[i], true, "SE");
      if (i > span.begin && token->position() > previousEnd)
      {
        str += " ";
      }
      str += token->stringForm();
      previousEnd = token->position() + token->length();
    }
    match.setType(typeIt->second);
    match.features().setFeature(DEFAULT_ATTRIBUTE, str);
    LOG_MESSAGE_WITH_PROLOG(LDEBUG, "RnnNER: entity" << span.type << str);
    createEntity(match, analysis);
  }

  recoData->deleteResultData();
  if (previousRecoData != nullptr)
  {
    analysis.setData("RecognizerData", previousRecoData);
  }
  else
  {
    analysis.removeData("RecognizerData");
  }

  TimeUtils::logElapsedTime("RnnNER");
  return SUCCESS_ID;
}

void RnnNERPrivate::init(GroupConfigurationStructure& unitConfiguration)
{
  m_data = QString::fromStdString(getStringParameter(unitConfiguration, "data", 0, "SentenceBoundaries"));
  m_graphName = getStringParameter(unitConfiguration, "graph", 0, "PosGraph");
  auto model_prefix = QString::fromStdString(getStringParameter(
    unitConfiguration, "model_prefix", ConfigurationHelper::REQUIRED | ConfigurationHelper::NOT_EMPTY));

  LOG_MESSAGE_WITH_PROLOG(LDEBUG, "RnnNERPrivate::init" << model_prefix);

  QString lang_str = MediaticData::single().media(m_language).c_str();
  QString resources_path = MediaticData::single().getResourcesPath().c_str();
  std::string udlang;
  MediaticData::single().getOptionValue("udlang", udlang);

  if (!fix_lang_codes(lang_str, udlang))
  {
    LIMA_EXCEPTION_SELECT_LOGINIT(PTLOGINIT,
                                  "RnnNERPrivate::init: Can't parse language id " << udlang.c_str(),
                                  Lima::InvalidConfiguration);
  }

  // "$lang" is the language code part of the treebank name (eng for
  // eng-UD_English-EWT): the NER models do not depend on the treebank.
  // model_prefix may list several names, separated by commas: the first one
  // found is loaded (ner-$lang-nc,ner-$lang: the optional non-commercial model
  // when it is installed, else the default one)
  const auto lang = QString::fromStdString(udlang.substr(0, udlang.find('-')));
  QString model_name;
  QString model_file_name;
  QStringList tried;
  for (auto candidate: model_prefix.split(',', Qt::SkipEmptyParts))
  {
    candidate = candidate.trimmed();
    candidate.replace(QString("$udlang"), QString::fromStdString(udlang));
    candidate.replace(QString("$lang"), lang);
    tried << candidate;
    model_file_name = findFileInPaths(resources_path,
                                      QString::fromUtf8("/RnnNER/%1/%2.pt")
                                      .arg(lang_str, candidate));
    if (!model_file_name.isEmpty())
    {
      model_name = candidate;
      break;
    }
  }
  if (model_file_name.isEmpty())
  {
    LIMA_EXCEPTION_SELECT_LOGINIT(PTLOGINIT,
                                  "RnnNERPrivate::init: no NER model file RnnNER/" << lang_str
                                  << "/{" << tried.join(',') << "}.pt in " << resources_path,
                                  Lima::InvalidConfiguration);
  }
  {
    PTLOGINIT;
    LINFO << "RnnNERPrivate::init: NER model" << model_file_name;
  }

  // Default model types to LIMA entity types mapping (WikiNER, CoNLL-03)
  m_typeMap.clear();
  const std::map<QString, QString> defaultTypes = {
    {"PER", "Person.PERSON"},
    {"LOC", "Location.LOCATION"},
    {"ORG", "Organization.ORGANIZATION"},
    {"MISC", "Miscellaneous.MISCELLANEOUS"}};
  for (const auto& [type, limaType] : defaultTypes)
  {
    try
    {
      m_typeMap[type] = MediaticData::single().getEntityType(limaType);
    }
    catch (const LimaException&)
    {
      PTLOGINIT;
      LWARN << "RnnNERPrivate::init: unknown entity type" << limaType
            << ": the" << type << "entities will be ignored";
    }
  }
  auto config_file_name = findFileInPaths(resources_path,
                                          QString::fromUtf8("/RnnNER/%1/%2.cfg")
                                          .arg(lang_str, model_name));
  if (!config_file_name.isEmpty())
  {
    loadTypeMap(config_file_name);
  }

  m_load_fn = [this, model_file_name]()
  {
    if (m_loaded)
    {
      return;
    }
    m_tagger = std::make_shared< TokenSequenceAnalyzer<> >(model_file_name.toStdString(),
                                                           "", "", "", "", "", "",
                                                           m_pResolver, 1024, 8);
    m_tagger->register_handler([this](std::shared_ptr< StringIndex > stridx,
                                      const token_buffer_t<>& tokens,
                                      const std::vector<StringIndex::idx_t>& lemmata,
                                      std::shared_ptr< StdMatrix<uint8_t> > classes,
                                      size_t begin,
                                      size_t end)
    {
      const auto& tagNames = m_tagger->get_classes()[0];
      TokenSequenceAnalyzer<>::TokenIterator ti(*stridx, tokens, lemmata, classes, begin, end);
      while (!ti.end())
      {
        m_tags.push_back(tagNames[ti.token_class(0)]);
        ti.next();
      }
    });
    m_loaded = true;
  };

  if (!isInitLazy())
  {
    m_load_fn();
  }
}

std::vector<std::string> RnnNERPrivate::tag(std::vector<segmentation::token_pos>& buffer)
{
  m_tags.clear();
  (*m_tagger)(buffer, buffer.size());
  m_tagger->finalize();
  return std::move(m_tags);
}

void RnnNERPrivate::loadTypeMap(const QString& filepath)
{
  QFile file(filepath);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
  {
    throw Lima::BadFileException("Cannot open the NER types file " + filepath.toStdString());
  }
  QTextStream in(&file);
  while (!in.atEnd())
  {
    const auto line = in.readLine().simplified();
    if (line.isEmpty() || line.startsWith("#"))
    {
      continue;
    }
    const auto i = line.indexOf(":");
    if (i <= 0)
    {
      PTLOGINIT;
      LWARN << "RnnNER: invalid line in" << filepath << ":" << line;
      continue;
    }
    // Accept "PER:..." as well as "B-PER:..."
    auto type = line.left(i).trimmed();
    if (type.startsWith("B-") || type.startsWith("I-"))
    {
      type = type.mid(2);
    }
    auto limaType = line.mid(i + 1).trimmed();
    if (limaType.startsWith("B-") || limaType.startsWith("I-"))
    {
      limaType = limaType.mid(2);
    }
    try
    {
      m_typeMap[type] = MediaticData::single().getEntityType(limaType);
    }
    catch (const LimaException&)
    {
      PTLOGINIT;
      LWARN << "RnnNER: unknown entity type" << limaType << "in" << filepath;
      m_typeMap.erase(type);
    }
  }
}

}
