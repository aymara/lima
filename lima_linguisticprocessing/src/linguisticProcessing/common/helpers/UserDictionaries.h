// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef LIMA_LINGUISTICPROCESSING_HELPERS_USERDICTIONARIES_H
#define LIMA_LINGUISTICPROCESSING_HELPERS_USERDICTIONARIES_H

#include "common/XMLConfigurationFiles/groupConfigurationStructure.h"
#include "common/XMLConfigurationFiles/xmlConfigurationFileExceptions.h"
#include "common/tools/FileUtils.h"

#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include <string>

namespace Lima
{
namespace LinguisticProcessing
{

/**
 * The user dictionaries of a deeplima unit (issue #274), in the order they
 * must be loaded, a later file replacing the entries of an earlier one:
 *  1. the files *.<extension> of the directory <subdir> of every resources
 *     directory, by name; the first resources directories (the user's data
 *     home first) are loaded last, so that they win, as they hide the
 *     following ones for the other resources;
 *  2. the files of the list @p listName of the unit configuration, in order:
 *     an absolute path, or a path relative to a resources directory.
 * A configured file that is not found is reported in @p missing.
 */
inline QStringList userDictionaryFiles(
    const QString& resourcesPath,
    const QString& subdir,
    const QString& extension,
    Common::XMLConfigurationFiles::GroupConfigurationStructure& unitConfiguration,
    const std::string& listName,
    QStringList& missing)
{
  QStringList result;
  auto dirs = resourcesPath.split(QLatin1Char(LIMA_PATH_SEPARATOR), Qt::SkipEmptyParts);
  for (auto it = dirs.crbegin(); it != dirs.crend(); ++it)
  {
    QDir dir(*it + "/" + subdir);
    if (!dir.exists())
    {
      continue;
    }
    for (const auto& name: dir.entryList(QStringList() << ("*." + extension),
                                         QDir::Files | QDir::Readable, QDir::Name))
    {
      result << dir.absoluteFilePath(name);
    }
  }
  try
  {
    for (const auto& item: unitConfiguration.getListsValueAtKey(listName))
    {
      auto file = QString::fromStdString(item);
      if (QFileInfo(file).isAbsolute())
      {
        if (QFileInfo::exists(file)) result << file;
        else missing << file;
      }
      else
      {
        auto found = Common::Misc::findFileInPaths(resourcesPath, file);
        if (found.isEmpty()) missing << file;
        else result << found;
      }
    }
  }
  catch (Common::XMLConfigurationFiles::NoSuchList&)
  {
    // optional
  }
  result.removeDuplicates();
  return result;
}

} // namespace LinguisticProcessing
} // namespace Lima

#endif
