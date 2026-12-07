// Copyright 2002-2021 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "MediaProcessors.h"

#include "MediaProcessUnit.h"
#include "MediaAnalysisDumper.h"

#include "common/XMLConfigurationFiles/moduleConfigurationStructure.h"
#include "common/XMLConfigurationFiles/xmlConfigurationFileExceptions.h"
#include "common/MediaticData/mediaticData.h"
#include "common/tools/FileUtils.h"
#include <iostream>
#include <memory>
#include <vector>


using namespace std;
using namespace Lima::Common::XMLConfigurationFiles;
using namespace Lima::Common::MediaticData;

namespace Lima {

class MediaProcessorsPrivate
{
  friend class MediaProcessors;

  MediaProcessorsPrivate();
  MediaProcessorsPrivate(const MediaProcessorsPrivate& /*mpp*/) {}
  virtual ~MediaProcessorsPrivate() {}

  std::map<MediaId,MediaProcessUnit::Manager*> m_pipelineManagers;
  std::map<std::string,std::map<MediaId,std::shared_ptr<MediaProcessUnitPipeline>> > m_pipelines;

//   std::map<MediaId,MediaAnalysisDumper::Manager*> m_dumperManagers;
  std::map<std::string,std::map<MediaId,std::shared_ptr<MediaAnalysisDumper> > > m_analysisDumpers;

  /** The process units manager a media had before initMedia initialized it
   * again. Its pipelines stay in m_pipelines (and usable) until initPipelines
   * replaces them by the ones of the new manager, or keeps them if these cannot
   * all be created (issue #237). */
  struct PreviousMedia
  {
    MediaProcessUnit::Manager* manager = nullptr;
    // the ids of the pipelines the media had
    std::set<std::string> pipelines;
  };
  std::map<MediaId, PreviousMedia> m_previous;

  /** Removes the pipelines and analysis dumpers of a media and deletes its
   * process units manager (thus its process units, unless a pipeline in use
   * still holds them). */
  void release(MediaId med);

  /** Gives back to the medias initialized again their previous manager (their
   * previous pipelines are still in place), deleting the new managers. */
  void rollback();

  /** Instantiates the pipeline @ref id of the media @ref med from its manager.
   * Returns nullptr on failure, with in @ref reason why: empty when the
   * pipeline is just not defined for this media. */
  std::shared_ptr<MediaProcessUnitPipeline> initPipeline(
      const std::string& id,
      const std::map<std::string,std::string>& pipelineMapping,
      MediaId med,
      MediaProcessUnit::Manager* manager,
      std::string& reason);

  // recursive read of configuration files
  void includeProcessors(Common::XMLConfigurationFiles::ModuleConfigurationStructure& module,
                          Common::XMLConfigurationFiles::ModuleConfigurationStructure& newModule);


};

MediaProcessorsPrivate::MediaProcessorsPrivate() :
    m_pipelineManagers(), m_pipelines(), m_analysisDumpers()
{
}

MediaProcessors::MediaProcessors() :
    Singleton<MediaProcessors>(),
    m_d(new MediaProcessorsPrivate())
{
}

MediaProcessors::MediaProcessors(const MediaProcessors& mp) :
    Singleton<MediaProcessors>(),
    m_d(new MediaProcessorsPrivate(*mp.m_d))
{
}

MediaProcessors::~MediaProcessors()
{
  for (auto it = m_d->m_pipelineManagers.begin();
       it != m_d->m_pipelineManagers.end(); it++ )
  {
    delete it->second;
    it->second=0;
  }
  for (auto& [med, previous]: m_d->m_previous)
    delete previous.manager;
  //   for (std::map<MediaId,MediaAnalysisDumper::Manager*>::iterator it=m_dumperManagers.begin();
  //        it!=m_dumperManagers.end();
  //        it++)
  //   {
  //     delete it->second;
  //     it->second=0;
  //   }
  delete m_d;
}

const std::map<MediaId,MediaProcessUnit::Manager*>& MediaProcessors::managers() const
{
  return m_d->m_pipelineManagers;
}

void MediaProcessors::initMedia (
    MediaId med,
    Common::XMLConfigurationFiles::ModuleConfigurationStructure& confProc )
{
#ifdef DEBUG_CD
  PROCESSORSLOGINIT;
  LDEBUG << "MediaProcessors::initMedia" << med;
#endif

  MediaProcessUnitInitializationParameters lpuinit;
  lpuinit.media=med;
  auto manager = std::make_unique<MediaProcessUnit::Manager>(confProc, lpuinit);

  //   MediaAnalysisDumperInitializationParameters ladinit;
  //   ladinit.media=med;
  //   m_dumperManagers[lang]=new MediaAnalysisDumper::Manager(confDump,ladinit);

  // Recursive init for 'Processors'
  auto& module = manager->getModuleConfigurationStructure();
  m_d->includeProcessors(module, module);

  // A media initialized again (e.g. by a new analyzer, possibly with other
  // models): its former manager and pipelines are kept until initPipelines has
  // created the new ones. They are then released (otherwise their models would
  // never be freed), or kept if the new ones cannot be created: the analyzers
  // already using this media stay usable (issue #237).
  auto managerItr = m_d->m_pipelineManagers.find(med);
  if (managerItr != m_d->m_pipelineManagers.end())
  {
    if (m_d->m_previous.find(med) == m_d->m_previous.end())
    {
      auto& previous = m_d->m_previous[med];
      previous.manager = managerItr->second;
      for (const auto& [id, pipelines]: m_d->m_pipelines)
      {
        if (pipelines.find(med) != pipelines.end())
          previous.pipelines.insert(id);
      }
    }
    else
    {
      // initialized twice before initPipelines: the intermediate manager has
      // no pipeline yet
      delete managerItr->second;
    }
  }
  m_d->m_pipelineManagers[med] = manager.release();
}

void MediaProcessors::abortMediaInitialization()
{
  m_d->rollback();
}

void MediaProcessorsPrivate::rollback()
{
  for (auto& [med, previous]: m_previous)
  {
    PROCESSORSLOGINIT;
    LINFO << "MediaProcessors: keeping the previous process units of media"
          << med;
    auto& manager = m_pipelineManagers[med];
    delete manager;
    manager = previous.manager;
  }
  m_previous.clear();
}

void MediaProcessors::initPipelines(
    Common::XMLConfigurationFiles::GroupConfigurationStructure& confGroup,
    const std::deque<std::string>& pipelines )
{
#ifdef DEBUG_CD
  PROCESSORSLOGINIT;
#endif
  std::deque<std::string> pipelinesToInit ( pipelines );
  std::map<std::string, std::map<std::string, std::string> > allpipelines;
  try
  {
    allpipelines = confGroup.getMaps();
  }
  catch ( NoSuchGroup& e )
  {
    PROCESSORSLOGINIT;
    LERROR << "no group 'declaration' to configure linguistic pipelines ";
    throw InvalidConfiguration(e.what());
  }

  // if pipelines is empty, then initialize all pipelines
  if ( pipelinesToInit.empty() )
  {
    for (auto mapItr = allpipelines.cbegin();
          mapItr != allpipelines.cend(); mapItr++ )
    {
      pipelinesToInit.push_back( mapItr->first );
    }
  }

#ifdef DEBUG_CD
  LDEBUG << "MediaProcessors::initPipelines ";
  for (auto pipItr = pipelinesToInit.cbegin();
        pipItr != pipelinesToInit.cend(); pipItr++ )
  {
    LDEBUG << "\t" << *pipItr << ", ";
  }
#endif
  // init pipelines for all available medias. Those of the medias initialized
  // again are kept aside, to replace their previous ones only if all of them
  // can be created
  std::map<MediaId, std::map<std::string,
                             std::shared_ptr<MediaProcessUnitPipeline>>> renewed;
  std::vector<std::string> failures;
  auto init = [&](const std::string& id,
                  const std::map<std::string,std::string>& pipelineMapping,
                  MediaId med,
                  MediaProcessUnit::Manager* manager)
  {
    std::string reason;
    auto pipeline = m_d->initPipeline(id, pipelineMapping, med, manager, reason);
    if (m_d->m_previous.find(med) == m_d->m_previous.end())
    {
      if (pipeline != nullptr)
        m_d->m_pipelines[id][med] = pipeline;
    }
    else if (pipeline != nullptr)
    {
      renewed[med][id] = pipeline;
    }
    else if (!reason.empty())
    {
      failures.push_back("cannot create the pipeline '" + id + "' for media "
                         + MediaticData::single().getMediaId(med) + ": "
                         + reason);
    }
  };
  try
  {
    for (auto pipItr = pipelinesToInit.cbegin();
          pipItr != pipelinesToInit.cend(); pipItr++ )
    {
      //      std::cout << "initialize pipeline type  '" << *pipItr << "'" << std::endl;
      const map<string,string>& pipelineMapping=allpipelines[*pipItr];
      if ( pipelineMapping.empty() )
      {
        PROCESSORSLOGINIT;
        LERROR << "no pipeline '" << *pipItr
                << "' defined in pipeline declaration module!";
        continue;
      }
      for (auto mapItr = m_d->m_pipelineManagers.cbegin();
            mapItr != m_d->m_pipelineManagers.cend(); mapItr++ )
      {
        init(*pipItr, pipelineMapping, mapItr->first, mapItr->second);
      }
    }

    // Create again, for the medias initialized again, the pipelines they had
    // and that were not requested here (only for them: not to load them for
    // the other medias)
    std::set<std::string> initialized(pipelinesToInit.begin(),
                                      pipelinesToInit.end());
    for (const auto& [med, previous]: m_d->m_previous)
    {
      auto manager = m_d->m_pipelineManagers.at(med);
      for (const auto& id: previous.pipelines)
      {
        if (initialized.find(id) != initialized.end())
          continue;
        auto mappingItr = allpipelines.find(id);
        if (mappingItr != allpipelines.end())
          init(id, mappingItr->second, med, manager);
      }
    }
  }
  catch (...)
  {
    // the new pipelines are released before the managers of their units
    renewed.clear();
    m_d->rollback();
    throw;
  }

  if (!failures.empty())
  {
    // The analyzers already using these medias keep their pipelines
    renewed.clear();
    m_d->rollback();
    std::string message;
    for (const auto& failure: failures)
      message += (message.empty() ? "" : "; ") + failure;
    throw InvalidConfiguration(message);
  }

  // Replace the previous pipelines of the medias initialized again, then
  // release their previous process units
  for (auto& [med, previous]: m_d->m_previous)
  {
    for (auto& [id, pipelines]: m_d->m_pipelines)
      pipelines.erase(med);
    for (auto& [type, dumpers]: m_d->m_analysisDumpers)
      dumpers.erase(med);
    for (const auto& [id, pipeline]: renewed[med])
      m_d->m_pipelines[id][med] = pipeline;
    delete previous.manager;
  }
  m_d->m_previous.clear();
}

std::shared_ptr<MediaProcessUnitPipeline> MediaProcessorsPrivate::initPipeline(
    const std::string& id,
    const std::map<std::string,std::string>& pipelineMapping,
    MediaId med,
    MediaProcessUnit::Manager* manager,
    std::string& reason)
{
  const std::string& mediaStr=MediaticData::single().getMediaId ( med );
  auto entryItr = pipelineMapping.find ( mediaStr );
  if ( entryItr == pipelineMapping.end() )
  {
    PROCESSORSLOGINIT;
    LINFO << "no pipeline '" << id << "' for media " << mediaStr;
    return nullptr;
  }
#ifdef DEBUG_CD
  PROCESSORSLOGINIT;
  LDEBUG << "MediaProcessors::initPipelines instanciating"
          << entryItr->second;
#endif
  std::shared_ptr<MediaProcessUnit> pu = nullptr;
  try
  {
    pu = manager->getObject( entryItr->second );
  }
  catch (const std::exception& e)
  {
    // the reason why a unit of the pipeline could not be created (e.g. a
    // missing or invalid model): without it, the error only says that the
    // pipeline is not defined
    reason = e.what();
  }
  if (pu == nullptr)
  {
    PROCESSORSLOGINIT;
    LERROR << "no process unit '" << entryItr->second << "' for media " << mediaStr
           << (reason.empty() ? std::string() : ": " + reason);
    if (reason.empty())
      reason = "no process unit '" + entryItr->second + "'";
    return nullptr;
  }
  auto  pipeline =  std::dynamic_pointer_cast<MediaProcessUnitPipeline> ( pu );
  if ( pipeline==nullptr )
  {
    reason = "'" + entryItr->second + "' is not a pipeline";
    PROCESSORSLOGINIT;
    LERROR << "pipeline '" << id << "' for media "
            << mediaStr << " is not of type ProcessUnitPipeline!";
    return nullptr;
  }
  return pipeline;
}

void MediaProcessorsPrivate::release(MediaId med)
{
  for (auto& [id, pipelines]: m_pipelines)
    pipelines.erase(med);
  for (auto& [type, dumpers]: m_analysisDumpers)
    dumpers.erase(med);
  auto managerItr = m_pipelineManagers.find(med);
  if (managerItr != m_pipelineManagers.end())
  {
    delete managerItr->second;
    m_pipelineManagers.erase(managerItr);
  }
  auto previousItr = m_previous.find(med);
  if (previousItr != m_previous.end())
  {
    delete previousItr->second.manager;
    m_previous.erase(previousItr);
  }
}

void MediaProcessors::releaseMedia(MediaId med)
{
  PROCESSORSLOGINIT;
  LINFO << "MediaProcessors::releaseMedia" << med;
  m_d->release(med);
}


std::shared_ptr<MediaProcessUnitPipeline> MediaProcessors::getPipelineForId (
    MediaId med,
    const std::string& id ) const
{
  auto pipItr = m_d->m_pipelines.find ( id );
  if ( pipItr == m_d->m_pipelines.end() )
  {
    PROCESSORSLOGINIT;
    LERROR << "no pipeline type '" << id << "' defined in media " << med
           << " configuration file !";
    return nullptr;
  }
  auto medItr = pipItr->second.find ( med );
  if ( medItr==pipItr->second.end() )
  {
    PROCESSORSLOGINIT;
    LERROR << "no media [" << med << ":"
           << MediaticData::single().getMediaId(med).c_str()
           << "] defined for pipeline '" << id.c_str()
           << "' in the configuration file!";
    return nullptr;
  }
  return medItr->second;
}

std::shared_ptr<MediaAnalysisDumper> MediaProcessors::getAnalysisDumperForId (
    MediaId med,
    const std::string& type ) const
{
  PROCESSORSLOGINIT;
  auto dumpItr = m_d->m_analysisDumpers.find ( type );
  if ( dumpItr == m_d->m_analysisDumpers.end() )
  {
    LWARN << "no dumper type '" << type << "' defined in media " << med
          << " configuration file ";
    return nullptr;
  }
  auto medItr = dumpItr->second.find ( med );
  if ( medItr==dumpItr->second.end() )
  {
    LWARN << "no media [" << med << ":"
          << MediaticData::single().getMediaId(med) << "] defined for dumper '"
          << type << "' in the configuration file !";
      return nullptr;
  }
  return medItr->second;
}

void MediaProcessors::getAvailableMedia ( std::set<MediaId>& ids ) const
{
  ids.clear();
  for ( auto & kv : m_d->m_pipelines )
  {
    for ( auto & id2pipeline : kv.second )
    {
      ids.insert(id2pipeline.first);
    }
  }
}

void MediaProcessors::getAvailablePipelinesForMedia ( MediaId id, std::set<std::string>& pipelines ) const
{
  pipelines.clear();
  for ( auto & kv : m_d->m_pipelines )
  {
    if (kv.second.cend() != kv.second.find(id))
    {
      pipelines.insert(kv.first);
    }
  }
}

// two arguments: first is the module to modify, second is the module in which
// the 'include' group can be found : both arguments can be the same
void MediaProcessorsPrivate::includeProcessors(
    Common::XMLConfigurationFiles::ModuleConfigurationStructure& module,
    Common::XMLConfigurationFiles::ModuleConfigurationStructure& includeModule)
{
  try
  {
    auto includeList = includeModule.getListValuesAtKeyOfGroupNamed("includeList",
                                                                    "include");
    for (auto it = includeList.cbegin(); it!=includeList.cend(); it++)
    {
      string::size_type i=(*it).find("/");
      if ( i== string::npos)
      {
        //PROCESSORSLOGINIT;
        //LERROR << "Cannot include processors " << *it
        //       << ": must specify file and module name";
        continue;
      }
      QString fileName;
      std::string moduleName("");
      try
      {
        //PROCESSORSLOGINIT;
        //LDEBUG << "i="<< i;
        fileName = Common::Misc::findFileInPaths(Common::MediaticData::MediaticData::single().getConfigPath().c_str(),
                                      std::string((*it),0,i).c_str());
        //LDEBUG << "filename="<< fileName;
        moduleName = std::string((*it),i+1);
        //LDEBUG << "moduleName="<< moduleName;
        XMLConfigurationFileParser parser(fileName);
        ModuleConfigurationStructure& newMod = parser.getModuleConfiguration(moduleName);
        module.addModule(newMod);
        //LDEBUG << "added module";
        //ostringstream oss;
        //for (auto it = module.cbegin(); it != module.cend(); it++)
        //{
        //    oss << (*it).first << ";";
        //}
        //LDEBUG << "module contain following groups: " << oss.str();
        // recursive inclusions

        // 'include' group is not inserted in module by addModule function because a group
        // with same name was already there : use the one in newMod
        includeProcessors(module,newMod);
      }
      catch (NoSuchModule& )
      {
          //PROCESSORSLOGINIT;
          //LERROR << "Cannot find module " << moduleName
          //       << " in file " << fileName;
      }
      catch (std::exception& )
      {
          //PROCESSORSLOGINIT;
          //LERROR << "Error trying to find module " << moduleName
          //       << " in file " << fileName << ":" << e.what();
      }
    }
  }
  catch (NoSuchList& ) { } // do nothing: optional
  catch (NoSuchGroup& ) { } // do nothing: optional
}


} // Lima
