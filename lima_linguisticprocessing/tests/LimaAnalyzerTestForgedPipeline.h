// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef PROPERTYCODETEST0_H
#define PROPERTYCODETEST0_H

#include <QtTest/QTest>
#include <QProcess>
#include <QCoreApplication>
#include <QDebug>

class LimaAnalyzerTestForgedPipeline: public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();

  void test_forged_pipeline();
  /** A pipeline created by createPipeline, then filled by addPipelineUnit */
  void test_created_pipeline();
  /** The errors of createPipeline and addPipelineUnit */
  void test_create_pipeline_errors();
  void test_inserted_unit();
  void test_insert_errors();

private:
};

#endif // PROPERTYCODETEST0_H
