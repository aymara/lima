// Copyright 2002-2020 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/**
  * @file       groupConfigurationStructure.cpp
  * @brief      originally detectGroupConfigurationStructure.cpp in detectlibraries
  * @date       begin Mon Oct, 13 2003 (ven oct 18 2002)
  * @author     Gael de Chalendar <Gael.de-Chalendar@cea.fr>

  *             copyright (C) 2002-2003 by CEA
  */

#include "common/LimaCommon.h"

#include "xmlConfigurationFileExceptions.h"
#include "groupConfigurationStructure.h"

#include <iostream>
#include <vector>
#include <stdlib.h>

#include <QJsonArray>
#include <QJsonObject>

using namespace std;

namespace Lima
{
namespace Common
{
namespace XMLConfigurationFiles
{

/**The objects of this class hold the configuration of one  module
in the form of a list of group names associated to lists of key/value pairs
*@author Gael de Chalendar
*/
typedef std::map< std::string, std::string > MSS;
std::ostream& operator<<(std::ostream& os, const MSS& mss);

typedef std::map< std::string, std::deque<std::string > > MSDS;
std::ostream& operator<<(std::ostream& os, const MSDS& mss);

typedef std::map< std::string, std::map<std::string,std::string > > MSMSS;
std::ostream& operator<<(std::ostream& os, const MSMSS& msmss);

class GroupConfigurationStructurePrivate
{
  friend class GroupConfigurationStructure;
  friend std::ostream& operator<<(std::ostream& os,
                                  const GroupConfigurationStructure& dgcs);

  GroupConfigurationStructurePrivate() {}
  GroupConfigurationStructurePrivate(const QJsonObject& group);
  GroupConfigurationStructurePrivate(const std::string& name,
                                     const std::string& moduleName = "",
                                     const std::string& fileName = "");
  GroupConfigurationStructurePrivate(
    const GroupConfigurationStructurePrivate& group);
  GroupConfigurationStructurePrivate& operator=(
    const GroupConfigurationStructurePrivate& group);
  ~GroupConfigurationStructurePrivate();

  /** The group name, qualified by its module name when it is known */
  std::string qualifiedName() const;
  /** The file this group comes from, as an exception file list */
  std::vector<std::string> files() const;

  MSS m_params;
  MSDS m_lists;
  MSS m_attributes;
  MSMSS m_maps;
  std::string m_groupName;
  /** The module this group was defined in (#58) */
  std::string m_moduleName;
  /** The configuration file this group was read from (#58) */
  std::string m_fileName;
  friend class XMLConfigurationFileHandler;
};
/**
  {
    "name": "myname",
    "param1": "value",
    "map_1": {"k1": "v1", "k2": "v2" },
    "list_1": ["i1", "i2", "i3"],
  }
*/
GroupConfigurationStructurePrivate::GroupConfigurationStructurePrivate(
      const QJsonObject& group) :
    m_params(),
    m_lists(),
    m_attributes(),
    m_maps(),
    m_groupName(),
    m_moduleName(),
    m_fileName()
{
  m_groupName = group["name"].toString().toStdString();

  for(const QString& key: group.keys())
  {
    if (key == "name")
      continue;

    auto val = group[key];
    // Param
    if (val.isString())
    {
      m_params[key.toStdString()] = val.toString().toStdString();
    }
    // List
    else if (val.isArray())
    {
      m_lists[key.toStdString()] = {};
      auto list = val.toArray();
      for (const auto& item: list)
      {
        m_lists[key.toStdString()].push_back(item.toString().toStdString());
      }
    }
    // Map
    else if (val.isObject())
    {
      m_maps[key.toStdString()] = {};
      auto map = val.toObject();
      for(const QString& mapKey: map.keys())
      {
        m_maps[key.toStdString()][mapKey.toStdString()] =
          map[mapKey].toString().toStdString();
      }
    }
  }
}

GroupConfigurationStructurePrivate::GroupConfigurationStructurePrivate(
  const std::string& name,
  const std::string& moduleName,
  const std::string& fileName) :
    m_params(),
    m_lists(),
    m_attributes(),
    m_maps(),
    m_groupName(name),
    m_moduleName(moduleName),
    m_fileName(fileName)
{}

GroupConfigurationStructurePrivate::GroupConfigurationStructurePrivate(
  const GroupConfigurationStructurePrivate& group) :
    m_params(group.m_params),
    m_lists(group.m_lists),
    m_attributes(group.m_attributes),
    m_maps(group.m_maps),
    m_groupName(group.m_groupName),
    m_moduleName(group.m_moduleName),
    m_fileName(group.m_fileName)
{}

GroupConfigurationStructurePrivate& GroupConfigurationStructurePrivate::operator=(
  const GroupConfigurationStructurePrivate& group)
{
    m_params=group.m_params;
    m_lists=group.m_lists;
    m_attributes=group.m_attributes;
    m_maps=group.m_maps;
    m_groupName=group.m_groupName;
    m_moduleName=group.m_moduleName;
    m_fileName=group.m_fileName;
    return *this;
}

GroupConfigurationStructurePrivate::~GroupConfigurationStructurePrivate()
{
}

std::string GroupConfigurationStructurePrivate::qualifiedName() const
{
  if (m_moduleName.empty())
    return m_groupName;
  return m_moduleName + "[" + m_groupName + "]";
}

std::vector<std::string> GroupConfigurationStructurePrivate::files() const
{
  if (m_fileName.empty())
    return {};
  return {m_fileName};
}


GroupConfigurationStructure::GroupConfigurationStructure() :
    m_d(new GroupConfigurationStructurePrivate())
{

}

GroupConfigurationStructure::GroupConfigurationStructure(const QJsonObject& group) :
  m_d(new GroupConfigurationStructurePrivate(group))
{

}

GroupConfigurationStructure::GroupConfigurationStructure(const std::string& name) :
  m_d(new GroupConfigurationStructurePrivate(name))
{}

GroupConfigurationStructure::GroupConfigurationStructure(
    const std::string& name,
    const std::string& moduleName,
    const std::string& fileName) :
  m_d(new GroupConfigurationStructurePrivate(name, moduleName, fileName))
{}

GroupConfigurationStructure::GroupConfigurationStructure(
    const GroupConfigurationStructure& group) :
  m_d(new GroupConfigurationStructurePrivate(*group.m_d))
{}

GroupConfigurationStructure& GroupConfigurationStructure::operator=(
    const GroupConfigurationStructure& group)
{
  *m_d = *group.m_d;
  return *this;
}

GroupConfigurationStructure::~GroupConfigurationStructure()
{
  delete m_d;
}

std::string& GroupConfigurationStructure::getName()
{
  return m_d->m_groupName;
}

const std::string& GroupConfigurationStructure::getModuleName() const
{
  return m_d->m_moduleName;
}

const std::string& GroupConfigurationStructure::getFileName() const
{
  return m_d->m_fileName;
}


std::string& GroupConfigurationStructure::getAttribute(
    const std::string& key)
{
  MSS::iterator it=m_d->m_attributes.find(key);
  if (it == m_d->m_attributes.end())
    throw NoSuchAttribute(m_d->qualifiedName()+"["+key+"]", m_d->files());
  return (it->second);
}

string& GroupConfigurationStructure::getParamsValueAtKey(const string& key)
{
  MSS::iterator it = m_d->m_params.find(key);
  if (it == m_d->m_params.end())
    throw NoSuchParam(m_d->qualifiedName()+"["+key+"]", m_d->files());
  //    cerr << "Found param value " << ((*it).second) << endl;
  return ((*it).second);
}

bool GroupConfigurationStructure::getParamsValueAtKey(const string& key,
                                                      string& value)
{
  MSS::iterator it = m_d->m_params.find(key);
  if (it == m_d->m_params.end())
  {
    return false;
  }
  value = it->second;
  return true;
}

// QString GroupConfigurationStructure::getNameQ()
// {
//   return QString::fromStdString(m_d->m_groupName);
// }
//
//
// QString GroupConfigurationStructure::getAttribute(const QString& key)
// {
//   return QString::fromStdString(getAttribute(key.toStdString()));
// }
//
// QString GroupConfigurationStructure::getParamsValueAtKey(const QString& key)
// {
//   return QString::fromStdString(getParamsValueAtKey(key.toStdString()));
// }
//
// bool GroupConfigurationStructure::getParamsValueAtKey(const QString& key, QString& value)
// {
//   std::string svalue;
//   if (!getParamsValueAtKey(key.toStdString(), svalue))
//   {
//     return false;
//   }
//   value = QString::fromStdString(svalue);
//   return true;
// }

bool GroupConfigurationStructure::getBooleanParameter(const std::string& key)
{
  string& str=getParamsValueAtKey(key);
  if (str=="yes" || str=="true" || str=="1") {
    return true;
  }
  return false;
}

uint32_t GroupConfigurationStructure::getIntParameter(const std::string& key)
{
  return atoi(getParamsValueAtKey(key).c_str());
}

double GroupConfigurationStructure::getDoubleParameter(const std::string& key)
{
  return QString::fromUtf8(getParamsValueAtKey(key).c_str()).toDouble();
}

std::string GroupConfigurationStructure::getStringParameter(
  const std::string& key)
{
  return getParamsValueAtKey(key);
}

// bool GroupConfigurationStructure::getBooleanParameter(const QString& key)
// {
//   auto& str = getParamsValueAtKey(key);
//   if (str=="yes" || str=="true" || str=="1")
//   {
//     return true;
//   }
//   return false;
// }
//
// uint32_t GroupConfigurationStructure::getIntParameter(const QString& key)
// {
//   return getParamsValueAtKey(key).toUInt();
// }
//
// double GroupConfigurationStructure::getDoubleParameter(const QString& key)
// {
//   return getParamsValueAtKey(key).toDouble();
// }
//
// QString GroupConfigurationStructure::getStringParameter(const QString& key)
// {
//   return getParamsValueAtKey(key);
// }

std::deque<std::string>& GroupConfigurationStructure::getListsValueAtKey(
  const std::string& key)
{
  auto it = m_d->m_lists.find(key);
  if (it == m_d->m_lists.end())
    throw NoSuchList(m_d->qualifiedName()+"["+key+"]", m_d->files());
  return (*it).second;
}

std::map<std::string, std::string>& GroupConfigurationStructure::getMapAtKey(
  const std::string& key)
{
  MSMSS::iterator it = m_d->m_maps.find(key);
  if (it == m_d->m_maps.end())
  {
    XMLCFGLOGINIT;
    LWARN << "GroupConfigurationStructure::getMapAtKey No such map"
          << m_d->qualifiedName()+"["+key+"]" << "in" << m_d->m_fileName;
    throw NoSuchMap(m_d->qualifiedName()+"["+key+"]", m_d->files());
  }
  return it->second;
}

// std::deque<std::string>& GroupConfigurationStructure::getListsValueAtKey(const QString& key)
// {
//   return getListsValueAtKey(key.toStdString());
// }
//
// std::map<std::string, std::string>& GroupConfigurationStructure::getMapAtKey(const QString& key)
// {
//   return getMapAtKey(key.toStdString());
// }

const map<string,string>& GroupConfigurationStructure::getParams()
{ return m_d->m_params;}

const std::map<std::string,std::map<std::string,std::string> >&
GroupConfigurationStructure::getMaps()
{ return m_d->m_maps; }

const std::map<std::string,std::deque<std::string> >&
GroupConfigurationStructure::getLists()
{ return m_d->m_lists; }

void GroupConfigurationStructure::addAttribute(const std::string& key,
                                               const std::string& value)
{
  m_d->m_attributes[key]=value;
}

void GroupConfigurationStructure::addParamValuePair(const string& key,
                                                    const string& value)
{
  m_d->m_params.insert(make_pair(key,value));
}

void GroupConfigurationStructure::addListNamed(const string& listName)
{
  m_d->m_lists.insert(make_pair(listName,deque<string>()));
}

void GroupConfigurationStructure::addItemInListNamed(const string& item,
                                                     const string& listName)
{
  MSDS::iterator it = m_d->m_lists.find(listName);
  if (it == m_d->m_lists.end())
    throw NoSuchList(m_d->qualifiedName()+"["+listName+"]", m_d->files());
  /*
  deque<string> list((*it).second);
  list.push_back(item);
  m_lists.erase(listName);
  m_lists.insert(make_pair(listName, list));
  */
  (*it).second.push_back(item);
}

void GroupConfigurationStructure::addMap(const std::string& mapName)
{
  m_d->m_maps.insert(make_pair(mapName,MSS()));
}

void GroupConfigurationStructure::addEntryInMap(
  const std::string& mapName,const std::string& key,const std::string& value)
{
  MSMSS::iterator it=m_d->m_maps.find(mapName);
  if (it == m_d->m_maps.end())
    throw NoSuchMap(m_d->qualifiedName()+"["+mapName+"]", m_d->files());
  auto entry = it->second.find(key);
  if (entry != it->second.end())
  {
    // the last entry wins, but the previous value is lost: say it (#72)
    XMLCFGLOGINIT;
    LERROR << "GroupConfigurationStructure::addEntryInMap: key" << key
           << "defined twice in map" << mapName << "of group" << m_d->qualifiedName()
           << "in" << m_d->m_fileName
           << ": value" << entry->second << "replaced by" << value;
    entry->second = value;
    return;
  }
  it->second.emplace(key, value);
}

// void GroupConfigurationStructure::addAttribute(const QString& key,const QString& value)
// {
//   addAttribute(key.toStdString(), value.toStdString());
// }
//
// void GroupConfigurationStructure::addParamValuePair(const QString& key, const QString& value)
// {
//   addParamValuePair(key.toStdString(), value.toStdString());
// }
//
// void GroupConfigurationStructure::addListNamed(const QString& listName)
// {
//   addListNamed(listName.toStdString());
// }
//
// void GroupConfigurationStructure::addItemInListNamed(const QString& item, const QString& listName)
// {
//   addItemInListNamed(item.toStdString(), listName.toStdString());
// }
//
// void GroupConfigurationStructure::addMap(const QString& mapName)
// {
//   addMap(mapName.toStdString());;
// }
//
// void GroupConfigurationStructure::addEntryInMap(const QString& mapName,const QString& key,const QString& value)
// {
//   addEntryInMap(mapName.toStdString(), key.toStdString(), value.toStdString());
// }

std::ostream& operator<<(std::ostream& os,
                         const GroupConfigurationStructure& dgcs)
{
  return os << "Group :        " << dgcs.m_d->m_groupName << endl
            << "File :         " << dgcs.m_d->m_fileName << endl
            << "Attributes :   " << dgcs.m_d->m_attributes << endl
            << "Params :       " << dgcs.m_d->m_params << endl
            << "Lists :        " << dgcs.m_d->m_lists << endl
            << "Maps :         " << dgcs.m_d->m_maps << endl;
}

std::ostream& operator<<(std::ostream& os, const MSS& mss)
{
  for (auto it = mss.begin(); it != mss.end(); it++)
  {
    os << (*it).first << " : " << (*it).second << endl;
  }
  return os;
}

std::ostream& operator<<(std::ostream& os, const MSDS& msds)
{
  for (MSDS::const_iterator it = msds.begin(); it != msds.end(); it++)
  {
    os << (*it).first << " : [" ;
    const deque<string>& ds = (*it).second;
    for (auto dit = ds.begin(); dit != ds.end(); dit++)
    {
      os << (*dit) << ", ";
    }
    os << "]" << endl;
  }
  return os;
}

std::ostream& operator<<(std::ostream& os, const MSMSS& msmss)
{
  for (MSMSS::const_iterator it=msmss.begin();it!=msmss.end();it++)
  {
    os << it->first << " { ";
    const MSS& mss=it->second;
    for (auto it2=mss.begin();it2!=mss.end();it2++)
    {
      os << "[" << it2->first << "->" << it2->second << "]";
    }
    os << "}" << endl;
  }
  return os;
}

} // closing namespace XMLConfigurationFiles
} // closing namespace Common
} // closing namespace Lima
