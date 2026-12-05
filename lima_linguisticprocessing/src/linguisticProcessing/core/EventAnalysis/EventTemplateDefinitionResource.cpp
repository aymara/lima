// Copyright (C) 2011 by CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "EventTemplateDefinitionResource.h"
#include "common/AbstractFactoryPattern/SimpleFactory.h"
#include "common/MediaticData/mediaticData.h"
#include <boost/tokenizer.hpp>
#include <stdexcept>

using namespace Lima::Common::XMLConfigurationFiles;
using namespace std;

namespace Lima {
namespace LinguisticProcessing {
namespace EventAnalysis {

//----------------------------------------------------------------------
SimpleFactory<AbstractResource,EventTemplateDefinitionResource>
EventTemplateDefinitionResourceFactory(EVENTTEMPLATEDEFINITIONRESOURCE_CLASSID);


//----------------------------------------------------------------------
EventTemplateDefinitionResource::EventTemplateDefinitionResource():
AbstractResource(),
m_language(0),
m_structure(),
m_elementMapping()
{
}

EventTemplateDefinitionResource::~EventTemplateDefinitionResource() {
}

const std::string& EventTemplateDefinitionResource::getMention () const
{
  return m_structure.getMention();
}

const std::string& EventTemplateDefinitionResource::getName () const
{
  return m_structure.getName();
}

const std::map<std::string,Common::MediaticData::EntityType>& EventTemplateDefinitionResource::getStructure () const
{
  return m_structure.getStructure();
}

unsigned int EventTemplateDefinitionResource::getCardinality(const std::string& role) const
{
  auto it=m_cardinalities.find(role);
  if (it!=m_cardinalities.end()) {
    return (*it).second;
  }
  // default cardinality for unknown role
  return(1);
}

//----------------------------------------------------------------------
void EventTemplateDefinitionResource::init(GroupConfigurationStructure& unitConfiguration,
     Manager* manager)

{
  EVENTANALYSISLOGINIT;

  m_language=manager->getInitializationParameters().language;
  LDEBUG << "EventTemplateDefinitionResource::init() for language " << (int)m_language;
  // get name
  try
  {
    string name = unitConfiguration.getParamsValueAtKey("templateName");
    m_structure.setName(name);
    LDEBUG << "Template name ="<< name;

  }
  catch (NoSuchParam& ) {
    LERROR << "No param 'templateName' in EventTemplateDefinitionResource for language " << (int)m_language;
    throw InvalidConfiguration();
  }

  try{
    string nameMention = unitConfiguration.getParamsValueAtKey("templateMention");
    LDEBUG << "Template mention ="<< nameMention;
    m_structure.setMention(nameMention);
  }

  catch (NoSuchParam& ) {
    LERROR << "No param 'templateMention' in EventTemplateDefinitionResource for language " << (int)m_language;
    //throw InvalidConfiguration();
  }

  // get template elements: role and entity types
  try
  {
    map<string,string> elts  = unitConfiguration.getMapAtKey("templateElements");
    LDEBUG << "templateElements .size " << elts.size();
    for(auto it=elts.begin(),it_end=elts.end();it!=it_end;it++) {
      LDEBUG << "templateElement =" << (*it).first;
      m_structure.addTemplateElement((*it).first,(*it).second);
    }
  }
  catch (NoSuchMap& ) {
    LERROR << "No map 'templateElements' in EventTemplateDefinition for language " << (int)m_language;
    throw InvalidConfiguration();
  }

  try
  {
    map<string,string> elts  = unitConfiguration.getMapAtKey("cardinalities");
    LDEBUG << "cardinalities .size " << elts.size();
    for(auto it=elts.begin(),it_end = elts.end();it!=it_end;it++) {
      LDEBUG << "templateElement =" << (*it).first;
      if (m_structure.getStructure().find((*it).first)
          == m_structure.getStructure().end()) {
        LERROR << "In event" << m_structure.getName() << ", cardinality of"
               << (*it).first << "which is not a template element";
      }
      try {
        auto cardinality = std::stoi((*it).second);
        if (cardinality < 1) {
          throw std::out_of_range((*it).second);
        }
        m_cardinalities[(*it).first]=cardinality;
      }
      catch (const std::logic_error& ) {
        LERROR << "In event" << m_structure.getName() << ", invalid cardinality"
               << (*it).second << "for element" << (*it).first;
        throw InvalidConfiguration();
      }
    }
  }
  catch (NoSuchMap& ) {
    // ignored
  }
  // default cardinalities for all elements is 1
  for (auto it: m_structure.getStructure()) {
    if (m_cardinalities.find(it.first)==m_cardinalities.end()) {
      m_cardinalities[it.first]=1;
    }
  }


  // get element mapping, for template merging
  LDEBUG << "get elementMapping for template merging";
  try
  {
    map<string,string> mapping  = unitConfiguration.getMapAtKey("elementMapping");
    LDEBUG << "elementMapping .size" << mapping.size();
    for(auto it=mapping.cbegin(),it_end=mapping.cend();it!=it_end;it++) {
      const std::string& elements=(*it).second;
      // comma-separated list of elements
      boost::char_separator<char> sep(",; ");
      boost::tokenizer<boost::char_separator<char> > tok(elements,sep);
      for(auto e=tok.begin(),e_end=tok.end(); e!=e_end;e++) {
        LDEBUG << "EventTemplateDefinitionResource: add mapping "
                << (*it).first << ":" << *e;
        m_elementMapping[(*it).first].insert(*e);
      }
    }
  }
  catch (NoSuchMap& ) {
    LDEBUG << "No param 'elementMapping' in EventTemplateDefinition for language "
            << (int)m_language;
  }

  LDEBUG << "EventTemplateDefinitionResource::init() Done";
}

int EventTemplateDefinitionResource::
existsMapping(const std::string& eltName1, const std::string& eltName2) const
{
  int res=0;
  map<string,set<string> >::const_iterator it=m_elementMapping.find(eltName1);
  if (it!=m_elementMapping.end()) {
    if ( (*it).second.find(eltName2) != (*it).second.end() ) {
      res=1;
    }
  }
  else {
    // try other way
    map<string,set<string> >::const_iterator it=m_elementMapping.find(eltName2);
    if (it!=m_elementMapping.end()) {
      if ( (*it).second.find(eltName1) != (*it).second.end() ) {
        res=-1;
      }
    }
  }
  //EVENTANALYSISLOGINIT;
  //LDEBUG << "EventTemplateDefinitionResource::existsMapping : compare " << eltName1 << " and " << eltName2 << "->" << res;
  return res;
}



} // end namespace
} // end namespace
} // end namespace
