// Copyright 2015 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "LimaFileSystemWatcher.h"
#include "LimaFileSystemWatcher_p.h"
#include "common/LimaCommon.h"

#include <QStringList>
#include <QFileInfo>
#include <QDir>
#include <QTimer>

#include <iostream>

namespace Lima
{

LimaFileSystemWatcherPrivate::LimaFileSystemWatcherPrivate ( LimaFileSystemWatcher* q, QObject* parent  ) : QObject(parent), q_ptr ( q ), m_pathToDeletedFileMapMutex()
{
//   MISCLOGINIT;
  if (!connect(&m_watcher,  SIGNAL(directoryChanged(QString)),this, SLOT(slotDirectoryChanged(QString)) ))
  {
    std::cerr << "LimaFileSystemWatcherPrivate::LimaFileSystemWatcherPrivate failed to connect directoryChanged signal"  << std::endl;
  }
  if (!connect(&m_watcher,  SIGNAL(fileChanged(QString)),this, SLOT(slotFileChanged(QString)) ))
  {
    std::cerr << "LimaFileSystemWatcherPrivate::LimaFileSystemWatcherPrivate failed to connect fileChanged signal" << std::endl;
  }
}

LimaFileSystemWatcherPrivate::~LimaFileSystemWatcherPrivate()
{
}


// The checks below are deferred with timers instead of waiting in a local
// event loop (QCoreApplication::processEvents): such a loop re-entered these
// slots when another change happened in the meantime (e.g. any file created in
// the watched directory, typically /tmp), and the re-entered slot then blocked
// forever on the mutex held by the interrupted one.
namespace
{
// Time left to the creator of a file to finish its work on it before reporting
// it
constexpr int CHANGED_FILE_DELAY_MS = 500;
constexpr int RECREATED_FILE_DELAY_MS = 1000;
}

void  LimaFileSystemWatcherPrivate::slotDirectoryChanged ( const QString & path )
{
  std::cerr  << "LimaFileSystemWatcherPrivate::slotDirectoryChanged " << path.toUtf8().constData() << std::endl;
  QMutexLocker locker(&m_pathToDeletedFileMapMutex);
  // for each of the deleted files of the dir 'path', check later if it exists
  // again
  const auto files = m_pathToDeletedFileMap.values(path);
  for(const auto& file : files)
  {
    if (QFileInfo::exists(file) && !m_pendingRecreatedFiles.contains(file))
    {
      m_pendingRecreatedFiles.insert(file);
      QTimer::singleShot(RECREATED_FILE_DELAY_MS, this,
                         [this, path, file]() { checkRecreatedFile(path, file); });
    }
  }
}

void LimaFileSystemWatcherPrivate::checkRecreatedFile ( const QString & dir,
                                                        const QString & file )
{
  {
    QMutexLocker locker(&m_pathToDeletedFileMapMutex);
    m_pendingRecreatedFiles.remove(file);
    // Already handled or deleted again in the meantime: a later directory
    // change will tell
    if (!m_pathToDeletedFileMap.contains(dir, file) || !QFileInfo::exists(file))
    {
      return;
    }
    // file has been recreated: remove it from the list of deleted files, watch
    // it again and signal the change
    m_pathToDeletedFileMap.remove(dir, file);
    // if there is no more deleted file in dir, stop to watch it
    if (!m_pathToDeletedFileMap.contains(dir))
    {
      m_watcher.removePath(dir);
    }
    std::cerr  << "LimaFileSystemWatcherPrivate::checkRecreatedFile watching again " << file.toUtf8().constData() << std::endl ;
    m_watcher.addPath(file);
  }
  Q_EMIT fileChanged(file);
}

void  LimaFileSystemWatcherPrivate::slotFileChanged ( const QString & path )
{
  std::cerr  << "LimaFileSystemWatcherPrivate::slotFileChanged " << path.toUtf8().constData() << std::endl;
  QMutexLocker locker(&m_pathToDeletedFileMapMutex);
  if (!m_pendingChangedFiles.contains(path))
  {
    m_pendingChangedFiles.insert(path);
    QTimer::singleShot(CHANGED_FILE_DELAY_MS, this,
                       [this, path]() { checkChangedFile(path); });
  }
}

void LimaFileSystemWatcherPrivate::checkChangedFile ( const QString & path )
{
  {
    QMutexLocker locker(&m_pathToDeletedFileMapMutex);
    m_pendingChangedFiles.remove(path);
    // File just disapeared
    if (!QFileInfo::exists(path))
    {
      std::cerr  << "LimaFileSystemWatcherPrivate::checkChangedFile removed " << path.toUtf8().constData() << std::endl;
      // explicitely remove the  file from the watcher, otherwise, even if  it is no longer
      // monitored, it cannot be added again
      m_watcher.removePath(path);
      // get file dir
      QString dir = QFileInfo(path).absoluteDir().absolutePath();
      // add the link dir -file to the list of  deleted files
      if (!m_pathToDeletedFileMap.contains(dir, path))
      {
        m_pathToDeletedFileMap.insert(dir, path);
      }
      // add the dir to the watcher
      m_watcher.addPath(dir);
    }
    else if (!m_watcher.files().contains(path))
    {
      // The file has been replaced (removed then created again) before this
      // check: the watch on the removed file is lost, watch the new one
      m_watcher.addPath(path);
    }
  }
  // In all cases, transmit the signal
  std::cerr  << "LimaFileSystemWatcherPrivate::checkChangedFile emiting fileChanged from private " << path.toUtf8().constData() << std::endl;
  Q_EMIT fileChanged(path);
}

LimaFileSystemWatcher::LimaFileSystemWatcher( QObject* parent )
    : QObject(parent), m_d ( new LimaFileSystemWatcherPrivate ( this ) )
{
  if   (!connect(m_d, SIGNAL(fileChanged(QString)),this,SIGNAL(fileChanged(QString))))
  {
      std::cerr << "LimaFileSystemWatcher::LimaFileSystemWatcher failed to connect fileChanged signal"  << std::endl;
  }
}

LimaFileSystemWatcher::LimaFileSystemWatcher ( const LimaFileSystemWatcher& other )
    : QObject(other.parent()), m_d ( new LimaFileSystemWatcherPrivate ( this ) )
{
  if (!connect(m_d, SIGNAL(fileChanged(QString)),this,SIGNAL(fileChanged(QString))))
  {
    std::cerr << "LimaFileSystemWatcher::LimaFileSystemWatcher failed to connect fileChanged signal" << std::endl;
  }
  m_d->m_watcher.removePaths(m_d->m_watcher.directories());
  m_d->m_watcher.removePaths(m_d->m_watcher.files());
  m_d->m_watcher.addPaths(other.m_d->m_watcher.directories());
  m_d->m_watcher.addPaths(other.m_d->m_watcher.files());
}

LimaFileSystemWatcher::~LimaFileSystemWatcher()
{
  delete m_d;
}

void LimaFileSystemWatcher::addPath ( const QString & path )
{
  if(!m_d->m_watcher.files().contains(path))
    m_d->m_watcher.addPath(path);
}

void  LimaFileSystemWatcher::removePath ( const QString & path )
{
  m_d->m_watcher.removePath(path);
}

LimaFileSystemWatcher& LimaFileSystemWatcher::operator= ( const LimaFileSystemWatcher& other )
{
  m_d->m_watcher.removePaths(m_d->m_watcher.directories());
  m_d->m_watcher.removePaths(m_d->m_watcher.files());
  m_d->m_watcher.addPaths(other.m_d->m_watcher.directories());
  m_d->m_watcher.addPaths(other.m_d->m_watcher.files());
  return *this;
}

bool LimaFileSystemWatcher::operator== ( const LimaFileSystemWatcher& other )
{
  return m_d->m_watcher.directories() == other.m_d->m_watcher.directories()
        && m_d->m_watcher.files() == other.m_d->m_watcher.files();
}

} // Lima
