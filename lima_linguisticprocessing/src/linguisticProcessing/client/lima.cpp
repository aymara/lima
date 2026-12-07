// Copyright 2019-2022 CEA LIST
// SPDX-FileCopyrightText: 2019-2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/****************************************************************************
**
** Copyright (C) 2018 The Qt Company Ltd.
** Contact: https://www.qt.io/licensing/
**
** This file is part of the Qt for Python examples of the Qt Toolkit.
**
** $QT_BEGIN_LICENSE:BSD$
** Commercial License Usage
** Licensees holding valid commercial Qt licenses may use this file in
** accordance with the commercial license agreement provided with the
** Software or, alternatively, in accordance with the terms contained in
** a written agreement between you and The Qt Company. For licensing terms
** and conditions see https://www.qt.io/terms-conditions. For further
** information use the contact form at https://www.qt.io/contact-us.
**
** BSD License Usage
** Alternatively, you may use this file under the terms of the BSD license
** as follows:
**
** "Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions are
** met:
**   * Redistributions of source code must retain the above copyright
**     notice, this list of conditions and the following disclaimer.
**   * Redistributions in binary form must reproduce the above copyright
**     notice, this list of conditions and the following disclaimer in
**     the documentation and/or other materials provided with the
**     distribution.
**   * Neither the name of The Qt Company Ltd nor the names of its
**     contributors may be used to endorse or promote products derived
**     from this software without specific prior written permission.
**
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
** "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
** LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
** A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
** OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
** OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE."
**
** $QT_END_LICENSE$
**
****************************************************************************/

#include "lima.h"
#include "common/AbstractFactoryPattern/AmosePluginsManager.h"
#include "common/LimaCommon.h"
#include "common/LimaVersion.h"
#include "common/Data/strwstrtools.h"
#include "common/MediaticData/mediaticData.h"
#include "common/MediaProcessors/MediaProcessors.h"
#include "common/MediaProcessors/MediaProcessUnit.h"
#include <common/ProcessUnitFramework/AnalysisContent.h>
#include "common/QsLog/QsLog.h"
#include "common/QsLog/QsLogDest.h"
#include "common/QsLog/QsLogCategories.h"
#include "common/QsLog/QsDebugOutput.h"
#include "common/XMLConfigurationFiles/xmlConfigurationFileParser.h"
#include "common/XMLConfigurationFiles/groupConfigurationStructure.h"
#include "common/XMLConfigurationFiles/moduleConfigurationStructure.h"
#include "common/time/traceUtils.h"
#include "common/tools/FileUtils.h"
#include "common/tools/LimaMainTaskRunner.h"

#include "linguisticProcessing/common/annotationGraph/AnnotationData.h"
#include "linguisticProcessing/common/linguisticData/languageData.h"
#include <linguisticProcessing/common/linguisticData/LimaStringText.h>
#include "linguisticProcessing/common/PropertyCode/PropertyCodeManager.h"
#include "linguisticProcessing/client/LinguisticProcessingClientFactory.h"
#include "linguisticProcessing/client/AnalysisHandlers/BowTextWriter.h"
#include "linguisticProcessing/client/AnalysisHandlers/BowTextHandler.h"
#include "linguisticProcessing/client/AnalysisHandlers/SimpleStreamHandler.h"
#include "linguisticProcessing/client/AnalysisHandlers/LTRTextHandler.h"
#include "linguisticProcessing/client/AnalysisHandlers/PipelineHandlers.h"
#include "linguisticProcessing/core/Automaton/automatonReaderWriter.h"
#include "linguisticProcessing/core/Automaton/recognizer.h"
#include "linguisticProcessing/core/Automaton/SpecificEntityAnnotation.h"
#include <linguisticProcessing/core/LinguisticAnalysisStructure/AnalysisGraph.h>
#include "linguisticProcessing/core/LinguisticAnalysisStructure/MorphoSyntacticData.h"
#include "linguisticProcessing/core/LinguisticProcessors/LinguisticMetaData.h"
#include "linguisticProcessing/core/LinguisticResources/AbstractResource.h"
#include "linguisticProcessing/core/LinguisticResources/LinguisticResources.h"
#include "linguisticProcessing/core/SyntacticAnalysis/DependencyGraph.h"
#include "linguisticProcessing/core/SyntacticAnalysis/SyntacticData.h"
#include "linguisticProcessing/core/TextSegmentation/SegmentationData.h"
#include "tools/automatonCompiler/libautomatonCompiler/recognizerCompiler.h"
#include <deque>
#include <fstream>
#include <functional>
#include <iostream>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <boost/algorithm/string.hpp>
#include <boost/algorithm/string/find_format.hpp>
#include <boost/algorithm/string/finder.hpp>
#include <boost/format.hpp>

#include <QtCore/QCoreApplication>
#include <QtCore/QtGlobal>
#include <QtCore/QString>

#include <QtCore>

using namespace Lima::LinguisticProcessing;
using namespace Lima::LinguisticProcessing::SpecificEntities;
using namespace Lima::LinguisticProcessing::SyntacticAnalysis;
using namespace Lima::Common::AnnotationGraphs;
using namespace Lima::Common::MediaticData;
using LangData = Lima::Common::MediaticData::LanguageData;
using MedData = Lima::Common::MediaticData::MediaticData ;
using namespace Lima::Common::Misc;
using namespace Lima::Common::PropertyCode;
using namespace Lima::Common::XMLConfigurationFiles;
using namespace Lima;

struct character_escaper
{
    template<typename FindResultT>
    std::string operator()(const FindResultT& Match) const
    {
        std::string s;
        for (typename FindResultT::const_iterator i = Match.begin();
             i != Match.end();
             i++) {
            s += boost::str(boost::format("\\x%02x") % static_cast<int>(*i));
        }
        return s;
    }
};


int run(int aargc,char** aargv);

namespace
{
// The number of living analyzers of each media. The process units of a media
// (and the models they load) are shared by its analyzers in the
// MediaProcessors singleton: they are released with the last one. Never
// destroyed, to stay usable by analyzers destroyed at the process exit.
std::mutex& mediaUsersMutex()
{
  static auto* mutex = new std::mutex();
  return *mutex;
}
std::map<std::string, int>& mediaUsers()
{
  static auto* users = new std::map<std::string, int>();
  return *users;
}
}

class LimaAnalyzerPrivate
{
  friend class LimaAnalyzer;
public:
  LimaAnalyzerPrivate(const QStringList& qlangs,
                      const QStringList& qpipelines,
                      const QString& modulePath,
                      const QString& user_config_path,
                      const QString& user_resources_path,
                      const QString& meta);
  ~LimaAnalyzerPrivate();
  LimaAnalyzerPrivate(const LimaAnalyzerPrivate& a) = delete;
  LimaAnalyzerPrivate& operator=(const LimaAnalyzerPrivate& a) = delete;

  void initMetaData();

  /** Inserts the unit at position (see LimaAnalyzer::insertPipelineUnit),
   * the errors prefixed by what */
  bool insertPipelineUnit(const std::string& pipeline,
                          const std::string& media,
                          const std::string& jsonGroupString,
                          int position,
                          const std::string& what);
  bool removePipelineUnit(const std::string& pipeline,
                          const std::string& media,
                          const std::string& unit);
  bool pipelineUnits(const std::string& pipeline,
                     const std::string& media,
                     std::vector<std::string>& units);

  bool addResource(const std::string& media,
                   const std::string& jsonGroupString);
  bool addProcessUnit(const std::string& media,
                      const std::string& jsonGroupString);
  bool addPipeline(const std::string& pipeline,
                   const std::string& media,
                   const std::string& unit);
  bool createPipeline(const std::string& pipeline,
                      const std::string& media);
  bool addEntityType(const std::string& group, const std::string& type);
  bool setRecognizerRules(const std::string& media,
                          const std::string& recognizer,
                          const std::string& rulesFile);
  bool compileRules(const std::string& media,
                    const std::string& rulesFile,
                    const std::string& binFile);
  bool loadRecognizerRules(const std::string& media,
                           const std::string& recognizer,
                           const std::string& binFile);

  /** The recognizer resource named name of the media, nullptr (error set,
   * prefixed by what) if there is none. */
  std::shared_ptr<Automaton::Recognizer> recognizer(const std::string& media,
                                                    const std::string& name,
                                                    const std::string& what);

  /** Runs f, an error (false, error and errorMessage set) if it throws */
  bool guarded(const std::string& what, const std::function<bool()>& f);

  /** Adds to module the group defined by the json string jsonGroupString,
   * with its class as attribute (as in the XML configuration files) */
  bool addGroup(ModuleConfigurationStructure& module,
                const std::string& jsonGroupString);

  /** Gives the error of the last call (if any, or if ok is false) to the
   * analyzer, and resets it here. Returns ok if there was no error. */
  bool report(LimaAnalyzer& analyzer, bool ok);

  /** The error of the last call (see report) */
  bool error = false;
  std::string errorMessage;

  const std::string analyzeText(const std::string& text,
                                const std::string& lang,
                                const std::string& pipeline,
                                const std::string& meta);

  void collectDependencyInformations(std::shared_ptr<Lima::AnalysisContent> analysis);
  void collectVertexDependencyInformations(LinguisticGraphVertex v,
                                           std::shared_ptr<Lima::AnalysisContent> analysis);

  /** Gets the named entity type for the PosGraph vertex @ref posGraphVertex
   * if it is a specific entity. Return "_" otherwise
   */
  QString getNeType(LinguisticGraphVertex posGraphVertex);

  std::pair<QString, int> getConllRelName(LinguisticGraphVertex v);

  const SpecificEntityAnnotation* getSpecificEntityAnnotation(LinguisticGraphVertex v) const;

  bool hasSpaceAfter(LinguisticGraphVertex v, LinguisticGraph* graph);

  QString getMicro(LinguisticAnalysisStructure::MorphoSyntacticData& morphoData);

  QString getFeats(const LinguisticAnalysisStructure::MorphoSyntacticData& morphoData);

  /** Reset all members used to store analysis states. To be called before handling a new analysis. */
  void reset();

  QJsonObject objectFromString(const QString& in);

  QString previousNeType;

  const FsaStringsPool* sp = nullptr;
  MediaId medId;


  const LanguageData* languageData = nullptr;
  const Common::PropertyCode::PropertyAccessor* propertyAccessor = nullptr;
  LinguisticGraph* posGraph = nullptr;
  LinguisticGraph* anaGraph = nullptr;
  AnnotationData* annotationData = nullptr;
  std::shared_ptr<SyntacticData> syntacticData = nullptr;
  std::map< LinguisticGraphVertex,
          std::pair<LinguisticGraphVertex,
                    std::string> > vertexDependencyInformations;
  QMap<QString, QString> conllLimaDepMapping;


  std::map<LinguisticGraphVertex, int> vertexToToken;

  const PropertyCodeManager* propertyCodeManager = nullptr;
  // Fixed members that do not change at each analysis
  /** The handlers given to the analyses, created from the configuration
   * (PipelineHandlers.h) when an analysis needs them, by media and name
   * (nullptr: a handler that cannot be created) */
  std::map<std::pair<MediaId, std::string>,
           std::shared_ptr<AbstractTextualAnalysisHandler>> analysisHandlers;
  /** The handlers named by the units added by addPipelineUnit (they are not
   * in the configuration), by media and pipeline, and by unit name (to drop
   * them with their unit, see removePipelineUnit) */
  std::map<std::pair<MediaId, std::string>,
           std::map<std::string, std::string>> addedUnitsHandlers;
  /** The output of the handlers whose output is not used: discarded (a stream
   * without buffer, safe for all the handlers, unlike a null one) */
  std::shared_ptr<std::ostream> discardedOutput = std::make_shared<std::ostream>(nullptr);
  /** The handlers of an analysis by the pipeline of lang: the ones of its
   * dumpers, simpleStreamHandler (whose output is analyzeText's result) and
   * the ones of the units added by addPipelineUnit */
  std::map<std::string, AbstractAnalysisHandler*> handlersFor(
    const std::string& lang,
    const std::string& pipeline);
  std::shared_ptr< AbstractLinguisticProcessingClient > m_client;
  std::map<std::string,std::string> metaData;
  // Store constructor parameters to be able to implement copy constructor
  QStringList qlangs;
  QStringList qpipelines;
  QString modulePath;
  QString user_config_path;
  QString user_resources_path;
  QString meta;
};


namespace
{
QtMessageHandler previousQtMessageHandler = nullptr;

// The QCoreApplication of the analyzer lives only while it is built (a
// program may create its own one later, e.g. a PySide QApplication), while
// the file watchers of the logging configuration are process-wide: at exit,
// Qt warns that their event dispatcher "has already been destroyed". This
// harmless warning is dropped; the other messages go to the previous handler.
void filterQtMessages(QtMsgType type, const QMessageLogContext& context,
                      const QString& message)
{
  if (message.contains(QLatin1String("event dispatcher has already been destroyed")))
  {
    return;
  }
  if (previousQtMessageHandler != nullptr)
  {
    previousQtMessageHandler(type, context, message);
  }
  else
  {
    std::cerr << message.toStdString() << std::endl;
  }
}

void installQtMessageFilter()
{
  static bool installed = false;
  if (!installed)
  {
    previousQtMessageHandler = qInstallMessageHandler(filterQtMessages);
    installed = true;
  }
}
}

LimaAnalyzerPrivate::LimaAnalyzerPrivate(const QStringList& iqlangs,
                                         const QStringList& iqpipelines,
                                         const QString& imodulePath,
                                         const QString& iuser_config_path,
                                         const QString& iuser_resources_path,
                                         const QString& imeta) :
    qlangs(iqlangs), qpipelines(iqpipelines), modulePath(imodulePath),
    user_config_path(iuser_config_path), user_resources_path(iuser_resources_path), meta(imeta)
{
  int argc = 1;
  char* argv[2] = {(char*)("LimaAnalyzer"), NULL};
  QCoreApplication app(argc, argv);
  installQtMessageFilter();

  if(iqlangs.size() == 0)
  {
    throw LimaException("Must initialize at least one language");
  }
  if(iqpipelines.size() == 0)
  {
    throw LimaException("Must initialize at least one pipeline");
  }

  QStringList additionalPaths({modulePath+"/config"});
  // Add here LIMA_CONF content in front, otherwise it will be ignored
  auto limaConf = QString::fromUtf8(qgetenv("LIMA_CONF").constData());
  if (!limaConf.isEmpty())
    additionalPaths = limaConf.split(LIMA_PATH_SEPARATOR, Qt::SkipEmptyParts) + additionalPaths;
  // Add then the user path in front again such that it takes precedence on environment variable
  if (!user_config_path.isEmpty())
    additionalPaths.push_front(user_config_path);
  auto configDirs = buildConfigurationDirectoriesList(QStringList({"lima"}),
                                                      additionalPaths);
  auto configPath = configDirs.join(LIMA_PATH_SEPARATOR);

  QStringList additionalResourcePaths({modulePath+"/resources"});
  // Add here LIMA_RESOURCES content in front, otherwise it will be ignored
  auto limaRes = QString::fromUtf8(qgetenv("LIMA_RESOURCES").constData());
  if (!limaRes.isEmpty())
    additionalResourcePaths = limaRes.split(LIMA_PATH_SEPARATOR, Qt::SkipEmptyParts) + additionalResourcePaths;
  if (!user_resources_path.isEmpty())
    additionalResourcePaths.push_front(user_resources_path);
  auto resourcesDirs = buildResourcesDirectoriesList(QStringList({"lima"}),
                                                     additionalResourcePaths);
  auto resourcesPath = resourcesDirs.join(LIMA_PATH_SEPARATOR);

  QsLogging::initQsLog(configPath);
  // std::cerr << "QsLog initialized " << configPath.toStdString() << std::endl;
  // Necessary to initialize factories
  Lima::AmosePluginsManager::single();
  // std::cerr << "LimaAnalyzerPrivate::LimaAnalyzerPrivate() plugins manager created" << std::endl;
  if (!Lima::AmosePluginsManager::changeable().loadPlugins(configPath))
  {
    throw InvalidConfiguration("loadLibrary method failed.");
  }
  // qDebug() << "Amose plugins are now initialized";


  std::string lpConfigFile = "lima-analysis.xml";
  std::string commonConfigFile = "lima-common.xml";
  std::string clientId = "lima-coreclient";

  std::string strConfigPath;

  initMetaData();

  std::deque<std::string> pipelines;
  for (const auto& pipeline: qpipelines)
    pipelines.push_back(pipeline.toStdString());


  // uint64_t beginTime=TimeUtils::getCurrentTime();

  std::deque<std::string> langs;
  for (const auto& lang: qlangs)
    langs.push_back(lang.toStdString());
  // std::cerr << "LimaAnalyzerPrivate::LimaAnalyzerPrivate() "
  //           << resourcesPath.toUtf8().constData() << ", "
  //           << configPath.toUtf8().constData() << ", "
  //           << commonConfigFile << ", "
  //           << qlangs.join(",").toStdString() << std::endl;
  // initialize common. Forward the parsed meta data as options so that e.g.
  // "udlang" (the treebank selecting the deeplima models, passed as
  // meta "udlang:eng-UD_English-EWT") is available to the process units at init
  // time via MediaticData::getOptionValue.
  Common::MediaticData::MediaticData::changeable().init(
    resourcesPath.toUtf8().constData(),
    configPath.toUtf8().constData(),
    commonConfigFile,
    langs,
    metaData);
  // std::cerr << "MediaticData initialized" << std::endl;

  bool clientFactoryConfigured = false;
  Q_FOREACH(QString configDir, configDirs)
  {
    if (QFileInfo::exists(configDir + "/" + lpConfigFile.c_str()))
    {
      // std::cerr << "LimaAnalyzerPrivate::LimaAnalyzerPrivate() configuring "
      //     << (configDir + "/" + lpConfigFile.c_str()).toUtf8().constData() << ", "
      //     << clientId << std::endl;

      // initialize linguistic processing
      XMLConfigurationFileParser lpconfig(
          (configDir + "/" + lpConfigFile.c_str()));
      LinguisticProcessingClientFactory::changeable().configureClientFactory(
        clientId,
        lpconfig,
        langs,
        pipelines);
      clientFactoryConfigured = true;
      break;
    }
  }
  if(!clientFactoryConfigured)
  {
    std::cerr << "No LinguisticProcessingClientFactory were configured with"
              << configDirs.join(LIMA_PATH_SEPARATOR).toStdString()
              << "and" << lpConfigFile << std::endl;
    throw LimaException("Configuration failure");
  }
  // std::cerr << "Client factory configured" << std::endl;

  m_client = std::shared_ptr< AbstractLinguisticProcessingClient >(
      std::dynamic_pointer_cast<AbstractLinguisticProcessingClient>(
          LinguisticProcessingClientFactory::single().createClient(clientId)));

  // The handlers are created from the configuration by the analyses that
  // need them (handlersFor)
  std::lock_guard<std::mutex> lock(mediaUsersMutex());
  for (const auto& lang: QSet<QString>(qlangs.begin(), qlangs.end()))
    ++mediaUsers()[lang.toStdString()];
  // std::cerr << "LimaAnalyzerPrivate constructor done" << std::endl;

}

LimaAnalyzerPrivate::~LimaAnalyzerPrivate()
{
  // Release the process units of the medias no other analyzer uses: they
  // would stay in the MediaProcessors singleton until the end of the process
  std::lock_guard<std::mutex> lock(mediaUsersMutex());
  for (const auto& lang: QSet<QString>(qlangs.begin(), qlangs.end()))
  {
    auto& users = mediaUsers();
    auto it = users.find(lang.toStdString());
    if (it == users.end() || --it->second > 0)
      continue;
    users.erase(it);
    try
    {
      MediaProcessors::changeable().releaseMedia(
        MediaticData::single().getMediaId(lang.toStdString()));
    }
    catch (const std::exception& e)
    {
      std::cerr << "LimaAnalyzer: cannot release media " << lang.toStdString()
                << ": " << e.what() << std::endl;
    }
  }
}

LimaAnalyzer::LimaAnalyzer(const std::string& langs,
                           const std::string& pipelines,
                           const std::string& modulePath,
                           const std::string& user_config_path,
                           const std::string& user_resources_path,
                           const std::string& meta)
{
  try
  {
    QStringList qlangs = QString::fromStdString(langs).split(",", Qt::SkipEmptyParts);
    QStringList qpipelines = QString::fromStdString(pipelines).split(",", Qt::SkipEmptyParts);
    m_d = new LimaAnalyzerPrivate(qlangs, qpipelines,
                                  QString::fromStdString(modulePath),
                                  QString::fromStdString(user_config_path),
                                  QString::fromStdString(user_resources_path),
                                  QString::fromStdString(meta));
  }
  catch (const std::exception& e)  // deeplima throws std exceptions (missing files): not std::terminate
  {
    std::cerr << "Lima internal error: " << e.what() << std::endl;
    m_d = nullptr;
    error = true;
    errorMessage = e.what();
  }
}

LimaAnalyzer::~LimaAnalyzer()
{
  delete m_d;
}

LimaAnalyzer::LimaAnalyzer(const LimaAnalyzer& a)
{
  try
  {
    m_d = new LimaAnalyzerPrivate(a.m_d->qlangs, a.m_d->qpipelines,
                                a.m_d->modulePath,
                                a.m_d->user_config_path,
                                a.m_d->user_resources_path,
                                a.m_d->meta);
  }
  catch (const std::exception& e)  // deeplima throws std exceptions (missing files): not std::terminate
  {
    std::cerr << "Lima internal error: " << e.what() << std::endl;
    m_d = nullptr;
    error = true;
    errorMessage = e.what();
  }
  // std::cerr << "LimaAnalyzer::LimaAnalyzer copy constructor" << std::endl;
}

LimaAnalyzer& LimaAnalyzer::operator=(const LimaAnalyzer& a)
{
  try
  {
    // std::cerr << "LimaAnalyzer::operator=" << std::endl;
    delete m_d;
    m_d = new LimaAnalyzerPrivate(a.m_d->qlangs, a.m_d->qpipelines,
                                  a.m_d->modulePath,
                                  a.m_d->user_config_path,
                                  a.m_d->user_resources_path,
                                  a.m_d->meta);
    return *this;
  }
  catch (const std::exception& e)  // deeplima throws std exceptions (missing files): not std::terminate
  {
    std::cerr << "Lima internal error: " << e.what() << std::endl;
    m_d = nullptr;
    error = true;
    errorMessage = e.what();
  }
  return *this;
}

void LimaAnalyzerPrivate::reset()
{
  previousNeType = "O";
  sp = nullptr;
  medId = 0;
  languageData = nullptr;
  syntacticData = nullptr;
  propertyAccessor = nullptr;
  posGraph = nullptr;
  anaGraph = nullptr;
  annotationData = nullptr;
  propertyCodeManager = nullptr;
  vertexDependencyInformations.clear();
  conllLimaDepMapping.clear();
  vertexToToken.clear();
}

void LimaAnalyzerPrivate::initMetaData ()
{
  // parse 'meta' argument to add metadata
  if (!meta.isEmpty())
  {
    auto metas = meta.split(",", Qt::SkipEmptyParts);
    for (const auto& aMeta: metas)
    {
      auto kv = aMeta.split(":");
      if (kv.size() != 2)
      {
        std::cerr << "meta argument '"<< aMeta.toStdString() << "' is not of the form XXX:YYY: ignored" << std::endl;
      }
      else
      {
        metaData[kv[0].toStdString()] = kv[1].toStdString();
      }
    }
  }
}

bool LimaAnalyzer::addPipelineUnit(const std::string& pipeline,
                     const std::string& media,
                     const std::string& jsonGroupString)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->insertPipelineUnit(
      pipeline, media, jsonGroupString, std::numeric_limits<int>::max(),
      "addPipelineUnit"));
}

bool LimaAnalyzer::insertPipelineUnit(const std::string& pipeline,
                                      const std::string& media,
                                      const std::string& jsonGroupString,
                                      int position)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->insertPipelineUnit(
      pipeline, media, jsonGroupString, position, "insertPipelineUnit"));
}

QJsonObject LimaAnalyzerPrivate::objectFromString(const QString& in)
{
    QJsonObject obj;

    QJsonDocument doc = QJsonDocument::fromJson(in.toUtf8());

    // check validity of the document
    if(!doc.isNull())
    {
        if(doc.isObject())
        {
            obj = doc.object();
        }
        else
        {
            qDebug() << "Document is not an object" << Qt::endl;
        }
    }
    else
    {
        qDebug() << "Invalid JSON...\n" << in << Qt::endl;
    }

    return obj;
}

bool LimaAnalyzerPrivate::insertPipelineUnit(const std::string& pipeline,
                                             const std::string& media,
                                             const std::string& jsonGroupString,
                                             int position,
                                             const std::string& what)
{
  return guarded(what, [&]() {
    auto jsonDoc = QJsonDocument::fromJson(
      QByteArray::fromStdString(jsonGroupString));
    if (!jsonDoc.isObject())
    {
      error = true;
      errorMessage = what + ": invalid json group " + jsonGroupString;
      return false;
    }
    auto jsonGroup = jsonDoc.object();
    auto mediaid = Lima::Common::MediaticData::MediaticData::single().getMediaId(media);
    auto pipe = MediaProcessors::changeable().getPipelineForId(mediaid, pipeline);
    if (pipe == nullptr)
    {
      error = true;
      errorMessage = what + ": no pipeline '" + pipeline
        + "' for media " + media + " (see createPipeline)";
      return false;
    }
    // managers (Manager*) used in init of ProcessUnits are stored in
    // m_pipelineManagers of MediaProcessors
    const auto& managers = Lima::MediaProcessors::single().managers();
    auto manager = managers.find(mediaid);
    if (manager == managers.end() || manager->second == nullptr)
    {
      error = true;
      errorMessage = what + ": media " + media + " is not initialized";
      return false;
    }

    GroupConfigurationStructure unitConfig(jsonGroup);

    auto pu = MediaProcessUnit::Factory::getFactory(
      jsonGroup["class"].toString().toStdString())->create(
        unitConfig,
        manager->second);
    pipe->insert(position, pu);
    // Its handler, given to the analyses by this pipeline (handlersFor)
    auto handler = jsonGroup["handler"].toString().toStdString();
    if (!handler.empty())
    {
      addedUnitsHandlers[std::make_pair(mediaid, pipeline)][pu->getId()] = handler;
    }

    return true;
  });
}

bool LimaAnalyzer::removePipelineUnit(const std::string& pipeline,
                                      const std::string& media,
                                      const std::string& unit)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->removePipelineUnit(pipeline, media, unit));
}

std::vector<std::string> LimaAnalyzer::pipelineUnits(const std::string& pipeline,
                                                     const std::string& media)
{
  std::vector<std::string> units;
  if (m_d != nullptr)
  {
    m_d->report(*this, m_d->pipelineUnits(pipeline, media, units));
  }
  return units;
}

bool LimaAnalyzerPrivate::removePipelineUnit(const std::string& pipeline,
                                             const std::string& media,
                                             const std::string& unit)
{
  return guarded("removePipelineUnit", [&]() {
    auto mediaid = MedData::single().getMediaId(media);
    auto pipe = MediaProcessors::changeable().getPipelineForId(mediaid, pipeline);
    if (pipe == nullptr)
    {
      error = true;
      errorMessage = "removePipelineUnit: no pipeline '" + pipeline
        + "' for media " + media;
      return false;
    }
    if (pipe->remove(unit) == 0)
    {
      error = true;
      errorMessage = "removePipelineUnit: no unit '" + unit
        + "' in the pipeline '" + pipeline + "' of media " + media;
      return false;
    }
    // The handler it named (if added by addPipelineUnit) is no longer given
    // to the analyses
    auto added = addedUnitsHandlers.find(std::make_pair(mediaid, pipeline));
    if (added != addedUnitsHandlers.end())
    {
      added->second.erase(unit);
    }
    return true;
  });
}

bool LimaAnalyzerPrivate::pipelineUnits(const std::string& pipeline,
                                        const std::string& media,
                                        std::vector<std::string>& units)
{
  return guarded("pipelineUnits", [&]() {
    auto mediaid = MedData::single().getMediaId(media);
    auto pipe = MediaProcessors::single().getPipelineForId(mediaid, pipeline);
    if (pipe == nullptr)
    {
      error = true;
      errorMessage = "pipelineUnits: no pipeline '" + pipeline
        + "' for media " + media;
      return false;
    }
    units = pipe->unitIds();
    return true;
  });
}

bool LimaAnalyzerPrivate::report(LimaAnalyzer& analyzer, bool ok)
{
  if (ok && !error)
  {
    return true;
  }
  analyzer.error = true;
  analyzer.errorMessage = errorMessage;
  error = false;
  errorMessage.clear();
  return false;
}

bool LimaAnalyzer::addResource(const std::string& media,
                               const std::string& jsonGroupString)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->addResource(media, jsonGroupString));
}

bool LimaAnalyzer::addProcessUnit(const std::string& media,
                                  const std::string& jsonGroupString)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->addProcessUnit(media, jsonGroupString));
}

bool LimaAnalyzer::addPipeline(const std::string& pipeline,
                               const std::string& media,
                               const std::string& unit)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->addPipeline(pipeline, media, unit));
}

bool LimaAnalyzer::createPipeline(const std::string& pipeline,
                                  const std::string& media)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->createPipeline(pipeline, media));
}

bool LimaAnalyzer::addEntityType(const std::string& group,
                                 const std::string& type)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->addEntityType(group, type));
}

bool LimaAnalyzer::setRecognizerRules(const std::string& media,
                                      const std::string& recognizer,
                                      const std::string& rulesFile)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->setRecognizerRules(media, recognizer, rulesFile));
}

bool LimaAnalyzer::compileRules(const std::string& media,
                                const std::string& rulesFile,
                                const std::string& binFile)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->compileRules(media, rulesFile, binFile));
}

bool LimaAnalyzer::loadRecognizerRules(const std::string& media,
                                       const std::string& recognizer,
                                       const std::string& binFile)
{
  return m_d != nullptr
    && m_d->report(*this, m_d->loadRecognizerRules(media, recognizer, binFile));
}

bool LimaAnalyzerPrivate::guarded(const std::string& what,
                                  const std::function<bool()>& f)
{
  try
  {
    return f();
  }
  catch (const Lima::LimaException& e)
  {
    error = true;
    errorMessage = what + ": Lima internal error: " + e.what();
  }
  catch (const std::exception& e)
  {
    error = true;
    errorMessage = what + ": " + e.what();
  }
  return false;
}

bool LimaAnalyzerPrivate::addGroup(ModuleConfigurationStructure& module,
                                   const std::string& jsonGroupString)
{
  QJsonParseError jsonError;
  auto jsonDoc = QJsonDocument::fromJson(QByteArray::fromStdString(
    jsonGroupString), &jsonError);
  if (jsonDoc.isNull() || !jsonDoc.isObject())
  {
    error = true;
    errorMessage = "Failed to load json " + jsonGroupString + ":\n"
      + jsonError.errorString().toStdString();
    return false;
  }
  auto jsonGroup = jsonDoc.object();
  auto name = jsonGroup["name"].toString().toStdString();
  auto className = jsonGroup["class"].toString().toStdString();
  if (name.empty() || className.empty())
  {
    error = true;
    errorMessage = "The group " + jsonGroupString
      + " must have a name and a class";
    return false;
  }
  if (module.find(name) != module.end())
  {
    error = true;
    errorMessage = "A group named '" + name + "' already exists in module '"
      + module.getName() + "'";
    return false;
  }
  module.insert(std::make_pair(name, GroupConfigurationStructure(jsonGroup)));
  // The object managers read the class as an attribute of the group (as in
  // the XML configuration files), not as a parameter
  module.addAttributeInGroup(std::string("class"), className, name);
  return true;
}

bool LimaAnalyzerPrivate::addResource(const std::string& media,
                                      const std::string& jsonGroupString)
{
  return guarded("addResource", [&]() {
    auto mediaid = MedData::single().getMediaId(media);
    auto& module = LinguisticResources::changeable().getModuleConfiguration(
      mediaid);
    return addGroup(module, jsonGroupString);
  });
}

bool LimaAnalyzerPrivate::addProcessUnit(const std::string& media,
                                         const std::string& jsonGroupString)
{
  return guarded("addProcessUnit", [&]() {
    auto mediaid = MedData::single().getMediaId(media);
    const auto& managers = MediaProcessors::single().managers();
    auto it = managers.find(mediaid);
    if (it == managers.end() || it->second == nullptr)
    {
      error = true;
      errorMessage = "addProcessUnit: media " + media + " is not initialized";
      return false;
    }
    return addGroup(it->second->getModuleConfigurationStructure(),
                    jsonGroupString);
  });
}

bool LimaAnalyzerPrivate::addPipeline(const std::string& pipeline,
                                      const std::string& media,
                                      const std::string& unit)
{
  return guarded("addPipeline", [&]() {
    auto mediaid = MedData::single().getMediaId(media);
    // A pipelines declaration, as the one of lima-common.xml, of this
    // pipeline only
    QJsonObject mapping;
    mapping[QString::fromStdString(media)] = QString::fromStdString(unit);
    QJsonObject declaration;
    declaration["name"] = QString::fromUtf8("pipelines");
    declaration[QString::fromStdString(pipeline)] = mapping;
    GroupConfigurationStructure group(declaration);
    MediaProcessors::changeable().initPipelines(group, {pipeline});
    if (MediaProcessors::single().getPipelineForId(mediaid, pipeline) == nullptr)
    {
      error = true;
      errorMessage = "addPipeline: cannot create the pipeline '" + pipeline
        + "' of the unit '" + unit + "' for media " + media;
      return false;
    }
    return true;
  });
}

bool LimaAnalyzerPrivate::createPipeline(const std::string& pipeline,
                                         const std::string& media)
{
  return guarded("createPipeline", [&]() {
    auto mediaid = MedData::single().getMediaId(media);
    // addPipeline would replace an existing pipeline (e.g. deepud) for all
    // the analyzers of the process
    if (MediaProcessors::single().getPipelineForId(mediaid, pipeline)
        != nullptr)
    {
      error = true;
      errorMessage = "createPipeline: the pipeline '" + pipeline
        + "' already exists for media " + media;
      return false;
    }
    // An empty ProcessUnitPipeline named after the pipeline, as the "empty"
    // one of the configuration files
    QJsonObject unit;
    unit["name"] = QString::fromStdString(pipeline);
    unit["class"] = QString::fromUtf8("ProcessUnitPipeline");
    unit["processUnitSequence"] = QJsonArray();
    auto unitString = QJsonDocument(unit).toJson(QJsonDocument::Compact)
      .toStdString();
    return addProcessUnit(media, unitString) && !error
      && addPipeline(pipeline, media, pipeline) && !error;
  });
}

bool LimaAnalyzerPrivate::addEntityType(const std::string& group,
                                        const std::string& type)
{
  return guarded("addEntityType", [&]() {
    auto qgroup = QString::fromStdString(group);
    MedData::changeable().addEntityGroup(qgroup);
    MedData::changeable().addEntity(qgroup, QString::fromStdString(type));
    return true;
  });
}

bool LimaAnalyzerPrivate::setRecognizerRules(const std::string& media,
                                             const std::string& recognizer,
                                             const std::string& rulesFile)
{
  return guarded("setRecognizerRules", [&]() {
    auto mediaid = MedData::single().getMediaId(media);
    auto reco = this->recognizer(media, recognizer, "setRecognizerRules");
    if (reco == nullptr)
    {
      return false;
    }
    // The rules are replaced in place: the units using the recognizer keep
    // a pointer to it
    reco->clearRules();
    Automaton::RecognizerCompiler::setRecognizerEncoding("utf8");
    Automaton::RecognizerCompiler compiler(rulesFile);
    compiler.buildRecognizer(*reco, mediaid);
    return true;
  });
}

std::shared_ptr<Automaton::Recognizer> LimaAnalyzerPrivate::recognizer(
  const std::string& media, const std::string& name, const std::string& what)
{
  auto mediaid = MedData::single().getMediaId(media);
  auto reco = std::dynamic_pointer_cast<Automaton::Recognizer>(
    LinguisticResources::single().getResource(mediaid, name));
  if (reco == nullptr)
  {
    error = true;
    errorMessage = what + ": no recognizer '" + name + "' for media " + media;
  }
  return reco;
}

bool LimaAnalyzerPrivate::compileRules(const std::string& media,
                                       const std::string& rulesFile,
                                       const std::string& binFile)
{
  // A recognizer resource of the media (initialized for it, as the one of
  // compile-rules), only used to compile
  static const std::string name = "AymaraRulesCompiler";
  return guarded("compileRules", [&]() {
    auto mediaid = MedData::single().getMediaId(media);
    // Declared by the first analyzer of the process compiling for the media
    // (the resources are shared by the analyzers)
    const auto& module =
      LinguisticResources::changeable().getModuleConfiguration(mediaid);
    if (module.find(name) == module.end()
        && !addResource(media, "{\"name\": \"" + name
                        + "\", \"class\": \"AutomatonRecognizer\", \"rules\": \"\"}"))
    {
      return false;
    }
    auto reco = this->recognizer(media, name, "compileRules");
    if (reco == nullptr)
    {
      return false;
    }
    reco->clearRules();
    // Written next to binFile, then renamed: a failure leaves binFile as it
    // was
    auto tmpFile = binFile + ".tmp";
    try
    {
      Automaton::RecognizerCompiler::setRecognizerEncoding("utf8");
      Automaton::RecognizerCompiler compiler(rulesFile);
      compiler.buildRecognizer(*reco, mediaid);
      Automaton::AutomatonWriter writer;
      writer.writeRecognizer(*reco, tmpFile, mediaid);
    }
    catch (...)
    {
      reco->clearRules();
      QFile::remove(QString::fromStdString(tmpFile));
      throw;
    }
    reco->clearRules();
    auto qbinFile = QString::fromStdString(binFile);
    if ((QFile::exists(qbinFile) && !QFile::remove(qbinFile))
        || !QFile::rename(QString::fromStdString(tmpFile), qbinFile))
    {
      QFile::remove(QString::fromStdString(tmpFile));
      error = true;
      errorMessage = "compileRules: cannot write " + binFile;
      return false;
    }
    return true;
  });
}

bool LimaAnalyzerPrivate::loadRecognizerRules(const std::string& media,
                                              const std::string& recognizer,
                                              const std::string& binFile)
{
  return guarded("loadRecognizerRules", [&]() {
    auto reco = this->recognizer(media, recognizer, "loadRecognizerRules");
    if (reco == nullptr)
    {
      return false;
    }
    auto mediaid = MedData::single().getMediaId(media);
    {
      // The rules of binFile are compiled for a media: this one
      std::ifstream file(binFile, std::ios::in | std::ios::binary);
      if (!file.good())
      {
        error = true;
        errorMessage = "loadRecognizerRules: cannot read " + binFile;
        return false;
      }
      Automaton::AutomatonReader header;
      if (header.readHeader(file) != mediaid)
      {
        error = true;
        errorMessage = "loadRecognizerRules: " + binFile
          + " is not compiled for media " + media;
        return false;
      }
    }
    // The rules are replaced in place (see setRecognizerRules)
    reco->clearRules();
    try
    {
      Automaton::AutomatonReader reader;
      reader.readRecognizer(binFile, *reco);
    }
    catch (...)
    {
      reco->clearRules();
      throw;
    }
    return true;
  });
}

std::string LimaAnalyzer::analyzeText(const std::string& text,
                                    const std::string& lang,
                                    const std::string& pipeline,
                                    const std::string& meta)
{
  // std::cerr << "LimaAnalyzer::analyzeText" << std::endl;
  if (m_d == nullptr || error)
  {
    error = true;
    errorMessage = "Invalid Lima analyzer. Previous error message was: " + errorMessage;
    return "";
  }
  try
  {
    return m_d->analyzeText(text, lang, pipeline, meta);
  }
  catch (const std::exception& e)  // deeplima throws std exceptions (missing files): not std::terminate
  {
    std::cerr << "Lima internal error: " << e.what() << std::endl;
    error = true;
    errorMessage = e.what();
    return "";
  }
}

const std::string LimaAnalyzerPrivate::analyzeText(const std::string& text,
                                    const std::string& lang,
                                    const std::string& pipeline,
                                    const std::string& meta)
{
  // The output of simpleStreamHandler, the result
  std::ostringstream output;
  AbstractTextualAnalysisHandler* textHandler = nullptr;

  auto localMetaData = metaData;
  localMetaData["FileName"]="param";
  auto qmeta = QString::fromStdString(meta).split(",", Qt::SkipEmptyParts);
  for (const auto& m: qmeta)
  {
    auto kv = m.split(":");
    if (kv.size() == 2)
      localMetaData[kv[0].toStdString()] = kv[1].toStdString();
  }

  auto localLang = lang;
  if (localLang.size() == 0)
  {
    localLang = qlangs[0].toStdString();
  }
  auto localPipeline = pipeline;
  if (localPipeline.size() == 0)
  {
    localPipeline = qpipelines[0].toStdString();
  }
  localMetaData["Lang"] = localLang;

  QString contentText = QString::fromUtf8(text.c_str());
  if (contentText.isEmpty())
  {
    std::cerr << "Empty input ! " << std::endl;
  }
  else
  {
    // analyze it
      // std::cerr << "Analyzing " << contentText.toStdString() << std::endl;
    auto handlers = handlersFor(localLang, localPipeline);
    auto textHandlerIt = handlers.find("simpleStreamHandler");
    if (textHandlerIt != handlers.end())
    {
      textHandler = dynamic_cast<AbstractTextualAnalysisHandler*>(textHandlerIt->second);
    }
    if (textHandler != nullptr)
    {
      textHandler->setOut(&output);
    }
    try
    {
      m_client->analyze(contentText, localMetaData, localPipeline, handlers);
    }
    catch (...)
    {
      if (textHandler != nullptr)
      {
        textHandler->setOut(discardedOutput.get());
      }
      throw;
    }
    if (textHandler != nullptr)
    {
      textHandler->setOut(discardedOutput.get());
    }
  }
  return output.str();
}

std::map<std::string, AbstractAnalysisHandler*> LimaAnalyzerPrivate::handlersFor(
    const std::string& lang,
    const std::string& pipeline)
{
  auto media = Lima::Common::MediaticData::MediaticData::single().getMediaId(lang);
  std::set<std::string> names = {"simpleStreamHandler"};
  for (const auto& pipelineHandler: pipelineHandlers(media, pipeline))
  {
    names.insert(pipelineHandler.handler);
  }
  auto added = addedUnitsHandlers.find(std::make_pair(media, pipeline));
  if (added != addedUnitsHandlers.end())
  {
    for (const auto& unitHandler: added->second)
    {
      names.insert(unitHandler.second);
    }
  }
  std::map<std::string, AbstractAnalysisHandler*> result;
  for (const auto& name: names)
  {
    auto key = std::make_pair(media, name);
    auto it = analysisHandlers.find(key);
    if (it == analysisHandlers.end())
    {
      // Created once (nullptr if it cannot be, e.g. an XML handler)
      auto handler = createAnalysisHandler(media, name);
      if (handler != nullptr)
      {
        handler->setOut(discardedOutput.get());
      }
      it = analysisHandlers.emplace(key, handler).first;
    }
    if (it->second != nullptr)
    {
      result[name] = it->second.get();
    }
  }
  return result;
}

QString LimaAnalyzerPrivate::getFeats(const LinguisticAnalysisStructure::MorphoSyntacticData& morphoData)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "getFeats";
#endif
  auto managers = propertyCodeManager->getPropertyManagers();

  QStringList featuresList;
  for (auto i = managers.cbegin(); i != managers.cend(); i++)
  {
    auto key = QString::fromUtf8(i->first.c_str());
    if (key != "MACRO" && key != "MICRO")
    {
      const auto& pa = propertyCodeManager->getPropertyAccessor(key.toStdString());
      LinguisticCode lc = morphoData.firstValue(pa);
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
  LDEBUG << "LimaAnalyzerPrivate::getFeats features:" << features;
#endif

  return features;
}

void LimaAnalyzerPrivate::collectDependencyInformations(std::shared_ptr<Lima::AnalysisContent> analysis)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "LimaAnalyzerPrivate::collectVertexDependencyInformations";
#endif

  auto posGraphData = std::dynamic_pointer_cast<LinguisticAnalysisStructure::AnalysisGraph>(analysis->getData("PosGraph"));
  if (posGraphData == nullptr)
  {
    std::cerr << "Error: PosGraph has not been produced: check pipeline";
    return;
  }

  auto firstVertex = posGraphData->firstVertex();
  auto lastVertex = posGraphData->lastVertex();
  auto v = firstVertex;
  auto [it, it_end] = boost::out_edges(v, *posGraph);
  if (it != it_end)
  {
      v = boost::target(*it, *posGraph);
  }
  else
  {
      v = lastVertex;
  }

  syntacticData = std::dynamic_pointer_cast<SyntacticData>(analysis->getData("SyntacticData"));
  if (syntacticData == nullptr)
  {
    syntacticData = std::make_shared<SyntacticData>(posGraphData.get(), nullptr);
    syntacticData->setupDependencyGraph();
    analysis->setData("SyntacticData", syntacticData);
  }
  int tokenId = 0;

  while (v != lastVertex)
  {
    QString neType = getNeType(v);
    QString neIOB = "O";
    // Collect NE vertices and output them instead of a single line for
    // current v. NE vertices can not only be PosGraph
    // vertices (and thus can just call dumpPosGraphVertex
    // recursively) but also AnalysisGraph vertices. In the latter case, data
    // come partly from the AnalysisGraph and partly from the PosGraph
    // Furthermore, named entities can be recursive...
    if (neType != "_")
    {
      auto matches = annotationData->matches("PosGraph", v, "annot");
      if (!matches.empty())
      {
        for (const auto& vx: matches)
        {
          if (annotationData->hasAnnotation(vx, QString::fromUtf8("SpecificEntity")))
          {
            auto se = annotationData->annotation(vx, QString::fromUtf8("SpecificEntity"))
              .pointerValue<SpecificEntityAnnotation>();
            previousNeType = "O";
            // bool first = true;
            for (const auto& vse : se->vertices())
            {
              collectVertexDependencyInformations(vse, analysis);
              vertexToToken[vse] = tokenId;
              // first = false;
            }
            break;
          }
        }
      }
      else
      {
        auto anaVertices = annotationData->matches("PosGraph", v, "AnalysisGraph");
        auto anaVertex = *anaVertices.begin();
        if (annotationData->hasAnnotation(anaVertex, QString::fromUtf8("SpecificEntity")))
        {
          auto se = annotationData->annotation(anaVertex, QString::fromUtf8("SpecificEntity"))
            .pointerValue<SpecificEntityAnnotation>();
          // All retrieved lines/tokens have the same netype. Depending on the
          // output style (CoNLL 2003, CoNLL-U, …), the generated line is different
          // and the ne-Type includes or not BIO information using in this case the
          // previousNeType member.
          previousNeType = "O";
          // bool first = true;
          vertexToToken[v] = tokenId;
          tokenId++;
          for (const auto& vse : se->vertices())
          {
            auto posVertices = annotationData->matches("AnalysisGraph", vse, "PosGraph");
            auto posVertex = *posVertices.begin();
            // @TODO Should follow instructions here to output all MWE:
            // https://universaldependencies.org/format.html#words-tokens-and-empty-nodes

            // TODO Get correct UD dep relation for relations inside the named entity
            // and for the token that must be linked to the outside. For this one, the
            // relation is the one which links to posGraphVertex to the rest of the pos
            // graph.
            auto [conllRelName, targetConllId] = getConllRelName(v);

            vertexToToken[posVertex] = tokenId;
            // std::cerr << "docFrom_analysis pushing token" << std::endl;
            // first = false;
          }
          previousNeType = neType;
        }
      }
    }
    else
    {
      vertexToToken[v] = tokenId;
      tokenId++;
    }

    collectVertexDependencyInformations(v, analysis);

    auto [it, it_end] = boost::out_edges(v, *posGraph);
    if (it != it_end)
    {
        v = boost::target(*it, *posGraph);
    }
    else
    {
        v = lastVertex;
    }

  }
}

void LimaAnalyzerPrivate::collectVertexDependencyInformations(LinguisticGraphVertex v,
                                                              std::shared_ptr<Lima::AnalysisContent> /*analysis*/)
{
    auto dcurrent = syntacticData->depVertexForTokenVertex(v);
    auto depGraph = syntacticData->dependencyGraph();
    for (auto [dit, dit_end] = boost::out_edges(dcurrent, *depGraph); dit != dit_end; dit++)
    {
        auto typeMap = get(edge_deprel_type, *depGraph);
        auto type = typeMap[*dit];
        auto syntRelName = languageData->getSyntacticRelationName(type);
        auto dest = syntacticData->tokenVertexForDepVertex(
          boost::target(*dit, *depGraph));
        if (syntRelName != "")
        {
          vertexDependencyInformations.insert(std::make_pair(v, std::make_pair(dest, syntRelName)));
        }
    }
}

QString LimaAnalyzerPrivate::getNeType(LinguisticGraphVertex posGraphVertex)
{
  // std::cerr << "LimaAnalyzerPrivate::getNeType "<< posGraphVertex << std::endl;
  auto neType = QString::fromUtf8("_") ;
  if (annotationData != nullptr)
  {
    // Check if the PosGraph vertex holds a specific entity
    // std::cerr << "LimaAnalyzerPrivate::getNeType call matches with " << "PosGraph"
    //     << " and " << posGraphVertex << std::endl;
    auto matches = annotationData->matches("PosGraph", posGraphVertex, "annot");
    // std::cerr << "LimaAnalyzerPrivate::getNeType got" << matches.size() << " matches" << std::endl;
    for (const auto& vx: matches)
    {
      // std::cerr << "LimaAnalyzerPrivate::getNeType on match " << vx << std::endl;
      if (annotationData->hasAnnotation(vx, QString::fromUtf8("SpecificEntity")))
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
      // std::cerr << "LimaAnalyzerPrivate::getNeType checking AnalysisGraph" << std::endl;
      auto anaVertices = annotationData->matches("PosGraph", posGraphVertex, "AnalysisGraph");
      // note: anaVertices size should be 0 or 1
      for (const auto& anaVertex: anaVertices)
      {
        // std::cerr << "LimaAnalyzerPrivate::getNeType on AnalysisGraph vertex " << anaVertex << std::endl;
        auto matches = annotationData->matches("AnalysisGraph", anaVertex, "annot");
        for (const auto& vx: matches)
        {
          // std::cerr << "LimaAnalyzerPrivate::getNeType on ana match " << vx << std::endl;
          if (annotationData->hasAnnotation(vx, QString::fromUtf8("SpecificEntity")))
          {
            auto se = annotationData->annotation(vx, QString::fromUtf8("SpecificEntity"))
                .pointerValue<SpecificEntityAnnotation>();
            neType = MedData::single().getEntityName(se->getType());
            break;
          }
        }
        if (neType != "_") break;
      }
    }
  }
  // std::cerr << "LimaAnalyzerPrivate::getNeType for " << posGraphVertex << ". result = " << neType << std::endl;
  return neType;
}

std::pair<QString, int> LimaAnalyzerPrivate::getConllRelName(LinguisticGraphVertex v)
{
#ifdef DEBUG_LP
  DUMPERLOGINIT;
  LDEBUG << "LimaAnalyzerPrivate::getConllRelName" << v << vertexDependencyInformations.count(v);
#endif
  QString conllRelName = "_";
  int targetConllId = 0;
  if (vertexDependencyInformations.count(v) != 0)
  {
    auto target = vertexDependencyInformations.find(v)->second.first;
#ifdef DEBUG_LP
    LDEBUG << "LimaAnalyzerPrivate::getConllRelName target saved for" << v << "is" << target;
#endif
    if (vertexToToken.find(target) != vertexToToken.end())
    {
      targetConllId =  vertexToToken.find(target)->second;
    }
    else if (vertexDependencyInformations.find(v)->second.second != "root"
             && vertexDependencyInformations.find(v)->second.second != "ROOT")
    {
      // The root's target is the sentence boundary vertex, not a token
      DUMPERLOGINIT;
      LERROR << "LimaAnalyzerPrivate::getConllRelName target" << target << "not found in segmentation mapping";
    }
#ifdef DEBUG_LP
    LDEBUG << "LimaAnalyzerPrivate::getConllRelName conll target saved for " << v << " is " << targetConllId;
#endif
    auto relName = QString::fromStdString(vertexDependencyInformations.find(v)->second.second);
#ifdef DEBUG_LP
    LDEBUG << "LimaAnalyzerPrivate::getConllRelName the lima dependency tag for " << v << " is " << relName;
#endif
    if (conllLimaDepMapping.contains(relName))
    {
      conllRelName = conllLimaDepMapping[relName];
    }
    else
    {
      conllRelName = relName;
//             LERROR << "LimaAnalyzerPrivate::getConllRelName" << relName << "not found in mapping";
    }

    // There is no way for vertex to have 0 as head.
    if (conllRelName == "root")
    {
      targetConllId = 0;
    }
  }
  else
  {
#ifdef DEBUG_LP
    LDEBUG << "LimaAnalyzerPrivate::getConllRelName no target saved for" << v;
#endif
  }
#ifdef DEBUG_LP
    LDEBUG << "LimaAnalyzerPrivate::getConllRelName result for" << v << "is" << conllRelName << targetConllId;
#endif
  return { conllRelName, targetConllId };
}

const SpecificEntityAnnotation* LimaAnalyzerPrivate::getSpecificEntityAnnotation(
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

bool LimaAnalyzerPrivate::hasSpaceAfter(LinguisticGraphVertex v, LinguisticGraph* graph)
{
  auto ft = get(vertex_token, *graph, v);
  bool SpaceAfter = true;
  LinguisticGraphOutEdgeIt outIter, outIterEnd;
  for (auto [outIter, outIterEnd] = boost::out_edges(v, *graph);
        outIter != outIterEnd; outIter++)
  {
      auto next = boost::target(*outIter, *graph);
      auto nt = get(vertex_token, *graph, next);
      if( nt != nullptr && (nt->position() == ft->position()+ft->length()) )
      {
          SpaceAfter = false;
          break;
      }
  }
  return SpaceAfter;
}

QString LimaAnalyzerPrivate::getMicro(LinguisticAnalysisStructure::MorphoSyntacticData& morphoData)
{
  return QString::fromUtf8(static_cast<const LangData&>(
      MedData::single().mediaData(medId)).getPropertyCodeManager()
        .getPropertyManager("MICRO")
        .getPropertySymbolicValue(morphoData.firstValue(
          *propertyAccessor)).c_str());
}
