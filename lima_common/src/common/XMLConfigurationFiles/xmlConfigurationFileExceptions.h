// Copyright 2002-2021 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

/**
 * @file       xmlConfigurationFileExceptions.h
 * @brief      launch exception related to the configuration file parsing
 * @date       begin Mon Oct, 13 2003 (lun oct 21 2002)
 * @author     Gael de Chalendar <Gael.de-Chalendar@cea.fr>

 *             copyright (C) 2002-2003 by CEA

 */

#ifndef XMLCONFIGURATIONFILEEXCEPTIONS_H
#define XMLCONFIGURATIONFILEEXCEPTIONS_H

#include "common/LimaCommon.h"
#include <string>
#include <vector>
#include <iostream>

namespace Lima {
  namespace Common {
    namespace XMLConfigurationFiles
    {

      //! @brief exception related to the configuration file parsing
      //!
      //! It carries the configuration files where the missing element was
      //! searched (#58): a group comes from a single file, but a module can be
      //! made of groups coming from several files (the file defining it, then
      //! the files it includes, in inclusion order). These file names are
      //! appended to the message returned by what().
      class LIMA_XMLCONFIGURATIONFILES_EXPORT XMLConfigurationFileException : public LimaException
      {
      public:
        //! @brief constructor with the error message and, if known, the
        //! configuration files concerned
        explicit XMLConfigurationFileException (
            const std::string &mess = "",
            const std::vector<std::string>& files = {} ) :
          LimaException ( withFiles(mess, files) ), m_files ( files ) {}

        XMLConfigurationFileException& operator=(const XMLConfigurationFileException&) = delete;
        XMLConfigurationFileException(const XMLConfigurationFileException&) = default;

        //! @brief the configuration files where the element was searched, in
        //! the order they were read; empty if unknown
        const std::vector<std::string>& files() const { return m_files; }

      private:
        static std::string withFiles(const std::string& mess,
                                     const std::vector<std::string>& files)
        {
          if (files.empty())
            return mess;
          auto result = mess + (files.size() == 1 ? " (file: " : " (files: ");
          for (std::size_t i = 0; i < files.size(); i++)
          {
            if (i > 0)
              result += ", ";
            result += files[i];
          }
          return result + ")";
        }

        std::vector<std::string> m_files;
      };

      //! @brief return a message when a 'module' is not found
      class LIMA_XMLCONFIGURATIONFILES_EXPORT NoSuchModule : public XMLConfigurationFileException
      {
      public:
        //! @param name the <i>module</i> that was not found
        //! @param files the configuration files where it was searched
        explicit NoSuchModule ( const std::string &name,
                                const std::vector<std::string>& files = {} ) :
          XMLConfigurationFileException ( "No such module " + name, files ), moduleName ( name ) {}
        NoSuchModule& operator=(const NoSuchModule&) = delete;
        NoSuchModule(const NoSuchModule&) = default;
        virtual ~NoSuchModule() = default;
      private:
        //! @brief the name of the <i>module</i> that was not found
        const std::string moduleName;
      };

      //! @brief return a message when a 'group' was not found
      class LIMA_XMLCONFIGURATIONFILES_EXPORT NoSuchGroup : public XMLConfigurationFileException
      {
      public:
        //! @param name the <i>group</i> that was not found
        //! @param files the configuration files where it was searched
        explicit NoSuchGroup ( const std::string &name,
                               const std::vector<std::string>& files = {} ) :
          XMLConfigurationFileException ( "No such group " + name, files ), groupName ( name ) {}
        virtual ~NoSuchGroup() = default;
        NoSuchGroup(const NoSuchGroup&) = default;
        NoSuchGroup& operator=(const NoSuchGroup&) = delete;
      private:
        //! @brief the name of the <i>group</i> that was not found
        const std::string groupName;
      };

      //! @brief return a message when an 'attribute' was not found
      class LIMA_XMLCONFIGURATIONFILES_EXPORT NoSuchAttribute : public XMLConfigurationFileException
      {
      public:
        //! @param name the <i>attribute</i> that was not found
        //! @param files the configuration files where it was searched
        explicit NoSuchAttribute ( const std::string &name,
                                   const std::vector<std::string>& files = {} ) :
          XMLConfigurationFileException ( "No such attribute " + name, files ), attName ( name ) {}
        NoSuchAttribute(const NoSuchAttribute&) = default;
        NoSuchAttribute& operator=(const NoSuchAttribute&) = delete;
        virtual ~NoSuchAttribute() = default;
      private:
        //! @brief the name of the <i>attribute</i> that was not found
        const std::string attName;
      };

      //! @brief return a message when a 'param' was not found
      class LIMA_XMLCONFIGURATIONFILES_EXPORT NoSuchParam : public XMLConfigurationFileException
      {
      public:
        //! @param name the <i>param</i> that was not found
        //! @param files the configuration files where it was searched
        explicit NoSuchParam ( const std::string &name,
                               const std::vector<std::string>& files = {} ) :
          XMLConfigurationFileException ( "No such param '" + name + "'", files ), paramName ( name ) {}
        NoSuchParam(const NoSuchParam&) = default;
        NoSuchParam& operator=(const NoSuchParam&) = delete;
        virtual ~NoSuchParam() = default;
      private:
        //! @brief the name of the <i>param</i> that was not found
        const std::string paramName;
      };

      //! @brief return a message when a 'list' was not found
      class LIMA_XMLCONFIGURATIONFILES_EXPORT NoSuchList : public XMLConfigurationFileException
      {
      public:
        //! @param name the <i>list</i> that was not found
        //! @param files the configuration files where it was searched
        explicit NoSuchList ( const std::string &name,
                              const std::vector<std::string>& files = {} ) :
          XMLConfigurationFileException ( "No such list " + name, files ), listName ( name ) {}
        NoSuchList(const NoSuchList&) = default;
        NoSuchList& operator=(const NoSuchList&) = delete;
        virtual ~NoSuchList() = default;
      private:
        //! @brief the name of the <i>list</i> that was not found
        const std::string listName;
      };

      //! @brief return a message when a 'map' was not found
      class LIMA_XMLCONFIGURATIONFILES_EXPORT NoSuchMap : public XMLConfigurationFileException
      {
      public:
        //! @param name the <i>map</i> that was not found
        //! @param files the configuration files where it was searched
        explicit NoSuchMap ( const std::string &name,
                             const std::vector<std::string>& files = {} ) :
          XMLConfigurationFileException ( "No such map " + name, files ), mapName ( name ) {}
        NoSuchMap(const NoSuchMap&) = default;
        NoSuchMap& operator=(const NoSuchMap&) = delete;
        virtual ~NoSuchMap() = default;
      private:
        //! @brief the name of the <i>map</i> that was not found
        const std::string mapName;
      };


    } // closing namespace XMLConfigurationFiles
  } // closing namespace Common
} // closing namespace Lima

#endif
