// Copyright 2015 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef LIMAFILESYSTEMWATCHER_PRIVATE_H
#define LIMAFILESYSTEMWATCHER_PRIVATE_H

#include <QtCore/qglobal.h>
#include <QFileSystemWatcher>
#include <QMultiMap>
#include <QMutex>
#include <QSet>

namespace Lima
{
  
class LimaFileSystemWatcher;
class LimaFileSystemWatcherPrivate : public QObject
{
  Q_OBJECT
public:
    LimaFileSystemWatcherPrivate ( LimaFileSystemWatcher* q, QObject* parent = 0 );
    virtual ~LimaFileSystemWatcherPrivate();

private Q_SLOTS:
    void  slotDirectoryChanged ( const QString & path );
    void  slotFileChanged ( const QString & path );

Q_SIGNALS:
    void  fileChanged ( const QString & path );

private:
    /** Deferred handling of a change notification on a watched file */
    void checkChangedFile ( const QString & path );
    /** Deferred handling of the recreation of a deleted watched file */
    void checkRecreatedFile ( const QString & dir, const QString & file );

    LimaFileSystemWatcher* const q_ptr;
    Q_DECLARE_PUBLIC ( LimaFileSystemWatcher )
    
    QFileSystemWatcher m_watcher;
    QMultiMap<QString,QString> m_pathToDeletedFileMap;
    QMutex m_pathToDeletedFileMapMutex;
    /** Files whose deferred check is already scheduled, to coalesce bursts of
     * notifications into one */
    QSet<QString> m_pendingChangedFiles;
    QSet<QString> m_pendingRecreatedFiles;
};

} // Lima

#endif // LIMAFILESYSTEMWATCHER_PRIVATE_H
