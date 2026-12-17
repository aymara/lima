// Copyright 2026 CEA LIST
// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// Unit tests for the structured decoding of the tagger (Viterbi on IOB2
// transitions, Op_BiLSTM_Dense_ArgMax::viterbi): no invalid IOB2 sequence,
// the same result as the argmax when it is valid, and a restart at the
// sentence ends.

#include <iostream>
#include <vector>

#include <Eigen/Dense>

#include "deeplima/eigen_wrp/bilstm_and_dense.h"

typedef deeplima::eigen_impl::Op_BiLSTM_Dense_ArgMax<Eigen::MatrixXf, Eigen::VectorXf, float> op_t;
typedef op_t::params_t params_t;

static int g_failures = 0;

#define CHECK(cond, msg)                                        \
  do {                                                          \
    if (!(cond)) {                                              \
      std::cerr << "FAIL: " << (msg) << std::endl;              \
      ++g_failures;                                             \
    }                                                           \
  } while (0)

// Classes: 0 O, 1 B-PER, 2 I-PER, 3 B-LOC, 4 I-LOC
static void iob2(Eigen::MatrixXf& transitions, Eigen::VectorXf& start, Eigen::VectorXf& end)
{
  const float f = params_t::kForbidden;
  transitions = Eigen::MatrixXf::Zero(5, 5);
  start = Eigen::VectorXf::Zero(5);
  end = Eigen::VectorXf::Zero(5);
  start(2) = start(4) = f;
  for (int from : {0, 3, 4}) transitions(from, 2) = f;   // I-PER after B-PER or I-PER only
  for (int from : {0, 1, 2}) transitions(from, 4) = f;   // I-LOC after B-LOC or I-LOC only
}

// One column of scores by position, the given class far ahead of the others
static Eigen::MatrixXf scores(const std::vector<int>& best, const std::vector<int>& second = {})
{
  Eigen::MatrixXf s = Eigen::MatrixXf::Constant(5, best.size(), -5.f);
  for (size_t i = 0; i < best.size(); i++)
  {
    s(best[i], i) = 5.f;
    if (i < second.size() && second[i] >= 0) s(second[i], i) = 4.f;
  }
  return s;
}

static std::vector<Eigen::Index> decode(const Eigen::MatrixXf& s, const uint8_t* sentence_end = nullptr)
{
  Eigen::MatrixXf t;
  Eigen::VectorXf start, end;
  iob2(t, start, end);
  std::vector<Eigen::Index> path;
  Eigen::Matrix<Eigen::Index, Eigen::Dynamic, Eigen::Dynamic> back;
  op_t::viterbi(s, t, start, end, sentence_end, path, back);
  return path;
}

int main()
{
  // A valid argmax is kept
  CHECK((decode(scores({1, 2, 0, 3, 4})) == std::vector<Eigen::Index>{1, 2, 0, 3, 4}), "valid sequence");

  // I-PER after O: the second best class of one of the two positions wins
  // (here B-PER for the I-PER)
  CHECK((decode(scores({0, 2, 2}, {-1, 1, -1})) == std::vector<Eigen::Index>{0, 1, 2}), "I-PER after O");

  // I-LOC after B-PER: one type for the whole entity
  auto p = decode(scores({1, 4}, {3, 2}));
  CHECK(((p == std::vector<Eigen::Index>{1, 2}) || (p == std::vector<Eigen::Index>{3, 4})), "I-LOC after B-PER");

  // An I- first is never chosen
  CHECK(decode(scores({2}, {1}))[0] == 1, "I-PER first");

  // A sentence end: the entity does not continue into the next sentence
  const uint8_t ends_last[] = {0, 0, 1};
  p = decode(scores({0, 1, 2}, {-1, -1, 1}), ends_last);
  CHECK((p == std::vector<Eigen::Index>{0, 1, 2}), "entity inside a sentence");
  const uint8_t ends_middle[] = {0, 1, 0};
  p = decode(scores({0, 1, 2}, {-1, -1, 1}), ends_middle);
  CHECK((p == std::vector<Eigen::Index>{0, 1, 1}), "entity cut at the sentence end");
  const uint8_t ends_first[] = {1, 0};
  p = decode(scores({1, 2}, {-1, 1}), ends_first);
  CHECK((p == std::vector<Eigen::Index>{1, 1}), "I-PER first in a new sentence");

  if (g_failures == 0) std::cout << "All tests passed" << std::endl;
  return g_failures == 0 ? 0 : 1;
}
