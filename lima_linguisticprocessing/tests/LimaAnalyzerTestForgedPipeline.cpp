// Copyright 2022 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "LimaAnalyzerTestForgedPipeline.h"
#include "client/lima.h"

#include "common/AbstractFactoryPattern/AmosePluginsManager.h"
#include "common/LimaCommon.h"
#include "common/Data/strwstrtools.h"
#include "common/MediaticData/mediaticData.h"
#include "common/MediaProcessors/MediaProcessUnit.h"
#include "common/QsLog/QsLog.h"
#include "common/QsLog/QsLogDest.h"
#include "common/QsLog/QsLogCategories.h"
#include "common/QsLog/QsDebugOutput.h"
#include "common/XMLConfigurationFiles/xmlConfigurationFileParser.h"
#include "common/time/traceUtils.h"
#include "common/tools/FileUtils.h"
#include "common/tools/LimaMainTaskRunner.h"

#include "linguisticProcessing/common/linguisticData/languageData.h"
#include "linguisticProcessing/client/LinguisticProcessingClientFactory.h"
#include "linguisticProcessing/client/AnalysisHandlers/BowTextWriter.h"
#include "linguisticProcessing/client/AnalysisHandlers/BowTextHandler.h"
#include "linguisticProcessing/client/AnalysisHandlers/SimpleStreamHandler.h"
#include "linguisticProcessing/client/AnalysisHandlers/LTRTextHandler.h"
#include "linguisticProcessing/core/EventAnalysis/EventHandler.h"
#include "linguisticProcessing/core/LinguisticResources/AbstractResource.h"
#include "linguisticProcessing/core/LinguisticResources/LinguisticResources.h"


#include <algorithm>
#include <deque>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <QtCore/QCoreApplication>
#include <QtCore/QString>

#include <QtCore>


using namespace Lima::LinguisticProcessing;
using namespace Lima::Common::MediaticData;
using namespace Lima::Common::Misc;
using namespace Lima;



void LimaAnalyzerTestForgedPipeline::initTestCase()
{
}

void LimaAnalyzerTestForgedPipeline::test_forged_pipeline()
{
    qDebug() << "LimaAnalyzerTestForgedPipeline::test_forged_pipeline instantiate lima";
    // The treebank that selects the deeplima models is passed through the "meta"
    // argument as "udlang:<stem>" (here udlang:eng-UD_English-EWT), with the media
    // kept as the generic "ud". MediaticData forwards this option to the process
    // units, so RnnTokenizer/RnnTokensAnalyzer resolve $udlang to the treebank stem
    // and load RnnTokenizer/ud/tokenizer-eng-UD_English-EWT.pt etc., as installed by
    // `lima_models -i eng-UD_English-EWT`. This mirrors:
    //   lima -l ud --meta udlang:eng-UD_English-EWT -p deeplima <file>
    // Without the model, adding RnnTokensAnalyzer throws ("tagger model file
    // not found") and aborts the whole test program: skip, as the deepud tests
    // of LimaAnalyzerTest0 do
    const QString tagger = "RnnTagger/ud/tagger-eng-UD_English-EWT.pt";
    QStringList dirs = qEnvironmentVariable("LIMA_RESOURCES").split(':', Qt::SkipEmptyParts);
    const QString xdg = qEnvironmentVariable("XDG_DATA_HOME",
                                             QDir::homePath() + "/.local/share");
    dirs << xdg + "/lima/resources";
    if (std::none_of(dirs.begin(), dirs.end(),
                     [&tagger](const QString& d) { return QFile::exists(d + "/" + tagger); }))
        QSKIP("eng-UD_English-EWT model not installed (lima_models -i eng-UD_English-EWT)");

    LimaAnalyzer lima("ud", "empty", "", "", "", "udlang:eng-UD_English-EWT");

    qDebug() << "LimaAnalyzerTestForgedPipeline::test_forged_pipeline add tokenizer";

    // Testing the forging of pipelines
    //   auto langid = Lima::Common::MediaticData::MediaticData::single().getMediaId("ud");
    //   auto pipe = MediaProcessors::changeable().getPipelineForId(langid, pipeline);
    //   auto managers = Lima::MediaProcessors::single().managers();
    //   {
    // The libtorch (deeplima) units, mirroring the deepud pipeline configuration.
    std::string tokenizerConfig = R"(
        {
            "name": "RnnTokenizer",
            "class": "RnnTokenizer",
            "model_prefix": "tokenizer-$udlang"
        }
    )";
    QVERIFY(lima.addPipelineUnit("empty", "ud", tokenizerConfig));

    qDebug() << "LimaAnalyzerTestForgedPipeline::test_forged_pipeline add tagger and lemmatizer";
    // RnnTokensAnalyzer writes UPOS/features into the MorphoSyntacticData and the lemma.
    std::string taggerConfig = R"(
        {
            "name": "RnnTokensAnalyzer",
            "class": "RnnTokensAnalyzer",
            "tagger_model_prefix": "tagger-$udlang",
            "lemmatizer_model_prefix": "lemmatizer-$udlang"
        }
    )";
    QVERIFY(lima.addPipelineUnit("empty", "ud", taggerConfig));

    qDebug() << "LimaAnalyzerTestForgedPipeline::test_forged_pipeline add dumper";
    std::string dumperConfig = R"(
        {
            "name": "conllDumper",
            "class": "ConllDumper",
            "format": "CoNLL-U",
            "handler": "simpleStreamHandler",
            "fakeDependencyGraph": "false",
            "withColsHeader": "true"
        }
    )";
    QVERIFY(lima.addPipelineUnit("empty", "ud", dumperConfig));

    qDebug() << "LimaAnalyzerTestForgedPipeline::test_forged_pipeline run analyzeText";
    auto result = lima.analyzeText("This is a text on 02/05/2022.", "ud", "empty");
    qDebug() << "LimaAnalyzerTestForgedPipeline::test_forged_pipeline result:" << Qt::endl << result;
    QVERIFY(!lima.error);
    QVERIFY(!result.empty());

    // Without its dumper (#171), the pipeline analyzes but writes nothing
    QVERIFY2(lima.removePipelineUnit("empty", "ud", "conllDumper"),
             lima.errorMessage.c_str());
    QCOMPARE(lima.pipelineUnits("empty", "ud"),
             std::vector<std::string>({"RnnTokenizer", "RnnTokensAnalyzer"}));
    result = lima.analyzeText("This is a text on 02/05/2022.", "ud", "empty");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(result.empty(), result.c_str());
}

namespace
{
// Whether the deeplima eng-UD_English-EWT models (lima_models -i
// eng-UD_English-EWT) are installed
bool ewtModelsInstalled()
{
    const QString tagger = "RnnTagger/ud/tagger-eng-UD_English-EWT.pt";
    QStringList dirs = qEnvironmentVariable("LIMA_RESOURCES").split(':', Qt::SkipEmptyParts);
    const QString xdg = qEnvironmentVariable("XDG_DATA_HOME",
                                             QDir::homePath() + "/.local/share");
    dirs << xdg + "/lima/resources";
    return std::any_of(dirs.begin(), dirs.end(),
                       [&tagger](const QString& d) { return QFile::exists(d + "/" + tagger); });
}
}

void LimaAnalyzerTestForgedPipeline::test_created_pipeline()
{
    if (!ewtModelsInstalled())
        QSKIP("eng-UD_English-EWT model not installed (lima_models -i eng-UD_English-EWT)");

    // No pipeline of the configuration is needed: the analyzer is created
    // with the "empty" one only, and the analysis uses the created one
    LimaAnalyzer lima("ud", "empty", "", "", "", "udlang:eng-UD_English-EWT");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());

    // "created" is not a pipeline of the configuration files
    QVERIFY(!lima.addPipelineUnit("created", "ud", R"({"name": "createdTokenizer", "class": "RnnTokenizer", "model_prefix": "tokenizer-$udlang"})"));
    lima.error = false;

    QVERIFY2(lima.createPipeline("created", "ud"), lima.errorMessage.c_str());
    QVERIFY2(lima.addPipelineUnit("created", "ud", R"(
        {
            "name": "createdTokenizer",
            "class": "RnnTokenizer",
            "model_prefix": "tokenizer-$udlang"
        }
    )"), lima.errorMessage.c_str());
    QVERIFY2(lima.addPipelineUnit("created", "ud", R"(
        {
            "name": "createdTokensAnalyzer",
            "class": "RnnTokensAnalyzer",
            "tagger_model_prefix": "tagger-$udlang",
            "lemmatizer_model_prefix": "lemmatizer-$udlang"
        }
    )"), lima.errorMessage.c_str());
    QVERIFY2(lima.addPipelineUnit("created", "ud", R"(
        {
            "name": "createdConllDumper",
            "class": "ConllDumper",
            "format": "CoNLL-U",
            "handler": "simpleStreamHandler",
            "fakeDependencyGraph": "false",
            "withColsHeader": "false"
        }
    )"), lima.errorMessage.c_str());

    auto result = lima.analyzeText("This is a text.", "ud", "created");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    qDebug() << "LimaAnalyzerTestForgedPipeline::test_created_pipeline result:"
             << Qt::endl << result;
    // The CoNLL-U of the dumper: the tokens with their lemma and UPOS
    const auto text = QString::fromStdString(result);
    QVERIFY2(text.contains(QRegularExpression("^1\tThis\tthis\tPRON\t",
                                              QRegularExpression::MultilineOption)),
             result.c_str());
    QVERIFY2(text.contains(QRegularExpression("^4\ttext\ttext\tNOUN\t",
                                              QRegularExpression::MultilineOption)),
             result.c_str());

    // The pipeline stays: it runs again, and cannot be created again
    QCOMPARE(lima.analyzeText("This is a text.", "ud", "created"), result);
    QVERIFY(!lima.createPipeline("created", "ud"));
    QVERIFY(lima.errorMessage.find("already exists") != std::string::npos);
    lima.error = false;
}

void LimaAnalyzerTestForgedPipeline::test_create_pipeline_errors()
{
    LimaAnalyzer lima("ud", "empty", "", "", "", "udlang:eng-UD_English-EWT");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());

    // A pipeline of the configuration
    QVERIFY(!lima.createPipeline("empty", "ud"));
    QVERIFY2(lima.errorMessage.find("already exists") != std::string::npos,
             lima.errorMessage.c_str());
    lima.error = false;

    // An unknown media
    QVERIFY(!lima.createPipeline("errors", "xyz"));
    lima.error = false;

    QVERIFY2(lima.createPipeline("errors", "ud"), lima.errorMessage.c_str());
    QVERIFY(!lima.createPipeline("errors", "ud"));
    lima.error = false;

    // A pipeline that does not exist
    QVERIFY(!lima.addPipelineUnit("no-such-pipeline", "ud",
                                  R"({"name": "errorsDumper", "class": "ConllDumper"})"));
    QVERIFY2(lima.errorMessage.find("no-such-pipeline") != std::string::npos,
             lima.errorMessage.c_str());
    lima.error = false;

    // An invalid json group
    QVERIFY(!lima.addPipelineUnit("errors", "ud", "{\"name\": "));
    lima.error = false;

    // An unknown process unit class
    QVERIFY(!lima.addPipelineUnit("errors", "ud",
                                  R"({"name": "errorsUnit", "class": "NoSuchClass"})"));
    lima.error = false;

    // The analyzer still works: the pipeline, empty, produces nothing
    QCOMPARE(lima.analyzeText("This is a text.", "ud", "errors"), std::string());
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
}

// A unit inserted at a given place (#169): the tagger, inserted before the
// dumper (position -1) after the dumper was appended, tags the dumped tokens
void LimaAnalyzerTestForgedPipeline::test_inserted_unit()
{
    if (!ewtModelsInstalled())
        QSKIP("eng-UD_English-EWT model not installed (lima_models -i eng-UD_English-EWT)");

    LimaAnalyzer lima("ud", "empty", "", "", "", "udlang:eng-UD_English-EWT");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());

    QVERIFY2(lima.createPipeline("inserted", "ud"), lima.errorMessage.c_str());
    QVERIFY2(lima.addPipelineUnit("inserted", "ud", R"(
        {
            "name": "insertedConllDumper",
            "class": "ConllDumper",
            "format": "CoNLL-U",
            "handler": "simpleStreamHandler",
            "fakeDependencyGraph": "false",
            "withColsHeader": "false"
        }
    )"), lima.errorMessage.c_str());
    // At 0 in a pipeline of one unit: first
    QVERIFY2(lima.insertPipelineUnit("inserted", "ud", R"(
        {
            "name": "insertedTokenizer",
            "class": "RnnTokenizer",
            "model_prefix": "tokenizer-$udlang"
        }
    )", 0), lima.errorMessage.c_str());
    // At -1: before the last unit, the dumper
    QVERIFY2(lima.insertPipelineUnit("inserted", "ud", R"(
        {
            "name": "insertedTokensAnalyzer",
            "class": "RnnTokensAnalyzer",
            "tagger_model_prefix": "tagger-$udlang",
            "lemmatizer_model_prefix": "lemmatizer-$udlang"
        }
    )", -1), lima.errorMessage.c_str());
    QCOMPARE(lima.pipelineUnits("inserted", "ud"),
             std::vector<std::string>({"insertedTokenizer",
                                       "insertedTokensAnalyzer",
                                       "insertedConllDumper"}));

    auto result = lima.analyzeText("This is a text.", "ud", "inserted");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    qDebug() << "LimaAnalyzerTestForgedPipeline::test_inserted_unit result:"
             << Qt::endl << result;
    // The lemma and UPOS are there only if the tagger ran before the dumper
    const auto text = QString::fromStdString(result);
    QVERIFY2(text.contains(QRegularExpression("^4\ttext\ttext\tNOUN\t",
                                              QRegularExpression::MultilineOption)),
             result.c_str());
}

// Inserting in a pipeline that does not exist, a unit of an unknown class or
// an invalid json group is an error, with no change to the pipeline. Needs
// no model.
void LimaAnalyzerTestForgedPipeline::test_insert_errors()
{
    LimaAnalyzer lima("ud", "empty", "", "", "", "udlang:eng-UD_English-EWT");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(lima.createPipeline("insertErrors", "ud"), lima.errorMessage.c_str());

    QVERIFY(!lima.insertPipelineUnit("no-such-pipeline", "ud",
        R"({"name": "insertErrorsDumper", "class": "ConllDumper"})", 0));
    QVERIFY2(lima.errorMessage.find("insertPipelineUnit") != std::string::npos
             && lima.errorMessage.find("no-such-pipeline") != std::string::npos,
             lima.errorMessage.c_str());
    lima.error = false;

    QVERIFY(!lima.insertPipelineUnit("insertErrors", "ud", "{\"name\": ", 0));
    lima.error = false;

    QVERIFY(!lima.insertPipelineUnit("insertErrors", "ud",
        R"({"name": "insertErrorsUnit", "class": "NoSuchClass"})", 0));
    lima.error = false;

    QVERIFY(lima.pipelineUnits("insertErrors", "ud").empty());
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
}

QTEST_GUILESS_MAIN(LimaAnalyzerTestForgedPipeline)

