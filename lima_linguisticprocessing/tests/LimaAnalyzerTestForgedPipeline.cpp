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

QTEST_GUILESS_MAIN(LimaAnalyzerTestForgedPipeline)

