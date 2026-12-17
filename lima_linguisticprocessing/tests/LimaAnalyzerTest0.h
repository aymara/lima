// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef PROPERTYCODETEST0_H
#define PROPERTYCODETEST0_H

#include <QtTest/QTest>
#include <QProcess>
#include <QCoreApplication>
#include <QDebug>

class LimaAnalyzerTest0: public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();

  void test_unknownLanguage();
  void test_lang_no_prefix();
  void test_several_instances();
  void test_two_same_instances();
  void test_two_different_instances();
  // issue #237: a failed construction must not break the earlier analyzer of
  // the same language
  void test_failed_instance_keeps_earlier_one();
  void test_failed_instance_other_home_keeps_earlier_one();
  void test_analyzeText_lang_not_str();
  void test_analyzeText_lang_not_init();
  void test_analyzeText_pipeline_none_lang_ud();
  void test_analyzeText_pipeline_none_lang_eng();
  void test_analyzeText_init_with_lang_and_pipe();
  void test_analyzeText_pipeline_not_avail();

  // Regression tests for multi-byte UTF-8 token forms (RnnTokensAnalyzer must use
  // the UTF-8 byte length, not the character count, when building token_pos::m_len).
  void test_analyzeText_multibyte_single_char_token();
  void test_analyzeText_multibyte_forms_preserved();
  void test_analyzeText_multibyte_wide_chars();
  void test_analyzeText_token_positions();
  void test_analyzeText_independent_analyses();
  void test_analyzeText_second_text_relations();
  void test_analyzeText_multiword_tokens();
  void test_analyzeText_entity_before_multiword_token();
  void test_analyzeText_model_relation_missing_from_config();
  void test_compile_rules();
  void test_remove_pipeline_unit();
  void test_rules_entities();
  void test_rules_entity_features();
  void test_rules_event_template_elements();
  void test_rules_absent_optional_constraint();
  void test_numex_real_numbers_eng();
  void test_numex_real_numbers_raw_eng();
  void test_numex_real_numbers_fra();
  void test_numex_number_words_eng();
  void test_numex_number_words_fra();
  void test_conll_sentence_ending_in_entity();
  void test_entity_keeps_skipped_tokens();
  void test_pretok_sentence_text();
  void test_entity_does_not_cross_sentences();
  void test_ner_fusion_keeps_neural_entities();
  void test_ner_nc_model_first();
  void test_user_lemma_dictionaries();
  void test_user_mwt_dictionary();
  // void test_forged_pipeline();

private:
};

#endif // PROPERTYCODETEST0_H
