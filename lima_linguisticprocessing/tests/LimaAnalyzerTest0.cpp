// Copyright 2022 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "LimaAnalyzerTest0.h"

#include <QStandardPaths>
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


#include <deque>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <QtCore/QCoreApplication>
#include <QtCore/QString>

#include <QtCore>


using namespace Lima::LinguisticProcessing;
using namespace Lima::Common::MediaticData;
using namespace Lima::Common::Misc;
using namespace Lima;



// The legacy eng/fre/por media are deprecated and only built with
// WITH_LEGACY_PIPELINES=ON. Otherwise the instance tests use the deeplima-backed
// UD media.
#if LIMA_WITH_LEGACY_PIPELINES
#define ENG_LANG "eng"
#define ENG_PIPE "main"
#define FRE_LANG "fre"
#define FRE_PIPE "main"
#define FRE_META ""
#else
#define ENG_LANG "ud-eng"
#define ENG_PIPE "deepud"
#define FRE_LANG "ud-fra"
#define FRE_PIPE "deepud"
#define FRE_META "udlang:fra-UD_French-MERGE"
#endif

void LimaAnalyzerTest0::initTestCase()
{
}

void LimaAnalyzerTest0::test_two_same_instances()
{
  // qDebug() << "LimaAnalyzerTest0::test_load";
  {
    LimaAnalyzer analyzer(ENG_LANG, ENG_PIPE, "");
    auto result = analyzer.analyzeText("Hello 1");
    qDebug() << "LimaAnalyzerTest0::test_load analyzer 1:" << result;
  }
  QVERIFY( true );
  {
    LimaAnalyzer analyzer(ENG_LANG, ENG_PIPE, "");
    auto result = analyzer.analyzeText("Hello 2");
    qDebug() << "LimaAnalyzerTest0::test_load analyzer 2:" << result;
  }
  QVERIFY( true );
}

void LimaAnalyzerTest0::test_two_different_instances()
{
    LimaAnalyzer analyzer0("ud-eng", "deepud", "");
    auto result1 = analyzer0.analyzeText("Hop ! Hop !");
    qDebug() << "LimaAnalyzerTest0::test_two_different_instances analyzer 1:" << result1;

    LimaAnalyzer analyzer1(ENG_LANG, ENG_PIPE, "");
    auto result2 = analyzer1.analyzeText("One, 2, tree.");
    qDebug() << "LimaAnalyzerTest0::test_two_different_instances analyzer 2:" << result2;

    QVERIFY( true );
}

void LimaAnalyzerTest0::test_failed_instance_keeps_earlier_one()
{
  LimaAnalyzer analyzer("ud-eng", "deepud", "", "", "",
                        "udlang:eng-UD_English-EWT");
  if (analyzer.error)
    QSKIP("eng-UD_English-EWT model not available in this environment");
  auto before = analyzer.analyzeText("Hello world.");
  // A missing model may only show at the first analysis (no pipeline)
  if (before.empty())
    QSKIP("eng-UD_English-EWT model not available in this environment");

  // The same language again, with models that cannot be found: the
  // construction fails...
  {
    LimaAnalyzer failing("ud-eng", "deepud", "", "", "",
                         "udlang:eng-UD_English-NoSuchTreebank");
    QVERIFY(failing.error);
    qDebug() << "failed construction:" << failing.errorMessage;
  }

  // ... and the earlier analyzer keeps its pipelines and models
  auto after = analyzer.analyzeText("Hello world.");
  QVERIFY2(!analyzer.error, analyzer.errorMessage.c_str());
  QCOMPARE(after, before);
  // (No successful construction after it here: two analyzers with their models
  // would double the memory of this test, about 2.7 GB.)
}

void LimaAnalyzerTest0::test_failed_instance_other_home_keeps_earlier_one()
{
  // The scenario of issue #237: the models can no longer be found because HOME
  // changed
  LimaAnalyzer analyzer("ud-eng", "deepud", "", "", "",
                        "udlang:eng-UD_English-EWT");
  if (analyzer.error)
    QSKIP("eng-UD_English-EWT model not available in this environment");
  auto before = analyzer.analyzeText("Hello world.");
  // A missing model may only show at the first analysis (no pipeline)
  if (before.empty())
    QSKIP("eng-UD_English-EWT model not available in this environment");

  auto home = qgetenv("HOME");
  qputenv("HOME", "/nonexistent-lima-test-237");
  bool failed = false;
  std::string after;
  {
    LimaAnalyzer failing("ud-eng", "deepud", "", "", "",
                         "udlang:eng-UD_English-EWT");
    failed = failing.error;
    qDebug() << "construction with another HOME:" << failing.errorMessage;
  }
  after = analyzer.analyzeText("Hello world.");
  qputenv("HOME", home);
  if (!failed)
    QSKIP("the models are found without HOME (e.g. in LIMA_RESOURCES)");
  QVERIFY2(!analyzer.error, analyzer.errorMessage.c_str());
  QCOMPARE(after, before);
}

void LimaAnalyzerTest0::test_unknownLanguage() {
    QVERIFY(LimaAnalyzer("this_is_not_a_language_name", "", "").error);
}

void LimaAnalyzerTest0::test_lang_no_prefix() {
    QVERIFY(LimaAnalyzer("cym", "", "").error);
}

void LimaAnalyzerTest0::test_several_instances() {
    LimaAnalyzer lima1(ENG_LANG, ENG_PIPE, "");
    std::string text = "Give it back! He pleaded.";

    auto doc1 = lima1.analyzeText(text);
    QVERIFY(typeid(doc1) == typeid(std::string));

    LimaAnalyzer lima2(FRE_LANG, FRE_PIPE, "", "", "", FRE_META);
    auto doc2 = lima2.analyzeText("Et maintenant, du français.");
    QVERIFY(typeid(doc2) == typeid(std::string));
}


void LimaAnalyzerTest0::test_analyzeText_lang_not_str() {
    // When the analyzer is in error, analyzeText does nothing
    QVERIFY(LimaAnalyzer("", "", "").analyzeText(
      "This is a text on 02/05/2022.", "", "main") == "");
}
void LimaAnalyzerTest0::test_analyzeText_lang_not_init() {
    // When the analyzer is in error, analyzeText does nothing
    QVERIFY(LimaAnalyzer("", "", "").analyzeText(
      "This is a text on 02/05/2022.", "wol", "main") == "");
}
void LimaAnalyzerTest0::test_analyzeText_pipeline_none_lang_ud() {
    // Without any pipeline the analyzer cannot be initialized: it is in error
    // and analyzeText refuses to analyze. (This test used to pass nullptr as the
    // pipeline name, which is undefined behavior: libstdc++ throws, the MSVC
    // runtime crashes.)
    LimaAnalyzer thelima("ud-eng", "", "");
    QVERIFY(thelima.error);
    auto result = thelima.analyzeText("This is a text on 02/05/2022.", "ud-eng", "");
    QVERIFY(thelima.error);
    QVERIFY(result.empty());
}


void LimaAnalyzerTest0::test_analyzeText_pipeline_none_lang_eng() {
#if !LIMA_WITH_LEGACY_PIPELINES
    QSKIP("legacy eng media not built (WITH_LEGACY_PIPELINES=OFF)");
#endif
    // Without any pipeline the analyzer cannot be initialized: it is in error
    // and analyzeText refuses to analyze. (This test used to pass nullptr as the
    // pipeline name, which is undefined behavior: libstdc++ throws, the MSVC
    // runtime crashes.)
    LimaAnalyzer thelima("eng", "", "");
    QVERIFY(thelima.error);
    auto result = thelima.analyzeText("This is a text on 02/05/2022.", "eng", "");
    QVERIFY(thelima.error);
    QVERIFY(result.empty());
}

void LimaAnalyzerTest0::test_analyzeText_init_with_lang_and_pipe() {
    LimaAnalyzer thelima("ud-eng", "deepud", "");
    QVERIFY(
      typeid(thelima.analyzeText("This is a text on 02/05/2022.")) == typeid(std::string));
}

void LimaAnalyzerTest0::test_analyzeText_pipeline_not_avail()
{
    LimaAnalyzer lima("ud-eng", "deepud", "");
    lima.analyzeText("This is a text on 02/05/2022.", "other");
    QVERIFY(lima.error);
}

// Regression for the neural-lemmatizer crash on multi-byte UTF-8 tokens.
// RnnTokensAnalyzer used to set token_pos::m_len from the LIMA character count
// while token_pos::m_pch points to UTF-8 bytes. For a single multi-byte character
// used as a token (e.g. the French preposition "à", U+00E0 = 2 bytes) the form was
// truncated to one byte, decoded to an empty string, and crashed the seq2seq
// lemmatizer (input_len == 0). The analysis must now complete and keep "à".
void LimaAnalyzerTest0::test_analyzeText_multibyte_single_char_token() {
    LimaAnalyzer analyzer("ud", "deepud", "", "", "", "udlang:fra-UD_French-MERGE");
    QVERIFY(!analyzer.error);
    auto result = analyzer.analyzeText("à Berlin.");
    if (result.empty())
        QSKIP("deepud model not available in this environment");
    // "à" (UTF-8 0xC3 0xA0) and "Berlin" must survive tokenization intact.
    QVERIFY(result.find("à") != std::string::npos);
    QVERIFY(result.find("Berlin") != std::string::npos);
}

// Multi-byte characters inside longer tokens must not be truncated in the output.
void LimaAnalyzerTest0::test_analyzeText_multibyte_forms_preserved() {
    LimaAnalyzer analyzer("ud", "deepud", "", "", "", "udlang:fra-UD_French-MERGE");
    QVERIFY(!analyzer.error);
    auto result = analyzer.analyzeText("A café, a naïve résumé.");
    if (result.empty())
        QSKIP("deepud model not available in this environment");
    QVERIFY(result.find("café") != std::string::npos);
    QVERIFY(result.find("naïve") != std::string::npos);
    QVERIFY(result.find("résumé") != std::string::npos);
}

// Wider UTF-8 sequences (3-byte em dash, 4-byte emoji) must not crash the analysis
// nor corrupt neighbouring ASCII tokens.
void LimaAnalyzerTest0::test_analyzeText_multibyte_wide_chars() {
    LimaAnalyzer analyzer("ud", "deepud", "", "", "", "udlang:fra-UD_French-MERGE");
    QVERIFY(!analyzer.error);
    // 3-byte em dash "—" and a 4-byte emoji "😀" between ASCII tokens.
    auto result = analyzer.analyzeText("Voici — un test 😀 final.");
    if (result.empty())
        QSKIP("deepud model not available in this environment");
    QVERIFY(result.find("Voici") != std::string::npos);
    QVERIFY(result.find("test") != std::string::npos);
    QVERIFY(result.find("final") != std::string::npos);
}

// void LimaAnalyzerTest0::test_forged_pipeline()
// {
//     LimaAnalyzer lima("ud-eng", "empty", "");
//
//     // Testing the forging of pipelines
//     //   auto langid = Lima::Common::MediaticData::MediaticData::single().getMediaId("ud-eng");
//     //   auto pipe = MediaProcessors::changeable().getPipelineForId(langid, pipeline);
//     //   auto managers = Lima::MediaProcessors::single().managers();
//     //   {
//     std::string jsonGroupString =
//         "{ \"name\":\"cpptftokenizer\", "
//         "  \"class\":\"CppUppsalaTensorFlowTokenizer\", "
//         "  \"model_prefix\": \"tokenizer-eng\" }";
//     lima.addPipelineUnit("empty", "ud-eng", jsonGroupString);
//     jsonGroupString =
//         "{ \"name\":\"tfmorphosyntax\", "
//         "  \"class\":\"TensorFlowMorphoSyntax\", "
//         "  \"model_prefix\": \"morphosyntax-eng\", "
//         "  \"embeddings\": \"fasttext-eng.bin\" "
//         "}";
//     lima.addPipelineUnit("empty", "ud-eng", jsonGroupString);
//     jsonGroupString =
//         "{ \"name\":\"conllDumper\", "
//         "  \"class\":\"ConllDumper\", "
//         "  \"handler\": \"simpleStreamHandler\" "
//         "  \"fakeDependencyGraph\": \"false\", "
//         "}";
//     lima.addPipelineUnit("empty", "ud-eng", jsonGroupString);
//     lima.analyzeText("This is a text on 02/05/2022.", "ud-eng", "empty");
//     QVERIFY(lima.error);
// }

// Token positions are 1-based character offsets of the text. RnnTokenizer
// gave the end of the previous token, before the spaces in between (one
// character early after a space), counted in UTF-8 bytes (one more per
// non-ASCII character before): lima-python spans cut words.
void LimaAnalyzerTest0::test_analyzeText_token_positions() {
    LimaAnalyzer analyzer("ud", "deepud", "", "", "", "udlang:fra-UD_French-MERGE");
    QVERIFY(!analyzer.error);
    auto result = analyzer.analyzeText("Un café chaud.");
    if (result.empty())
        QSKIP("deepud model not available in this environment");
    QVERIFY(result.find("\tPos=1|Len=2") != std::string::npos);   // Un
    QVERIFY(result.find("\tPos=4|Len=4") != std::string::npos);   // café
    QVERIFY(result.find("\tPos=9|Len=5") != std::string::npos);   // chaud
    QVERIFY(result.find("\tPos=14|Len=1") != std::string::npos);  // .
    // "Un" is followed by a space (the early position of "café" made it
    // look glued to it)
    QVERIFY(result.find("\tPos=1|Len=2|SpaceAfter=No") == std::string::npos);
}

// The words of a multiword token ("du" -> "de" "le") are written after its
// N-M line, which was never written (its ids were counted one vertex off)
void LimaAnalyzerTest0::test_analyzeText_multiword_tokens() {
    LimaAnalyzer analyzer("ud-fra", "deepud", "", "", "", "udlang:fra-UD_French-MERGE");
    QVERIFY(!analyzer.error);
    auto result = analyzer.analyzeText("Jean Dupont vient du Japon et parle au directeur.");
    if (result.empty())
        QSKIP("deepud model not available in this environment");
    QVERIFY(result.find("\n4-5\tdu\t") != std::string::npos);
    QVERIFY(result.find("\n4\tde\t") != std::string::npos);
    QVERIFY(result.find("\n5\tle\t") != std::string::npos);
    QVERIFY(result.find("\n9-10\tau\t") != std::string::npos);
    // The words that do not spell the surface share its position
    QVERIFY(result.find("\tPos=19|Len=2\n5\tle") != std::string::npos);
}

// "Apple's" is a multiword token of the English MERGE model ("Apple" "'s"):
// with "Apple" recognized as an entity, ConllDumper read the token of the
// entity's PosGraph vertex from the AnalysisGraph, out of it (StringsPool
// out of bounds or segfault)
void LimaAnalyzerTest0::test_analyzeText_entity_before_multiword_token() {
    LimaAnalyzer analyzer("ud-eng", "deepud", "", "", "", "udlang:eng-UD_English-MERGE");
    if (analyzer.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    auto result = analyzer.analyzeText("Apple's CEO met Microsoft's.");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY(!analyzer.error);
    QVERIFY(result.find("\n1-2\tApple's\t") != std::string::npos);
    // The words that spell the surface have their own positions
    QVERIFY(result.find("\t's\t's\t") != std::string::npos);
    QVERIFY(result.find("|Pos=1|Len=5") != std::string::npos);
    QVERIFY(result.find("\tPos=6|Len=2") != std::string::npos);
    // SpaceAfter=No is on the multiword token line, not on its last word
    QVERIFY(result.find("\n5-6\tMicrosoft's\t_\t_\t_\t_\t_\t_\t_\tSpaceAfter=No\n")
            != std::string::npos);
}

// The English MERGE model predicts GUM's obl:unmarked for "morning", a
// relation missing from LIMA's relationList: its arc was dropped (HEAD 0,
// DEPREL _). The parser now registers its model's relations
void LimaAnalyzerTest0::test_analyzeText_model_relation_missing_from_config() {
    LimaAnalyzer analyzer("ud-eng", "deepud", "", "", "", "udlang:eng-UD_English-MERGE");
    if (analyzer.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    auto result = analyzer.analyzeText("Mr. Best flew to New York on Saturday morning.");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY(!analyzer.error);
    QVERIFY(result.find("\tmorning\tmorning\t") != std::string::npos);
    QVERIFY(result.find("\tmorning\tNOUN\t_\tNumber=Sing\t0\t_\t") == std::string::npos);
}

// The BiLSTMs (segmenter, tagger) ran over their whole slot, beyond the end
// of a short text, on the columns of the previous one: the features of a text
// depended on the text analyzed before it ("Il" got Case=Nom|Emph=No after
// another text only, aymara/lima#236)
void LimaAnalyzerTest0::test_analyzeText_independent_analyses() {
    LimaAnalyzer analyzer("ud-fra", "deepud", "", "", "", "udlang:fra-UD_French-MERGE");
    QVERIFY(!analyzer.error);
    auto first = analyzer.analyzeText("Il parle.");
    if (first.empty())
        QSKIP("deepud model not available in this environment");
    analyzer.analyzeText("Bonjour. Le petit chat noir dort sur le grand tapis rouge.");
    auto again = analyzer.analyzeText("Il parle.");
    // FORM, UPOS, FEATS (the relations of a second analysis are fixed apart)
    auto columns = [](const std::string& conllu) {
        QStringList result;
        for (const auto& line : QString::fromStdString(conllu).split('\n'))
        {
            auto cols = line.split('\t');
            if (cols.size() == 10)
                result << QStringList({cols[1], cols[3], cols[5]}).join('\t');
        }
        return result;
    };
    QCOMPARE(columns(again), columns(first));
}  
    
// The CoNLL-U output of a second analysis by the same analyzer had the heads
// and relations of the first one (ConllDumper kept them)
void LimaAnalyzerTest0::test_analyzeText_second_text_relations() {
    LimaAnalyzer analyzer("ud-fra", "deepud", "", "", "", "udlang:fra-UD_French-MERGE");
    QVERIFY(!analyzer.error);
    auto first = analyzer.analyzeText("Le petit chat noir dort sur le grand tapis rouge.");
    if (first.empty())
        QSKIP("deepud model not available in this environment");
    auto second = analyzer.analyzeText("Il parle.");
    LimaAnalyzer fresh("ud-fra", "deepud", "", "", "", "udlang:fra-UD_French-MERGE");
    auto expected = fresh.analyzeText("Il parle.");
    // Compared on ID, FORM, LEMMA, UPOS, HEAD, DEPREL: the tagger's features
    // may depend on the previous analysis (a separate issue)
    auto columns = [](const std::string& conllu) {
        QStringList result;
        for (const auto& line : QString::fromStdString(conllu).split('\n'))
        {
            auto cols = line.split('\t');
            if (cols.size() == 10)
                result << QStringList({cols[0], cols[1], cols[2], cols[3], cols[6], cols[7]}).join('\t');
        }
        return result;
    };
    QCOMPARE(columns(second), columns(expected));
    QVERIFY(second.find("\tparler\tVERB\t") != std::string::npos);
    QVERIFY(second.find("\t0\troot\t") != std::string::npos);
}

namespace
{
/** Writes text to the file path of dir, returns its path */
std::string writeFile(const QTemporaryDir& dir, const QString& name,
                      const QByteArray& text)
{
  QFile file(dir.filePath(name));
  if (!file.open(QIODevice::WriteOnly))
    return std::string();
  file.write(text);
  return dir.filePath(name).toStdString();
}

/** ModEx rules making word an entity group.WORD */
QByteArray rulesOf(const QByteArray& group, const QByteArray& word)
{
  return "set encoding=utf8\nusing groups " + group + "\n"
    "set defaultAction=>CreateSpecificEntity()\n"
    + word + ":::" + group + ".WORD:\n";
}
}

// Compiling rules and loading them in a recognizer resource needs no model
void LimaAnalyzerTest0::test_compile_rules() {
    LimaAnalyzer lima("ud-eng", "empty", "");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto rules = writeFile(dir, "test.rules", rulesOf("RulesTest", "Python"));
    auto bin = dir.filePath("test.bin").toStdString();

    // The entity types of the rules must be known
    QVERIFY(lima.addEntityType("RulesTest", "WORD"));
    QVERIFY2(lima.compileRules("ud-eng", rules, bin), lima.errorMessage.c_str());
    auto size = QFileInfo(QString::fromStdString(bin)).size();
    QVERIFY(size > 0);

    // A failed compilation keeps binFile
    auto bad = writeFile(dir, "bad.rules", rulesOf("RulesUnknownGroup", "Python"));
    QVERIFY(!lima.compileRules("ud-eng", bad, bin));
    QVERIFY(lima.error);
    QVERIFY(!lima.errorMessage.empty());
    QCOMPARE(QFileInfo(QString::fromStdString(bin)).size(), size);
    QVERIFY(!QFile::exists(QString::fromStdString(bin + ".tmp")));
    lima.error = false;

    // A recognizer resource gets compiled or text rules
    std::string recognizer = R"({"name": "RulesTestRules",
                                 "class": "AutomatonRecognizer", "rules": ""})";
    QVERIFY(lima.addResource("ud-eng", recognizer));
    QVERIFY2(lima.loadRecognizerRules("ud-eng", "RulesTestRules", bin),
             lima.errorMessage.c_str());
    QVERIFY2(lima.setRecognizerRules("ud-eng", "RulesTestRules", rules),
             lima.errorMessage.c_str());

    // Errors: not compiled rules, no such recognizer, a resource that exists
    QVERIFY(!lima.loadRecognizerRules("ud-eng", "RulesTestRules", rules));
    lima.error = false;
    QVERIFY(!lima.loadRecognizerRules("ud-eng", "NoSuchRules", bin));
    QVERIFY(lima.errorMessage.find("NoSuchRules") != std::string::npos);
    lima.error = false;
    QVERIFY(!lima.addResource("ud-eng", recognizer));
    QVERIFY(lima.errorMessage.find("already exists") != std::string::npos);
    lima.error = false;
}

// The units of a pipeline, added at runtime or from its processUnitSequence,
// can be removed (#171). ConllDumper needs no model.
void LimaAnalyzerTest0::test_remove_pipeline_unit() {
    LimaAnalyzer lima("ud-eng", "empty", "");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    using Units = std::vector<std::string>;

    // A unit added by addPipelineUnit, with its handler
    auto before = lima.pipelineUnits("empty", "ud-eng");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY(lima.addPipelineUnit("empty", "ud-eng", R"({"name": "RemoveTestDumper",
        "class": "ConllDumper", "handler": "simpleStreamHandler"})"));
    auto added = before;
    added.push_back("RemoveTestDumper");
    QCOMPARE(lima.pipelineUnits("empty", "ud-eng"), added);
    QVERIFY2(lima.removePipelineUnit("empty", "ud-eng", "RemoveTestDumper"),
             lima.errorMessage.c_str());
    QCOMPARE(lima.pipelineUnits("empty", "ud-eng"), before);

    // Units of the sequence of a pipeline: only the named one goes
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RemoveTestDumperA",
        "class": "ConllDumper", "handler": "simpleStreamHandler"})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RemoveTestDumperB",
        "class": "ConllDumper", "handler": "simpleStreamHandler"})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RemoveTestPipeline",
        "class": "ProcessUnitPipeline",
        "processUnitSequence": ["RemoveTestDumperA", "RemoveTestDumperB"]})"));
    QVERIFY2(lima.addPipeline("remove-test", "ud-eng", "RemoveTestPipeline"),
             lima.errorMessage.c_str());
    QCOMPARE(lima.pipelineUnits("remove-test", "ud-eng"),
             Units({"RemoveTestDumperA", "RemoveTestDumperB"}));
    QVERIFY2(lima.removePipelineUnit("remove-test", "ud-eng", "RemoveTestDumperA"),
             lima.errorMessage.c_str());
    QCOMPARE(lima.pipelineUnits("remove-test", "ud-eng"), Units({"RemoveTestDumperB"}));

    // Errors: a unit not (or no longer) in the pipeline, no such pipeline
    QVERIFY(!lima.removePipelineUnit("remove-test", "ud-eng", "RemoveTestDumperA"));
    QVERIFY(lima.error);
    QVERIFY(lima.errorMessage.find("RemoveTestDumperA") != std::string::npos);
    lima.error = false;
    QVERIFY(!lima.removePipelineUnit("no-such-pipeline", "ud-eng", "RemoveTestDumperB"));
    QVERIFY(lima.errorMessage.find("no-such-pipeline") != std::string::npos);
    lima.error = false;
    QVERIFY(lima.pipelineUnits("no-such-pipeline", "ud-eng").empty());
    QVERIFY(lima.error);
    lima.error = false;
}

// Compiled rules applied by a pipeline added at runtime
void LimaAnalyzerTest0::test_rules_entities() {
    LimaAnalyzer lima("ud-eng", "deepud", "", "", "", "udlang:eng-UD_English-MERGE");
    // Without the model, the analyzer is created but its deepud pipeline and
    // the units of the pipeline added below are not
    if (lima.error || lima.analyzeText("Python.").empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    lima.error = false;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto rules = writeFile(dir, "entity.rules", rulesOf("RulesEntity", "Python"));
    auto bin = dir.filePath("entity.bin").toStdString();
    QVERIFY(lima.addEntityType("RulesEntity", "WORD"));
    QVERIFY2(lima.compileRules("ud-eng", rules, bin), lima.errorMessage.c_str());

    // The micro-categories of the token of an entity in the PosGraph, the
    // recognizer, the unit applying it and a pipeline including this unit
    QVERIFY(lima.addResource("ud-eng", R"({"name": "RulesEntityMicros",
        "class": "SpecificEntitiesMicros", "RulesEntity.WORD": ["PROPN"]})"));
    QVERIFY(lima.addResource("ud-eng", R"({"name": "RulesEntityRules",
        "class": "AutomatonRecognizer", "rules": ""})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RulesEntityRecognition",
        "class": "ApplyRecognizer", "automaton": "RulesEntityRules",
        "applyOnGraph": "PosGraph", "useSentenceBounds": "no"})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RulesEntityPipeline",
        "class": "ProcessUnitPipeline", "processUnitSequence": ["RnnTokenizer",
        "RnnTokensAnalyzer", "RnnDependencyParser", "RulesEntityRecognition",
        "SpecificEntitiesModexAfterPos", "conllDumper"]})"));
    QVERIFY2(lima.addPipeline("deepud-rules", "ud-eng", "RulesEntityPipeline"),
             lima.errorMessage.c_str());
    QVERIFY2(lima.loadRecognizerRules("ud-eng", "RulesEntityRules", bin),
             lima.errorMessage.c_str());

    auto result = lima.analyzeText("Python analyzes texts.", "ud-eng", "deepud-rules");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(result.find("RulesEntity.WORD") != std::string::npos, result.c_str());
    // The analyzer's pipeline is unchanged
    result = lima.analyzeText("Python analyzes texts.", "ud-eng", "deepud");
    QVERIFY(result.find("RulesEntity.WORD") == std::string::npos);
}

// The actions with an element argument designate it as the constraints do:
// trigger.1 is the trigger, right.1 the single token of the right context.
// NormalizeDate makes the date of the features they set: without them, the
// year and the month are unknown.
void LimaAnalyzerTest0::test_rules_entity_features() {
    LimaAnalyzer lima("ud-eng", "deepud", "", "", "", "udlang:eng-UD_English-MERGE");
    if (lima.error || lima.analyzeText("Python.").empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    lima.error = false;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto rules = writeFile(dir, "features.rules",
        "set encoding=utf8\nusing groups RulesFeature\n"
        "set defaultAction=>CreateSpecificEntity()\n"
        "July::t_integer:RulesFeature.DATE:\n"
        "=>SetEntityFeature(trigger.1,\"month\")\n"
        "=>SetEntityFeature(right.1,\"numyear\")\n"
        "=>NormalizeEntity()\n"
        "=<ClearEntityFeatures()\n"
        "=>NormalizeDate()\n");
    auto bin = dir.filePath("features.bin").toStdString();
    QVERIFY(lima.addEntityType("RulesFeature", "DATE"));
    QVERIFY2(lima.compileRules("ud-eng", rules, bin), lima.errorMessage.c_str());
    QVERIFY(lima.addResource("ud-eng", R"({"name": "RulesFeatureMicros",
        "class": "SpecificEntitiesMicros", "RulesFeature.DATE": ["PROPN"]})"));
    QVERIFY(lima.addResource("ud-eng", R"({"name": "RulesFeatureRules",
        "class": "AutomatonRecognizer", "rules": ""})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RulesFeatureRecognition",
        "class": "ApplyRecognizer", "automaton": "RulesFeatureRules",
        "applyOnGraph": "PosGraph", "useSentenceBounds": "no"})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RulesFeaturePipeline",
        "class": "ProcessUnitPipeline", "processUnitSequence": ["RnnTokenizer",
        "RnnTokensAnalyzer", "RnnDependencyParser", "RulesFeatureRecognition",
        "conllDumper"]})"));
    QVERIFY2(lima.addPipeline("deepud-features", "ud-eng", "RulesFeaturePipeline"),
             lima.errorMessage.c_str());
    QVERIFY2(lima.loadRecognizerRules("ud-eng", "RulesFeatureRules", bin),
             lima.errorMessage.c_str());

    auto result = lima.analyzeText("It rained in July 2015.", "ud-eng", "deepud-features");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(result.find("RulesFeature.DATE") != std::string::npos, result.c_str());
    QVERIFY2(result.find("2015-07") != std::string::npos, result.c_str());
}

// Issue #69: the elements of an event template are the ones of the match.
// AddTemplateElement as a constraint (+) fills the template while the
// automaton explores the paths of *{0-n}, before the match is known: its
// elements can be the ones of a path that is not the match. As an action (=>),
// it applies to the elements of the match.
void LimaAnalyzerTest0::test_rules_event_template_elements() {
    LimaAnalyzer lima("ud-eng", "deepud", "", "", "", "udlang:eng-UD_English-MERGE");
    if (lima.error || lima.analyzeText("Python.").empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    lima.error = false;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(lima.addEntityType("RulesEvent", "ARG"));
    QVERIFY(lima.addEntityType("RulesEvent", "EVENT"));
    QVERIFY(lima.addResource("ud-eng", R"({"name": "RulesEventRules",
        "class": "AutomatonRecognizer", "rules": ""})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RulesEventRecognition",
        "class": "ApplyRecognizer", "automaton": "RulesEventRules",
        "applyOnGraph": "PosGraph", "useSentenceBounds": "no"})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RulesEventDumper",
        "class": "EventTemplateDataXmlLogger", "handler": "simpleStreamHandler"})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RulesEventPipeline",
        "class": "ProcessUnitPipeline", "processUnitSequence": ["RnnTokenizer",
        "RnnTokensAnalyzer", "RulesEventRecognition", "RulesEventDumper"]})"));
    QVERIFY2(lima.addPipeline("deepud-events", "ud-eng", "RulesEventPipeline"),
             lima.errorMessage.c_str());

    // the event templates of text with the rule and its template elements,
    // given as roles to element indexes, with mode "=>" (action) or "+"
    int nbRules = 0;
    auto events = [&](const std::string& text, const QByteArray& rule,
                      const std::vector<std::pair<QByteArray, QByteArray>>& roles,
                      const QByteArray& mode) {
        QByteArray rules = "set encoding=utf8\nusing groups RulesEvent\n"
            + rule + ":RulesEvent.EVENT:\n";
        for (const auto& [role, element]: roles)
            rules += mode + "AddTemplateElement(" + element + ",\"" + role
                + ",RulesEvent.ARG\")\n";
        rules += "=>CreateEventTemplate(\"event\")\n=<ClearEventTemplate()\n";
        auto name = QString("events%1").arg(++nbRules);
        auto file = writeFile(dir, name + ".rules", rules);
        auto bin = dir.filePath(name + ".bin").toStdString();
        if (!lima.compileRules("ud-eng", file, bin)
            || !lima.loadRecognizerRules("ud-eng", "RulesEventRules", bin))
            return std::string("error: ") + lima.errorMessage;
        return lima.analyzeText(text, "ud-eng", "deepud-events");
    };
    // the position of the element of role in the events, "" if none
    auto position = [](const std::string& result, const std::string& role) {
        auto start = result.find("role=\"" + role + "\"");
        if (start == std::string::npos)
            return std::string();
        start = result.find("pos=\"", start) + 5;
        return result.substr(start, result.find('"', start) - start);
    };

    // The longest match of *{0-n} B *{0-n} B takes the last B: right.4 is at
    // 19. While exploring the paths, the constraint was verified first on the
    // second B (13), and the template keeps one element by role.
    const QByteArray simple = "A::*{0-n} B *{0-n} B";
    const std::vector<std::pair<QByteArray, QByteArray>> simpleRoles = {
        {"a", "trigger"}, {"b", "right.2"}, {"c", "right.4"}};
    auto result = events("A bla B bla B bla B", simple, simpleRoles, "=>");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QCOMPARE(position(result, "a"), std::string("1"));
    QCOMPARE(position(result, "b"), std::string("7"));
    QCOMPARE(position(result, "c"), std::string("19"));
    // the limitation of the constraint form, documented in modex-rules.md
    result = events("A bla B bla B bla B", simple, simpleRoles, "+");
    QCOMPARE(position(result, "c"), std::string("13"));

    // The rule of the issue: elements of the left context, matched backward
    // from the trigger, and of an optional group of the right context
    const QByteArray issue = "A:W (^B){0-n} B *{0-n} X (^B){0-n} B *{0-n}:"
        "*{0-n} B (*{0-n} C)? *{0-n} D";
    const std::vector<std::pair<QByteArray, QByteArray>> issueRoles = {
        {"a", "trigger"}, {"b", "left.3"}, {"c", "left.7"}, {"d", "right.2"},
        {"e", "right.3.2"}, {"f", "right.5"}};
    result = events("W bla B bla X bla B bla A bla B bla C bla D", issue,
                    issueRoles, "=>");
    QCOMPARE(position(result, "a"), std::string("25"));
    QCOMPARE(position(result, "b"), std::string("7"));
    QCOMPARE(position(result, "c"), std::string("19"));
    QCOMPARE(position(result, "d"), std::string("31"));
    QCOMPARE(position(result, "e"), std::string("37"));
    QCOMPARE(position(result, "f"), std::string("43"));
    // without the optional C, the rule matches without e
    result = events("W bla B bla X bla B bla A bla B bla bla D", issue,
                    issueRoles, "=>");
    QCOMPARE(position(result, "b"), std::string("7"));
    QCOMPARE(position(result, "c"), std::string("19"));
    QCOMPARE(position(result, "d"), std::string("31"));
    QCOMPARE(position(result, "e"), std::string());
    QCOMPARE(position(result, "f"), std::string("41"));

    // A rule whose actions all have an element argument: the elements are
    // added to the current template, that the logger shows
    auto file = writeFile(dir, "elements.rules",
        "set encoding=utf8\nusing groups RulesEvent\n"
        "A::*{0-n} B:RulesEvent.EVENT:\n"
        "=>AddTemplateElement(right.2,\"b,RulesEvent.ARG\")\n");
    auto bin = dir.filePath("elements.bin").toStdString();
    QVERIFY2(lima.compileRules("ud-eng", file, bin), lima.errorMessage.c_str());
    QVERIFY2(lima.loadRecognizerRules("ud-eng", "RulesEventRules", bin),
             lima.errorMessage.c_str());
    result = lima.analyzeText("A bla B", "ud-eng", "deepud-events");
    QCOMPARE(position(result, "b"), std::string("7"));

    // #72: two elements for a role of cardinality 1 (the default, without
    // template definition): the first one is kept, the second one is ignored
    // with an error logged instead of silently
    result = events("A bla B", "A::*{0-n} B",
                    {{"a", "trigger"}, {"a", "right.2"}}, "=>");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QCOMPARE(position(result, "a"), std::string("1"));
    size_t nbA = 0;
    for (auto pos = result.find("role=\"a\""); pos != std::string::npos;
         pos = result.find("role=\"a\"", pos + 1))
        ++nbA;
    QCOMPARE(nbA, size_t(1));
}

// Issue #23: a constraint on an absent optional element is ignored. The
// element of a binary constraint matched first stores its vertex, the other
// one compares with it: when the first one was an absent optional element,
// the comparison failed, so the rule did not match. NoSpaceWith holds for two
// adjacent tokens.
void LimaAnalyzerTest0::test_rules_absent_optional_constraint() {
    LimaAnalyzer lima("ud-eng", "deepud", "", "", "", "udlang:eng-UD_English-MERGE");
    if (lima.error || lima.analyzeText("Python.").empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    lima.error = false;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto rules = writeFile(dir, "optional.rules",
        "set encoding=utf8\nusing groups RulesOptional\n"
        "set defaultAction=>CreateSpecificEntity()\n"
        // right context: the optional element is matched first
        "yak::$PUNCT? dog:RulesOptional.RIGHT:\n"
        "+NoSpaceWith(right.1,right.2)\n"
        // left context, matched from the trigger: the optional element too
        "emu:dog $PUNCT?::RulesOptional.LEFT:\n"
        "+NoSpaceWith(left.1,left.2)\n"
        // the optional element is matched, then the path fails: the path
        // without it must not compare with the vertex it stored
        "gnu::$PUNCT? $PUNCT:RulesOptional.STALE:\n"
        "+NoSpaceWith(right.1,right.2)\n");
    auto bin = dir.filePath("optional.bin").toStdString();
    QVERIFY(lima.addEntityType("RulesOptional", "RIGHT"));
    QVERIFY(lima.addEntityType("RulesOptional", "LEFT"));
    QVERIFY(lima.addEntityType("RulesOptional", "STALE"));
    QVERIFY2(lima.compileRules("ud-eng", rules, bin), lima.errorMessage.c_str());
    QVERIFY(lima.addResource("ud-eng", R"({"name": "RulesOptionalMicros",
        "class": "SpecificEntitiesMicros", "RulesOptional.RIGHT": ["PROPN"],
        "RulesOptional.LEFT": ["PROPN"], "RulesOptional.STALE": ["PROPN"]})"));
    QVERIFY(lima.addResource("ud-eng", R"({"name": "RulesOptionalRules",
        "class": "AutomatonRecognizer", "rules": ""})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RulesOptionalRecognition",
        "class": "ApplyRecognizer", "automaton": "RulesOptionalRules",
        "applyOnGraph": "PosGraph", "useSentenceBounds": "no"})"));
    QVERIFY(lima.addProcessUnit("ud-eng", R"({"name": "RulesOptionalPipeline",
        "class": "ProcessUnitPipeline", "processUnitSequence": ["RnnTokenizer",
        "RnnTokensAnalyzer", "RnnDependencyParser", "RulesOptionalRecognition",
        "conllDumper"]})"));
    QVERIFY2(lima.addPipeline("deepud-optional", "ud-eng", "RulesOptionalPipeline"),
             lima.errorMessage.c_str());
    QVERIFY2(lima.loadRecognizerRules("ud-eng", "RulesOptionalRules", bin),
             lima.errorMessage.c_str());

    auto found = [&lima](const std::string& text, const std::string& type) {
        auto result = lima.analyzeText(text, "ud-eng", "deepud-optional");
        return std::make_pair(
            result.find("RulesOptional." + type) != std::string::npos, result);
    };
    // text, entity type, expected: absent (ignored constraint), present and
    // satisfied, present and not satisfied (the element is not matched, and
    // without it the rule does not match either)
    const std::vector<std::tuple<std::string, std::string, bool>> cases = {
        {"A yak dog runs.", "RIGHT", true},
        {"A yak (dog runs.", "RIGHT", true},
        {"A yak ( dog runs.", "RIGHT", false},
        {"A dog emu runs.", "LEFT", true},
        {"A dog( emu runs.", "LEFT", true},
        {"A dog ( emu runs.", "LEFT", false},
        {"A gnu ( ) runs.", "STALE", true},
    };
    for (const auto& [text, type, expected] : cases) {
        auto [isFound, result] = found(text, type);
        QVERIFY2(!lima.error, lima.errorMessage.c_str());
        QVERIFY2(isFound == expected,
                 (text + (expected ? ": no " : ": unexpected ") + type
                  + " entity\n" + result).c_str());
    }
}

// CoNLL-U input for the deepud-pretok pipelines: one sentence by list of
// tokens, the tokenization does not depend on the tokenizer model
static std::string pretokenized(const std::vector<std::vector<std::string>>& sentences)
{
    std::string conllu;
    for (const auto& sentence: sentences) {
        int i = 0;
        for (const auto& token: sentence)
            conllu += std::to_string(++i) + "\t" + token + "\t_\t_\t_\t_\t_\t_\t_\t_\n";
        conllu += "\n";
    }
    return conllu;
}

static bool hasNumValue(const std::string& result, const std::string& value)
{
    return result.find("NE-numvalue=" + value + "|") != std::string::npos;
}

// #258: no token has the NE-value feature twice in its MISC column
static bool hasDuplicatedValue(const std::string& result)
{
    std::istringstream lines(result);
    std::string line;
    while (std::getline(lines, line)) {
        auto first = line.find("NE-value=");
        if (first != std::string::npos
            && line.find("NE-value=", first + 1) != std::string::npos)
            return true;
    }
    return false;
}

// Issue #57: numbers in groups of three digits and real numbers
void LimaAnalyzerTest0::test_numex_real_numbers_eng() {
    LimaAnalyzer lima("ud-eng", "deepud-pretok", "", "", "", "udlang:eng-UD_English-MERGE");
    if (lima.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    auto result = lima.analyzeText(pretokenized({
        {"The", "prices", "are", "123", "45.6", ".", "12", "345.6", "dollars", "."},
        {"It", "costs", "1", "234", "567.89", "dollars", "."},
        {"It", "has", "12", "345", "678", "people", "."},
        {"It", "costs", "1,234.56", "or", "1,234", "dollars", "."},
        {"Pi", "is", "3.141", "."},
        {"It", "has", "1,234", ",", "567", "people", "."},
        // ("1 999" alone is a date in English)
        {"It", "has", "345", "999", "people", "."},
        {"It", "has", "1,234", ",", "999", "or", "1,234", ",", "5", "people", "."},
        {"It", "has", "12", "3456.7", "people", "."}}), "ud-eng", "deepud-pretok");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(hasNumValue(result, "123"), result.c_str());
    QVERIFY2(hasNumValue(result, "45.6"), result.c_str());
    QVERIFY2(hasNumValue(result, "12345.6"), result.c_str());
    QVERIFY2(hasNumValue(result, "1234567.89"), result.c_str());
    QVERIFY2(hasNumValue(result, "12345678"), result.c_str());
    QVERIFY2(hasNumValue(result, "1234.56"), result.c_str());
    // a comma followed by three digits is a group separator in English…
    QVERIFY2(hasNumValue(result, "1234"), result.c_str());
    // … and a dot followed by three digits, the decimal separator
    QVERIFY2(hasNumValue(result, "3.141"), result.c_str());
    // the group separator can be a token of its own
    QVERIFY2(hasNumValue(result, "1234567"), result.c_str());
    // a group can be 999
    QVERIFY2(hasNumValue(result, "345999"), result.c_str());
    QVERIFY2(hasNumValue(result, "1234999"), result.c_str());
    // a group has three digits
    QVERIFY2(!hasNumValue(result, "12345"), result.c_str());
    QVERIFY2(!hasNumValue(result, "3468.7"), result.c_str());
    // 123 and 45.6 are two numbers
    QVERIFY2(!hasNumValue(result, "168.6"), result.c_str());
    QVERIFY2(!hasDuplicatedValue(result), result.c_str());
}

void LimaAnalyzerTest0::test_numex_real_numbers_raw_eng() {
    LimaAnalyzer lima("ud-eng", "deepud", "", "", "", "udlang:eng-UD_English-MERGE");
    if (lima.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    // the numeric status of the tokens of the deep tokenizer
    auto result = lima.analyzeText("It costs 45.6 dollars.", "ud-eng", "deepud");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(hasNumValue(result, "45.6"), result.c_str());
}

void LimaAnalyzerTest0::test_numex_real_numbers_fra() {
    LimaAnalyzer lima("ud-fra", "deepud-pretok", "", "", "", "udlang:fra-UD_French-MERGE");
    if (lima.error)
        QSKIP("fra-UD_French-MERGE model not available in this environment");
    auto result = lima.analyzeText(pretokenized({
        {"Il", "a", "123", "45,6", ".", "12", "345,6", "euros", "."},
        {"Il", "a", "1", "234", "567,89", "euros", "."},
        {"Il", "a", "1", "000", "ou", "2", "000", "000", "euros", "."},
        {"Pi", "vaut", "3,141", "."},
        {"En", "2017", "345,6", "tonnes", "."},
        {"Il", "a", "338.967", ",", "50", "euros", "."},
        {"Il", "a", "1", "999", "euros", "."},
        {"Les", "versions", "2.5", ",", "3", "et", "4", "."},
        {"Il", "a", "1", "23,456", "kg", "."}}), "ud-fra", "deepud-pretok");
    if (result.empty())
        QSKIP("fra-UD_French-MERGE model not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(hasNumValue(result, "123"), result.c_str());
    QVERIFY2(hasNumValue(result, "45.6"), result.c_str());
    QVERIFY2(hasNumValue(result, "12345.6"), result.c_str());
    QVERIFY2(hasNumValue(result, "1234567.89"), result.c_str());
    QVERIFY2(hasNumValue(result, "1000"), result.c_str());
    QVERIFY2(hasNumValue(result, "2000000"), result.c_str());
    // a comma followed by three digits is the decimal separator in French
    QVERIFY2(hasNumValue(result, "3.141"), result.c_str());
    // mixed notation, with the decimal separator as a token of its own
    QVERIFY2(hasNumValue(result, "338967.5"), result.c_str());
    // a group can be 999
    QVERIFY2(hasNumValue(result, "1999"), result.c_str());
    // not one number
    QVERIFY2(!hasNumValue(result, "25.3"), result.c_str());
    QVERIFY2(!hasNumValue(result, "24.456"), result.c_str());
    // a group follows a number of at most three digits
    QVERIFY2(!hasNumValue(result, "2017345.6"), result.c_str());
    QVERIFY2(!hasNumValue(result, "168.6"), result.c_str());
    QVERIFY2(!hasDuplicatedValue(result), result.c_str());
}

// Issue #256: multipliers after digits and spelled out numbers, whose UD
// lemmas are not their values
void LimaAnalyzerTest0::test_numex_number_words_eng() {
    LimaAnalyzer lima("ud-eng", "deepud-pretok", "", "", "", "udlang:eng-UD_English-MERGE");
    if (lima.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    auto result = lima.analyzeText(pretokenized({
        {"It", "costs", "3", "million", "dollars", "."},
        {"It", "costs", "2.5", "billion", "dollars", "."},
        {"It", "costs", "three", "hundred", "thousand", "dollars", "."},
        {"It", "has", "two", "hundred", "and", "five", "people", "."},
        // #257: words without multiplier nor conjunction, hyphenated words
        {"It", "has", "twenty", "seven", "people", "."},
        {"It", "has", "twenty-one", "people", "."},
        {"It", "costs", "ninety-nine", "thousand", "dollars", "."}}), "ud-eng", "deepud-pretok");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(hasNumValue(result, "3000000"), result.c_str());
    QVERIFY2(hasNumValue(result, "2500000000"), result.c_str());
    QVERIFY2(hasNumValue(result, "300000"), result.c_str());
    QVERIFY2(hasNumValue(result, "205"), result.c_str());
    QVERIFY2(hasNumValue(result, "27"), result.c_str());
    QVERIFY2(hasNumValue(result, "21"), result.c_str());
    QVERIFY2(hasNumValue(result, "99000"), result.c_str());
    QVERIFY2(!hasNumValue(result, "0"), result.c_str());
}

void LimaAnalyzerTest0::test_numex_number_words_fra() {
    LimaAnalyzer lima("ud-fra", "deepud-pretok", "", "", "", "udlang:fra-UD_French-MERGE");
    if (lima.error)
        QSKIP("fra-UD_French-MERGE model not available in this environment");
    auto result = lima.analyzeText(pretokenized({
        {"Il", "a", "12", "345", "millions", "d'", "euros", "."},
        {"Il", "a", "3", "milliards", "."},
        {"Il", "a", "trois", "cents", "mille", "euros", "."},
        {"Il", "a", "deux", "cent", "cinq", "ans", "."},
        // #257: words without multiplier nor conjunction, hyphenated words
        {"Il", "a", "vingt", "deux", "ans", "."},
        {"Il", "a", "soixante", "dix", "sept", "ans", "."},
        {"Il", "a", "quatre-vingt-dix-neuf", "ans", "."},
        {"Il", "a", "vingt-et-un", "ans", "."},
        {"Il", "a", "trente-deux", "mille", "euros", "."},
        {"Il", "a", "quatre-vingts", "ans", "."},
        // #279: the conjunction of vingt et un, soixante et onze
        {"Il", "a", "trente", "et", "un", "ans", "."},
        {"Il", "a", "soixante", "et", "onze", "ans", "."},
        {"Il", "a", "quarante", "et", "une", "années", "."},
        {"Il", "a", "vingt", "et", "un", "mille", "euros", "."}}), "ud-fra", "deepud-pretok");
    if (result.empty())
        QSKIP("fra-UD_French-MERGE model not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(hasNumValue(result, "12345000000"), result.c_str());
    QVERIFY2(hasNumValue(result, "3000000000"), result.c_str());
    QVERIFY2(hasNumValue(result, "300000"), result.c_str());
    QVERIFY2(hasNumValue(result, "205"), result.c_str());
    QVERIFY2(hasNumValue(result, "22"), result.c_str());
    QVERIFY2(hasNumValue(result, "77"), result.c_str());
    QVERIFY2(hasNumValue(result, "99"), result.c_str());
    QVERIFY2(hasNumValue(result, "21"), result.c_str());
    QVERIFY2(hasNumValue(result, "32000"), result.c_str());
    QVERIFY2(hasNumValue(result, "80"), result.c_str());
    QVERIFY2(hasNumValue(result, "31"), result.c_str());
    QVERIFY2(hasNumValue(result, "71"), result.c_str());
    QVERIFY2(hasNumValue(result, "41"), result.c_str());
    QVERIFY2(hasNumValue(result, "21000"), result.c_str());
    // not split into "trente" and "un ans"
    QVERIFY2(!hasNumValue(result, "1"), result.c_str());
    QVERIFY2(!hasNumValue(result, "30"), result.c_str());
    QVERIFY2(!hasNumValue(result, "0"), result.c_str());
    // the multipliers are not units
    QVERIFY2(result.find("NE-unit=millions") == std::string::npos, result.c_str());
    QVERIFY2(result.find("NE-unit=milliards") == std::string::npos, result.c_str());
}

// The token lines (ID, FORM and HEAD) of each sentence of a CoNLL-U result
static std::vector<std::vector<std::string>> conllSentences(const std::string& result)
{
    std::vector<std::vector<std::string>> sentences;
    std::istringstream lines(result);
    std::string line;
    bool inSentence = false;
    while (std::getline(lines, line)) {
        if (line.empty())
            inSentence = false;
        if (line.empty() || line[0] == '#')
            continue;
        if (!inSentence) {
            sentences.emplace_back();
            inSentence = true;
        }
        std::istringstream fields(line);
        std::string id, form, lemma, upos, xpos, feats, head;
        std::getline(fields, id, '\t');
        std::getline(fields, form, '\t');
        std::getline(fields, lemma, '\t');
        std::getline(fields, upos, '\t');
        std::getline(fields, xpos, '\t');
        std::getline(fields, feats, '\t');
        std::getline(fields, head, '\t');
        sentences.back().push_back(id + " " + form + " " + head);
    }
    return sentences;
}

// #259: a sentence ending on the last token of an entity, replaced by the
// entity vertex in the PosGraph, did not end there in the CoNLL-U output: it
// took the tokens of the next sentence
void LimaAnalyzerTest0::test_conll_sentence_ending_in_entity() {
    LimaAnalyzer lima("ud-fra", "deepud-pretok", "", "", "", "udlang:fra-UD_French-MERGE");
    if (lima.error)
        QSKIP("fra-UD_French-MERGE model not available in this environment");
    auto result = lima.analyzeText(pretokenized({
        {"Il", "a", "1", "234", "567,89", "euros"},
        {"Il", "dort", "."}}), "ud-fra", "deepud-pretok");
    if (result.empty())
        QSKIP("fra-UD_French-MERGE model not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(hasNumValue(result, "1234567.89"), result.c_str());
    auto sentences = conllSentences(result);
    QVERIFY2(sentences.size() == 2, result.c_str());
    QVERIFY2(sentences[0].size() == 6, result.c_str());
    QCOMPARE(sentences[0][5].substr(0, 8), std::string("6 euros "));
    // the second sentence is numbered from 1, its heads included
    QCOMPARE(sentences[1], (std::vector<std::string>{"1 Il 2", "2 dort 0", "3 . 2"}));
}

// #339: a token matched but not kept by a rule ([-?] in "two - year") inside
// an entity is dumped, as a token of the entity: no input token is lost
void LimaAnalyzerTest0::test_entity_keeps_skipped_tokens() {
    LimaAnalyzer lima("ud-eng", "deepud-pretok", "", "", "", "udlang:eng-UD_English-MERGE");
    if (lima.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    const std::vector<std::string> tokens{
        "She", "tried", "to", "kill", "her", "two", "-", "year", "-", "old", "son", "."};
    auto result = lima.analyzeText(pretokenized({tokens}), "ud-eng", "deepud-pretok");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    std::vector<std::string> forms;
    std::vector<std::string> misc;
    std::istringstream lines(result);
    std::string line;
    while (std::getline(lines, line)) {
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> columns;
        std::istringstream fields(line);
        std::string field;
        while (std::getline(fields, field, '\t'))
            columns.push_back(field);
        if (columns.size() != 10)
            continue;
        forms.push_back(columns[1]);
        misc.push_back(columns[9]);
    }
    QVERIFY2(forms == tokens, result.c_str());
    // two - year: the first "-" is inside the NUMEX entity, the second is not
    QVERIFY2(misc[5].find("NE=B-Numex.NUMEX") == 0, result.c_str());
    QVERIFY2(misc[6].find("NE=I-Numex.NUMEX") == 0, result.c_str());
    QVERIFY2(misc[7].find("NE=I-Numex.NUMEX") == 0, result.c_str());
    QVERIFY2(misc[8].find("NE=") == std::string::npos, result.c_str());
}

// The "# text" lines of the pretok pipelines are the tokens of the sentence
// joined by spaces, and the positions count from 1 as for raw text: the
// CoNLL-U input is replaced by the text of its tokens
void LimaAnalyzerTest0::test_pretok_sentence_text() {
    LimaAnalyzer lima("ud-eng", "deepud-pretok", "", "", "", "udlang:eng-UD_English-MERGE");
    if (lima.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    auto result = lima.analyzeText(pretokenized({
        {"He", "paid", "5", "dollars"},
        {"Barack", "Obama", "visited", "Paris", "."}}), "ud-eng", "deepud-pretok");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    QVERIFY2(result.find("# text = He paid 5 dollars\n") != std::string::npos,
             result.c_str());
    QVERIFY2(result.find("# text = Barack Obama visited Paris .\n") != std::string::npos,
             result.c_str());
    QVERIFY2(result.find("\tHe\t") != std::string::npos
             && result.find("Pos=1|Len=2") != std::string::npos, result.c_str());
}

// An entity does not cross a sentence boundary of the input: the person rule
// matched "Candy Apple Meat" over two sentences, which moved "Meat" into the
// first one and left the head of "Meat" in the second (the "not found in
// segmentation mapping" errors)
void LimaAnalyzerTest0::test_entity_does_not_cross_sentences() {
    LimaAnalyzer lima("ud-eng", "deepud-pretok", "", "", "", "udlang:eng-UD_English-MERGE");
    if (lima.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    auto result = lima.analyzeText(pretokenized({
        {"Candy", "Apple"},
        {"Meat", "Kabob"}}), "ud-eng", "deepud-pretok");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    auto sentences = conllSentences(result);
    QVERIFY2(sentences.size() == 2, result.c_str());
    QVERIFY2(sentences[0].size() == 2, result.c_str());
    QVERIFY2(sentences[1].size() == 2, result.c_str());
    QVERIFY2(sentences[1][0].substr(0, 7) == "1 Meat ", result.c_str());
}

namespace
{
/** Writes text to dir/path, creating its directories */
bool writeResource(const QTemporaryDir& dir, const QString& path, const QByteArray& text)
{
  QFileInfo info(dir.filePath(path));
  if (!QDir().mkpath(info.absolutePath()))
    return false;
  QFile file(info.absoluteFilePath());
  if (!file.open(QIODevice::WriteOnly))
    return false;
  return file.write(text) == text.size();
}
}

// The ModEx rules of ner-fusion add the types the neural model lacks but do
// not re-type its entities (#333): without that, the date rules made the
// planet Mars a month and the number rules made 7 World Trade Center a NUMBER
void LimaAnalyzerTest0::test_ner_fusion_keeps_neural_entities() {
    LimaAnalyzer lima("ud-fra", "ner-fusion", "", "", "", "udlang:fra-UD_French-MERGE");
    if (lima.error)
        QSKIP("fra-UD_French-MERGE or ner-fra models not available in this environment");
    auto result = lima.analyzeText(
        "La sonde a atteint la planète Mars en 2021. "
        "Le 7 World Trade Center a été reconstruit.", "ud-fra", "ner-fusion");
    if (result.find("NE=B-Location") == std::string::npos)
        QSKIP("fra-UD_French-MERGE or ner-fra models not available in this environment");
    QVERIFY2(!lima.error, lima.errorMessage.c_str());
    // the entity type of the first token with this form (the NE= item of its
    // MISC column, without B- or I-: whether the model makes "la planète
    // Mars" one entity or two may change with the CPU's floating point)
    auto entityOf = [&result](const std::string& form) {
        std::istringstream lines(result);
        std::string line;
        while (std::getline(lines, line)) {
            if (line.find("\t" + form + "\t") == std::string::npos)
                continue;
            auto pos = line.find("NE=");
            if (pos == std::string::npos)
                return std::string("O");
            pos += 3;
            if (line.compare(pos, 2, "B-") == 0 || line.compare(pos, 2, "I-") == 0)
                pos += 2;
            return line.substr(pos, line.find('|', pos) - pos);
        }
        return std::string("not found");
    };
    // neither re-typed (Mars: a month) nor cut (7: a number) by the rules
    QCOMPARE(entityOf("Mars"), std::string("Location.LOCATION"));
    QCOMPARE(entityOf("7"), std::string("Location.LOCATION"));
    QCOMPARE(entityOf("Center"), std::string("Location.LOCATION"));
    // the rules still add the dates
    QCOMPARE(entityOf("2021"), std::string("DateTime.DATE"));
}

// RnnNER loads the first model of its model_prefix list found: the optional
// non-commercial ner-<lang>-nc.pt (lima_models.py -i ner-nc-<lang>) before
// ner-<lang>.pt, with the .cfg of the model it loads. The stand-in -nc model
// is the French one, whose .cfg maps PER to Location
void LimaAnalyzerTest0::test_ner_nc_model_first() {
    auto paths = qEnvironmentVariable("LIMA_RESOURCES").split(':', Qt::SkipEmptyParts);
    paths << QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
             + "/lima/resources";
    QString installed;
    for (const auto& path: paths)
    {
        if (QFileInfo::exists(path + "/RnnNER/ud/ner-fra.pt"))
        {
            installed = path + "/RnnNER/ud/ner-fra.pt";
            break;
        }
    }
    if (installed.isEmpty())
        QSKIP("no RnnNER/ud/ner-fra.pt installed");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(QDir().mkpath(dir.filePath("RnnNER/ud")));
    QVERIFY(QFile::copy(installed, dir.filePath("RnnNER/ud/ner-fra-nc.pt")));
    QVERIFY(writeResource(dir, "RnnNER/ud/ner-fra-nc.cfg", "PER:Location.LOCATION\n"));

    LimaAnalyzer analyzer("ud-fra", "ner-deep", "", "", dir.path().toStdString(),
                          "udlang:fra-UD_French-MERGE");
    if (analyzer.error)
        QSKIP("fra-UD_French-MERGE model not available in this environment");
    auto result = analyzer.analyzeText("Emmanuel Macron a visité Lyon.", "ud-fra", "ner-deep");
    if (result.empty())
        QSKIP("fra-UD_French-MERGE model not available in this environment");
    QVERIFY2(!analyzer.error, analyzer.errorMessage.c_str());
    QVERIFY2(result.find("\tMacron\t") != std::string::npos
             && result.find("NE=I-Location.LOCATION") != std::string::npos, result.c_str());
    QVERIFY2(result.find("Person.PERSON") == std::string::npos, result.c_str());
}

// User lemma dictionaries (#274): RnnLemmatizer/ud/user/<language>/*.dic of
// a resources directory, checked before the model, the exact UPOS and
// features first, then the UPOS, then the form; a later file wins
void LimaAnalyzerTest0::test_user_lemma_dictionaries() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(writeResource(dir, "RnnLemmatizer/ud/user/eng/a.dic",
        "# user lemmas\n"
        "texts\tNOUN Number=Plur\ttext-exact\n"
        "texts\tNOUN\ttext-upos\n"
        "texts\t_\ttext-form\n"
        "analyzes\tNOUN\tanalyze-noun\n"
        "analyzes\tVERB\tanalyze-verb\n"
        "Python\t_\tpython-a\n"
        "Python\tNOTAUPOS\tskipped\n"
        "not a valid line\n"));
    QVERIFY(writeResource(dir, "RnnLemmatizer/ud/user/eng/b.dic",
        "Python\t_\tpython-b\n"));
    // Another language's files are not loaded
    QVERIFY(writeResource(dir, "RnnLemmatizer/ud/user/fra/a.dic",
        "texts\t_\ttext-fra\n"));

    LimaAnalyzer analyzer("ud-eng", "deepud", "", "", dir.path().toStdString(),
                          "udlang:eng-UD_English-MERGE");
    if (analyzer.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    auto result = analyzer.analyzeText("Python analyzes texts.");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY2(!analyzer.error, analyzer.errorMessage.c_str());
    QVERIFY2(result.find("\ttexts\ttext-exact\tNOUN\t") != std::string::npos, result.c_str());
    QVERIFY2(result.find("\tanalyzes\tanalyze-verb\tVERB\t") != std::string::npos, result.c_str());
    QVERIFY2(result.find("\tPython\tpython-b\t") != std::string::npos, result.c_str());
}

// A user multiword token (#274) is expanded though the segmenter of the
// English MERGE model, trained with multiword tokens, does not flag it
void LimaAnalyzerTest0::test_user_mwt_dictionary() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(writeResource(dir, "RnnTokenizer/ud/user/eng/test.mwt",
        "foobar\t1\tfoo\tbar\n"));

    LimaAnalyzer analyzer("ud-eng", "deepud", "", "", dir.path().toStdString(),
                          "udlang:eng-UD_English-MERGE");
    if (analyzer.error)
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    auto result = analyzer.analyzeText("Python likes foobar.");
    if (result.empty())
        QSKIP("eng-UD_English-MERGE model not available in this environment");
    QVERIFY2(!analyzer.error, analyzer.errorMessage.c_str());
    QVERIFY2(result.find("\n3-4\tfoobar\t") != std::string::npos, result.c_str());
    QVERIFY2(result.find("\n3\tfoo\t") != std::string::npos, result.c_str());
    QVERIFY2(result.find("\n4\tbar\t") != std::string::npos, result.c_str());
}

QTEST_GUILESS_MAIN(LimaAnalyzerTest0)
