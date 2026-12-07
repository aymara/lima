// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include <QtCore/QTemporaryFile>
#include <QtCore/QRegularExpression>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "common/misc/Exceptions.h"
#include "common/Data/strwstrtools.h"
#include "common/AbstractFactoryPattern/SimpleFactory.h"
#include "common/tools/FileUtils.h"
#include "common/MediaticData/mediaticData.h"
#include "common/time/timeUtilsController.h"

#include "linguisticProcessing/core/LinguisticResources/LinguisticResources.h"
#include "linguisticProcessing/common/linguisticData/LimaStringText.h"
#include "linguisticProcessing/core/LinguisticAnalysisStructure/AnalysisGraph.h"
#include "linguisticProcessing/core/TextSegmentation/SegmentationData.h"
#include "linguisticProcessing/common/helpers/ConfigurationHelper.h"
#include "linguisticProcessing/common/helpers/DeepTokenizerBase.h"
#include "linguisticProcessing/common/helpers/LangCodeHelpers.h"
#include "linguisticProcessing/common/helpers/UserDictionaries.h"

#include "RnnTokenizer.h"
#include "AbbreviationRepair.h"

#include "deeplima/mwt_lexicon.h"
#include "deeplima/segmentation.h"
#include "deeplima/token_type.h"



#define DEBUG_THIS_FILE true

using namespace Lima::Common::XMLConfigurationFiles;
using namespace Lima::Common::PropertyCode;
using namespace Lima::Common::MediaticData;
using namespace Lima::Common::Misc;
using namespace Lima::LinguisticProcessing::LinguisticAnalysisStructure;

using namespace deeplima;

namespace Lima
{
namespace LinguisticProcessing
{
namespace DeepLimaUnits
{
namespace RnnTokenizer
{

static SimpleFactory<MediaProcessUnit, RnnTokenizer> rnntokenizerFactory(RNNTOKENIZER_CLASSID); // clazy:exclude=non-pod-global-static

#if defined(DEBUG_LP) && defined(DEBUG_THIS_FILE)
  #define LOG_MESSAGE(stream, msg) stream << msg;
  #define LOG_MESSAGE_WITH_PROLOG(stream, msg) TOKENIZERLOGINIT; LOG_MESSAGE(stream, msg);
#else
  #define LOG_MESSAGE(stream, msg) ;
  #define LOG_MESSAGE_WITH_PROLOG(stream, msg) ;
#endif

CONFIGURATIONHELPER_LOGGING_INIT(TOKENIZERLOGINIT);

class RnnTokenizerPrivate : public DeepTokenizerBase, public ConfigurationHelper
{
  friend RnnTokenizer;
public:
  RnnTokenizerPrivate();
  virtual ~RnnTokenizerPrivate();

  struct TPrimitiveToken
  {
    TPrimitiveToken() { }
    TPrimitiveToken(const QString& w,
                    int pos,
                    const QString& orig=QString())
        : wordText(w), originalText(orig), start(pos)
    { }

    QString wordText;
    QString originalText;
    int start;
  };

  void init(GroupConfigurationStructure& unitConfiguration);
  void tokenize(const QString& text, std::vector<std::vector<TPrimitiveToken>>& sentences);

protected:
  void append_new_word(std::vector< TPrimitiveToken >& current_sentence,
                       const QString& current_token,
                       int current_token_offset,
                       token_flags_t flags) const;
  void load_mwt_dictionary(const QString& file_name);

  MediaId m_language;
  FsaStringsPool* m_stringsPool;
  LinguisticGraphVertex m_currentVx;
  QString m_data;

  size_t m_max_seq_len;

  // Multiword tokens: surface -> syntactic words (French "du" -> "de", "le"),
  // from the dictionary and affix rules beside the model, <model>.pt.mwt
  deeplima::MwtLexicon m_mwt;
  // Expand only the tokens the segmenter flags as multiword, when its model
  // predicts them (trained with --mwt); otherwise, every dictionary match
  bool m_mwt_require_flag = false;
  // User multiword tokens (#274): expanded whatever the segmenter predicts
  deeplima::MwtLexicon m_user_mwt;

  // Abbreviations that never end a sentence ("Mr."), whose splits and
  // sentence breaks the segmenter gets wrong (aymara/lima#235), from
  // RnnTokenizer/ud/abbreviations-<language>.txt in the resources
  QSet<QString> m_abbreviations;

  // Parameters
  bool m_ignoreEOL;

  std::shared_ptr<segmentation::impl::SegmentationImpl> m_segm;

  std::function<void()> m_load_fn;
  bool m_loaded;
};

RnnTokenizerPrivate::RnnTokenizerPrivate() :
  ConfigurationHelper("RnnTokenizerPrivate", THIS_FILE_LOGGING_CATEGORY()),
  m_stringsPool(nullptr),
  m_currentVx(0),
  m_ignoreEOL(false),
  m_segm(nullptr),
  m_loaded(false)
{
}

RnnTokenizerPrivate::~RnnTokenizerPrivate()
{
}

RnnTokenizer::RnnTokenizer() :
  m_d(new RnnTokenizerPrivate())
{
}

RnnTokenizer::~RnnTokenizer()
{
  delete m_d;
}

void RnnTokenizer::init(
  GroupConfigurationStructure& unitConfiguration,
  Manager* manager)
{
  LOG_MESSAGE_WITH_PROLOG(LDEBUG, "RnnTokenizer::init");

  m_d->m_language = manager->getInitializationParameters().media;
  m_d->m_stringsPool = &MediaticData::changeable().stringsPool(m_d->m_language);

  m_d->init(unitConfiguration);
}

LimaStatusCode RnnTokenizer::process(AnalysisContent& analysis) const
{
  TimeUtils::updateCurrentTime();
  LOG_MESSAGE_WITH_PROLOG(LINFO, "start tokenizer process");
  TimeUtilsController RnnTokenizerProcessTime("RnnTokenizer");


  auto anagraph = std::make_shared<AnalysisGraph>("AnalysisGraph", m_d->m_language, true, true);
  analysis.setData("AnalysisGraph", anagraph);
  auto graph = anagraph->getGraph();
  m_d->m_currentVx = anagraph->firstVertex();
  // Get text from analysis
  auto originalText = std::dynamic_pointer_cast<LimaStringText>(analysis.getData("Text"));
  if (originalText == nullptr)
  {
      TOKENIZERLOGINIT;
      LERROR << "Can't Process RnnTokenizer: missing data 'Text'";
      return MISSING_DATA;
  }

  // Execute model on the text
  std::vector< std::vector< RnnTokenizerPrivate::TPrimitiveToken > > sentencesTokens;
  m_d->tokenize(*originalText, sentencesTokens);
    LOG_MESSAGE(LDEBUG, "      Number of token '" << sentencesTokens.size() << "'");

  // Insert the tokens in the graph and create sentence limits
  auto sb = std::make_shared<SegmentationData>("AnalysisGraph");
  analysis.setData(m_d->m_data.toStdString(), sb);

  // Remove the default 0 -> 1 edge before adding tokens
  remove_edge(anagraph->firstVertex(),
              anagraph->lastVertex(),
              *graph);
  LinguisticGraphVertex beginSentence = 0;

  // Insert the tokens in the graph and create sentence limits
  for (const auto& sentence: sentencesTokens)
  {
    if (sentence.size() < 1)
    {
      continue;
    }

    auto endSentence = std::numeric_limits< LinguisticGraphVertex >::max();
    for (const auto& token: sentence)
    {
      const auto& str = token.wordText;

      LOG_MESSAGE(LDEBUG, "      Adding token '" << str << "'");

      auto form = (*m_d->m_stringsPool)[str];
      Token *tToken = new Token(form, str, token.start+1, token.wordText.size());
      if (tToken == nullptr)
      {
        TOKENIZERLOGINIT;
        LERROR << "RnnFlowTokenizer::process: Can't allocate memory with \"new Token(...)\"";
        throw MemoryErrorException();
      }

      if (token.originalText.size() > 0)
      {
        // tranduced token
        // save original word as orthographic alternative
        auto orig = (*m_d->m_stringsPool)[token.originalText];
        tToken->addOrthographicAlternatives(orig);
      }

      m_d->computeDefaultStatus(*tToken);

      LOG_MESSAGE(LDEBUG, "      status is " << tToken->status().toString());

      // Adds on the path
      auto newVx = add_vertex(*graph);
      endSentence = newVx;
      put(vertex_token, *graph, newVx, tToken);
      put(vertex_data, *graph, newVx, new MorphoSyntacticData());
      add_edge(m_d->m_currentVx, newVx, *graph);
      m_d->m_currentVx = newVx;
    }

    LOG_MESSAGE(LDEBUG, "adding sentence" << beginSentence << endSentence);

    sb->add(Segment("sentence", beginSentence, endSentence, anagraph.get()));
    beginSentence = endSentence;
  }

  add_edge(m_d->m_currentVx, anagraph->lastVertex(), *graph);

  TimeUtils::logElapsedTime("RnnTokenizer");
  return SUCCESS_ID;
}

void RnnTokenizerPrivate::init(GroupConfigurationStructure& unitConfiguration)
{
  m_data = QString(getStringParameter(unitConfiguration, "data", 0, "SentenceBoundaries").c_str());
  auto model_prefix = QString::fromStdString(
    getStringParameter(unitConfiguration, "model_prefix",
                       ConfigurationHelper::REQUIRED | ConfigurationHelper::NOT_EMPTY));

  LOG_MESSAGE_WITH_PROLOG(LDEBUG, "RnnTokenizerPrivate::init" << model_prefix);

  auto lang_str = QString::fromStdString(MediaticData::single().media(m_language));
  auto resources_path = QString::fromStdString(MediaticData::single().getResourcesPath());
  auto model_name = model_prefix;
  std::string udlang;
  MediaticData::single().getOptionValue("udlang", udlang);
  LOG_MESSAGE(LDEBUG, "RnnTokenizerPrivate::init lang_str=" << lang_str << ", udlang=" << udlang);
  // fix_lang_codes sets udlang from the media (fra for ud-fra) when not given
  auto udlangGiven = !udlang.empty();

  if (!fix_lang_codes(lang_str, udlang))
  {
    LIMA_EXCEPTION_SELECT_LOGINIT(TOKENIZERLOGINIT,
      "RnnTokenizerPrivate::init: Can't parse language id " << udlang.c_str(),
      Lima::InvalidConfiguration);
  }

  model_name.replace(QString("$udlang"), QString::fromStdString(udlang));

  auto model_file_name = findFileInPaths(resources_path,
                                         QString::fromUtf8("/RnnTokenizer/%1/%2.pt")
                                           .arg(lang_str).arg(model_name));
  if (model_file_name.isEmpty())
  {
    auto message = QString("RnnTokenizerPrivate::init: tokenizer model file "
                           "RnnTokenizer/%1/%2.pt not found in %3")
                     .arg(lang_str, model_name, resources_path);
    if (!udlangGiven && model_prefix.contains("$udlang"))
    {
      message += " (no model selected: give it with the udlang option, "
                 "e.g. udlang:fra-UD_French-MERGE)";
    }
    else
    {
      message += " (install it with lima_models.py -i <language>)";
    }
    throw InvalidConfiguration(message.toStdString());
  }

  // As the deeplima command does: the dictionary beside the model itself
  if (QFileInfo::exists(model_file_name + ".mwt"))
  {
    load_mwt_dictionary(model_file_name + ".mwt");
  }

  // The language of the treebank, eng for eng-UD_English-EWT
  const auto language = QString::fromStdString(udlang.substr(0, udlang.find('-')));
  auto abbreviations_file_name = findFileInPaths(
    resources_path,
    QString::fromUtf8("/RnnTokenizer/%1/abbreviations-%2.txt").arg(lang_str, language));
  if (!abbreviations_file_name.isEmpty())
  {
    m_abbreviations = load_abbreviations(abbreviations_file_name);
    TOKENIZERLOGINIT;
    LINFO << "RnnTokenizerPrivate::init:" << m_abbreviations.size()
          << "abbreviations in" << abbreviations_file_name;
  }

  // User multiword tokens (#274): RnnTokenizer/ud/user/<language>/*.mwt in
  // the resources directories, then the userMwtDictionaries list
  QStringList missing;
  auto user_files = userDictionaryFiles(
      resources_path, QString::fromUtf8("RnnTokenizer/%1/user/%2").arg(lang_str, language),
      "mwt", unitConfiguration, "userMwtDictionaries", missing);
  if (!missing.isEmpty())
  {
    throw InvalidConfiguration(QString("RnnTokenizerPrivate::init: user multiword token "
                                       "dictionaries not found: %1").arg(missing.join(", ")).toStdString());
  }
  for (const auto& file: user_files)
  {
    try
    {
      auto n = m_user_mwt.load_user(file.toStdString());
      TOKENIZERLOGINIT;
      LINFO << "RnnTokenizerPrivate::init:" << n << "user multiword tokens in" << file;
    }
    catch (const std::exception& e)
    {
      throw InvalidConfiguration(QString("RnnTokenizerPrivate::init: %1").arg(e.what()).toStdString());
    }
  }

  // The segmenter is loaded once and reused by every text: it was created and
  // its model loaded again for each text (about 0.14 s per analysis), as long
  // as it stalled on a second text (aymara/lima#172)
  m_load_fn = [this, model_file_name]()
  {
    if (m_loaded)
    {
      return;
    }

    m_segm = std::make_shared<segmentation::impl::SegmentationImpl>();
    m_segm->load(model_file_name.toStdString());
    m_segm->init(1, 16*1024); // threads, buffer size per thread

    m_loaded = true;
  };

  // if (!isInitLazy())
  // {
  //   m_load_fn();
  // }
}

void RnnTokenizerPrivate::load_mwt_dictionary(const QString& file_name)
{
  // deeplima-mwt-dict's format, see deeplima/mwt_lexicon.h
  try
  {
    m_mwt.load(file_name.toStdString());
  }
  catch (const std::exception& e)
  {
    TOKENIZERLOGINIT;
    LERROR << "RnnTokenizerPrivate::load_mwt_dictionary:" << e.what();
    return;
  }
  TOKENIZERLOGINIT;
  LINFO << "RnnTokenizerPrivate::load_mwt_dictionary:" << m_mwt.size()
        << "multiword tokens and" << m_mwt.rules_size() << "affix rules"
        << (m_mwt.has_seq2seq() ? "and a seq2seq fallback" : "") << "in" << file_name;
}

void RnnTokenizerPrivate::append_new_word(std::vector< TPrimitiveToken >& current_sentence,
                                          const QString& current_token,
                                          int current_token_offset,
                                          token_flags_t flags) const
{
  // When the segmenter predicts multiword tokens, only the flagged ones are
  // expanded, from the dictionary then by the affix rules; otherwise, every
  // dictionary match (never by the rules)
  // The user's entries come first and do not need the flag.
  std::vector<std::string> words;
  const bool flagged = (flags & token_flags_t::multiword);
  const auto surface = current_token.toStdString();
  bool expanded = false;
  if (const auto* w = m_user_mwt.lookup(surface))
  {
    words = *w;
    expanded = true;
  }
  else
  {
    expanded = !(m_mwt_require_flag && !flagged)
               && m_mwt.expand(surface, words, m_mwt_require_flag);
  }
  if (!expanded || words.size() < 2)
  {
    current_sentence.push_back(TPrimitiveToken(current_token, current_token_offset));
  }
  else
  {
    // The first word carries the surface: ConllDumper writes the words as one
    // multiword token (N-M line). When the words spell the surface (English
    // "Apple's" -> "Apple" "'s"), each one gets its own position in it;
    // otherwise (French "du" -> "de" "le"), they share the surface's position
    QString concatenated;
    for (const auto& w : words)
    {
      concatenated += QString::fromStdString(w);
    }
    const bool spelled = (concatenated == current_token);
    int position = current_token_offset;
    size_t n = 0;
    for (const auto& w : words)
    {
      const auto word = QString::fromStdString(w);
      current_sentence.push_back(TPrimitiveToken(word, position,
                                                 (n++ == 0) ? current_token : QString()));
      if (spelled)
      {
        position += word.size();
      }
    }
  }
}

void RnnTokenizerPrivate::tokenize(const QString& text, std::vector<std::vector<TPrimitiveToken>>& sentences)
{
  m_load_fn();
  m_mwt_require_flag = m_segm->predicts_mwt();

  LOG_MESSAGE_WITH_PROLOG(LDEBUG, "RnnTokenizerPrivate::tokenize" << text.left(100));
  TimeUtils::updateCurrentTime();
  sentences.clear();
  sentences.reserve(text.size() / 15);

  std::vector< TPrimitiveToken > current_sentence;

  auto text_utf8 = text.toStdString();

  // Token positions, in the QString units of the text (LIMA's positions; the
  // token lengths are QString sizes too). deeplima gives, per token, the
  // number of UTF-8 bytes since the end of the previous one (m_offset: the
  // spaces before it) and its own byte length: the position was the previous
  // token's end, before its spaces were added, and in bytes, so that every
  // token after a space was one character early and every non-ASCII
  // character shifted the rest of the text (lima-python spans cut words).
  size_t byte_offset = 0;   // in text_utf8
  int char_offset = 0;      // in text
  auto advance = [&text_utf8, &byte_offset, &char_offset](size_t bytes)
  {
    const auto end = std::min(byte_offset + bytes, text_utf8.size());
    for (; byte_offset < end; ++byte_offset)
    {
      const auto b = static_cast<unsigned char>(text_utf8[byte_offset]);
      if ((b & 0xC0) != 0x80)
      {
        // A character's first byte; one beyond the BMP is two QChars
        char_offset += ((b & 0xF8) == 0xF0) ? 2 : 1;
      }
    }
  };

  m_segm->register_handler([this, &sentences, &current_sentence, &char_offset, &advance]
                          (const std::vector<segmentation::token_pos>& tokens,
                           uint32_t len)
  {
    for (size_t i = 0; i < len; i++)
    {
      const auto& tok = tokens[i];
      // An empty token may still carry an offset (the decoder splits long
      // gaps so that m_offset does not overflow)
      advance(tok.m_offset);
      if (0 == tok.m_len)
      {
        continue;
      }
      append_new_word(current_sentence, QString::fromUtf8(tok.m_pch, tok.m_len), char_offset,
                      tok.m_flags);
      advance(tok.m_len);
      if (tok.m_flags & token_flags_t::sentence_brk)
      {
        sentences.push_back(current_sentence);
        current_sentence.clear();
      }
    }
  });

  size_t bytes_consumed = 0;
  m_segm->parse_from_stream([&text_utf8, &bytes_consumed]
                         (uint8_t* buffer,
                         int32_t& read,
                         size_t max)
  {
    read = (text_utf8.size() - bytes_consumed) > max ? max : (text_utf8.size() - bytes_consumed);
    memcpy(buffer, text_utf8.c_str() + bytes_consumed, read);
    bytes_consumed += read;
    // Whether there is more to read. It was "more than one buffer left",
    // which stopped before the last, partial buffer of any text longer than
    // one buffer, and lost its end
    return bytes_consumed < text_utf8.size();
  });
  // The text may end without a sentence break on its last token: its last
  // sentence was dropped
  if (!current_sentence.empty())
  {
    sentences.push_back(current_sentence);
  }
  repair_abbreviations(sentences, m_abbreviations);

  LOG_MESSAGE(LINFO, "End of Tokenizer");
  TimeUtils::logElapsedTime("RnnTokenizerPrivate");
}

} // namespace RnnTokenizer
} // namespace DeepLimaUnits
} // namespace LinguisticProcessing
} // namespace Lima
