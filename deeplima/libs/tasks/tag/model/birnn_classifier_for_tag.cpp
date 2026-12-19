// Copyright 2021 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <tuple>
#include <set>

#include "birnn_classifier_for_tag.h"
#include "static_graph/dict.h"
#include "deeplima/utils/std_matrix.h"

using namespace std;
using namespace torch;
using torch::indexing::Slice;

using namespace deeplima::nets;

namespace deeplima
{
namespace tagging
{
namespace train
{

void BiRnnClassifierForNerImpl::load(serialize::InputArchive& archive)
{
  // The CRF parameters are registered before Module::load fills them
  c10::IValue crf;
  if (archive.try_read("crf_outputs", crf))
  {
    const c10::List<c10::IValue>& l = crf.toList();
    for (size_t i = 0; i < l.size(); i++)
    {
      m_class_names.push_back(l.get(i).toStringRef());
    }
    init_crf(true);
    m_class_names.clear();
  }

  BiRnnClassifierImpl::load(archive);

  assert(m_classes.size() == 0);

  c10::IValue v;
  if (archive.try_read("class_names", v))
  {
    if (!v.isList())
    {
      throw std::runtime_error("class names must be a list.");
    }

    const c10::List<c10::IValue>& l = v.toList();
    m_class_names.reserve(l.size());

    for (size_t i = 0; i < l.size(); i++)
    {
      if (!l.get(i).isString())
      {
        throw std::runtime_error("class names must be a list of strings.");
      }

      m_class_names.push_back(l.get(i).toStringRef());
    }
  }
  else
  {
    throw std::runtime_error("Can't load class names.");
  }

  if (archive.try_read("classes", v))
  {
    if (!v.isList())
    {
      throw std::runtime_error("classes must be a list.");
    }

    const c10::List<c10::IValue>& l = v.toList();
    m_classes.reserve(l.size());

    for (size_t i = 0; i < l.size(); i++)
    {
      if (!l.get(i).isList())
      {
        throw std::runtime_error("classes must be a list of lists of strings.");
      }

      auto d = std::make_shared<StringDict>();
      d->fromIValue(l.get(i));
      m_classes.push_back(d);
    }
  }
  else
  {
    throw std::runtime_error("Can't load classes.");
  }

  if (archive.try_read("embd_fn", v))
  {
    if (!v.isList())
    {
      throw std::runtime_error("embd_fn must be a list.");
    }

    const c10::List<c10::IValue>& l = v.toList();
    const c10::IValue& s = l.get(0);

    if (!s.isString())
    {
      throw std::runtime_error("embd_fm must be a list of strings.");
    }

    m_embd_fn = s.toStringRef();
  }
  else
  {
    throw std::runtime_error("Can't load embd_fn.");
  }

  if (!crf.isNone())
  {
    collect_crf();
  }
}

void BiRnnClassifierForNerImpl::init_crf(bool loading)
{
  for (size_t i = 0; i < m_class_names.size(); i++)
  {
    const int64_t n = loading ? 0 : int64_t(m_classes[i]->size());
    const string prefix = "crf_" + m_class_names[i];
    register_parameter(prefix + "_transitions", torch::zeros({ n, n }));
    register_parameter(prefix + "_start", torch::zeros({ n }));
    register_parameter(prefix + "_end", torch::zeros({ n }));
  }
  if (!loading)
  {
    collect_crf();
  }
}

void BiRnnClassifierForNerImpl::collect_crf()
{
  m_crf_transitions.clear();
  m_crf_start.clear();
  m_crf_end.clear();
  auto params = named_parameters(false);
  for (const string& name : m_class_names)
  {
    const string prefix = "crf_" + name;
    if (!params.contains(prefix + "_transitions"))
    {
      throw std::runtime_error("No CRF parameters for output " + name);
    }
    m_crf_transitions.push_back(params[prefix + "_transitions"]);
    m_crf_start.push_back(params[prefix + "_start"]);
    m_crf_end.push_back(params[prefix + "_end"]);
  }
}

torch::Tensor BiRnnClassifierForNerImpl::crf_nll(const torch::Tensor& emissions,
                                                 const torch::Tensor& target,
                                                 size_t i) const
{
  const auto& trans = m_crf_transitions[i];
  const auto& start = m_crf_start[i];
  const auto& end = m_crf_end[i];
  const int64_t T = emissions.size(0);

  // Partition function (forward algorithm), by sequence of the batch
  torch::Tensor alpha = start.unsqueeze(0) + emissions[0];               // [B, C]
  for (int64_t t = 1; t < T; t++)
  {
    alpha = torch::logsumexp(alpha.unsqueeze(2) + trans.unsqueeze(0), 1) + emissions[t];
  }
  torch::Tensor log_z = torch::logsumexp(alpha + end.unsqueeze(0), 1);   // [B]

  // Score of the gold path
  torch::Tensor gold = start.index({ target[0] })
                       + emissions.gather(2, target.unsqueeze(2)).squeeze(2).sum(0)
                       + end.index({ target[T - 1] });
  if (T > 1)
  {
    gold = gold + trans.index({ target.index({ Slice(0, T - 1) }),
                                target.index({ Slice(1, T) }) }).sum(0);
  }
  return (log_z - gold).sum() / double(T * emissions.size(1));
}

namespace
{
bool is_tag(const string& c, const char* prefix)
{
  return c.size() > 2 && c.compare(0, 2, prefix) == 0;
}

// Spans (begin, end, type) of an IOB2 sequence of class ids
std::set<std::tuple<int64_t, int64_t, string>> iob2_spans(const vector<int64_t>& tags,
                                                const vector<string>& classes)
{
  std::set<std::tuple<int64_t, int64_t, string>> spans;
  int64_t begin = -1;
  string type;
  for (int64_t k = 0; k <= int64_t(tags.size()); k++)
  {
    const string c = k < int64_t(tags.size()) ? classes[tags[k]] : "O";
    const bool b = is_tag(c, "B-"), in = is_tag(c, "I-");
    if (begin >= 0 && (!(b || in) || b || c.substr(2) != type))
    {
      spans.emplace(begin, k, type);
      begin = -1;
    }
    if (b || (in && begin < 0))
    {
      begin = k;
      type = c.substr(2);
    }
  }
  return spans;
}
}

double BiRnnClassifierForNerImpl::iob2_f1(const torch::Tensor& log_probs,
                                          const torch::Tensor& target,
                                          size_t i) const
{
  shared_ptr<StringDict> d = dynamic_pointer_cast<StringDict, DictBase>(m_classes[i]);
  vector<string> classes;
  bool any_inside = false;
  for (size_t j = 0; j < d->size(); j++)
  {
    classes.push_back(d->get_value(j));
    any_inside = any_inside || is_tag(classes.back(), "I-");
  }
  if (!any_inside)
  {
    return -1;
  }
  const int64_t C = int64_t(classes.size());

  // Transitions: learned ones (CRF) plus the IOB2 constraints
  constexpr float kForbidden = -1e4f;
  vector<float> trans(C * C, 0.f), start(C, 0.f), end(C, 0.f);
  if (has_crf())
  {
    auto t = m_crf_transitions[i].detach().to(torch::kCPU).contiguous();
    auto s = m_crf_start[i].detach().to(torch::kCPU).contiguous();
    auto e = m_crf_end[i].detach().to(torch::kCPU).contiguous();
    std::copy(t.data_ptr<float>(), t.data_ptr<float>() + C * C, trans.begin());
    std::copy(s.data_ptr<float>(), s.data_ptr<float>() + C, start.begin());
    std::copy(e.data_ptr<float>(), e.data_ptr<float>() + C, end.begin());
  }
  for (int64_t to = 0; to < C; to++)
  {
    if (!is_tag(classes[to], "I-"))
    {
      continue;
    }
    start[to] += kForbidden;
    for (int64_t from = 0; from < C; from++)
    {
      const bool same = (is_tag(classes[from], "B-") || is_tag(classes[from], "I-"))
                        && classes[from].substr(2) == classes[to].substr(2);
      if (!same)
      {
        trans[from * C + to] += kForbidden;
      }
    }
  }

  // Viterbi over the whole set
  auto lp = log_probs.detach().to(torch::kCPU).to(torch::kFloat32).contiguous();
  const int64_t N = lp.size(0);
  const float* e = lp.data_ptr<float>();
  vector<float> best(C), next(C);
  vector<int32_t> back(N * C);
  for (int64_t c = 0; c < C; c++) best[c] = start[c] + e[c];
  for (int64_t k = 1; k < N; k++)
  {
    for (int64_t to = 0; to < C; to++)
    {
      int32_t arg = 0;
      float m = best[0] + trans[to];
      for (int64_t from = 1; from < C; from++)
      {
        const float v = best[from] + trans[from * C + to];
        if (v > m) { m = v; arg = int32_t(from); }
      }
      next[to] = m + e[k * C + to];
      back[k * C + to] = arg;
    }
    best.swap(next);
  }
  vector<int64_t> pred(N);
  int64_t last = 0;
  for (int64_t c = 1; c < C; c++)
  {
    if (best[c] + end[c] > best[last] + end[last]) last = c;
  }
  pred[N - 1] = last;
  for (int64_t k = N - 1; k > 0; k--) pred[k - 1] = back[k * C + pred[k]];

  auto tg = target.detach().to(torch::kCPU).to(torch::kInt64).contiguous();
  vector<int64_t> gold(tg.data_ptr<int64_t>(), tg.data_ptr<int64_t>() + N);
  const auto gs = iob2_spans(gold, classes), ps = iob2_spans(pred, classes);
  size_t correct = 0;
  for (const auto& span : ps) correct += gs.count(span);
  if (correct == 0) return 0;
  const double p = double(correct) / ps.size(), r = double(correct) / gs.size();
  return 2 * p * r / (p + r);
}

void BiRnnClassifierForNerImpl::save(serialize::OutputArchive& archive) const
{
  BiRnnClassifierImpl::save(archive);

  // Save class names
  c10::List<std::string> list_of_class_names;
  list_of_class_names.reserve(m_class_names.size());
  for (size_t i = 0; i < m_class_names.size(); i++)
  {
    list_of_class_names.push_back(m_class_names[i]);
  }
  archive.write("class_names", list_of_class_names);

  // Save classes
  c10::List<c10::List<std::string>> list_of_classes;
  for (size_t i = 0; i < m_classes.size(); i++)
  {
    c10::List<std::string> current_class;
    shared_ptr<StringDict> d = dynamic_pointer_cast<StringDict, DictBase>(m_classes[i]);
    for (size_t j = 0; j < d->size(); j++)
    {
      current_class.push_back(d->get_value(j));
    }
    list_of_classes.push_back(current_class);
  }
  archive.write("classes", list_of_classes);

  // Save embeddings file names
  c10::List<std::string> list_of_embd_fn;
  list_of_embd_fn.reserve(1);
  list_of_embd_fn.push_back(m_embd_fn);
  archive.write("embd_fn", list_of_embd_fn);

  if (has_crf())
  {
    c10::List<std::string> crf_outputs;
    for (const auto& name : m_class_names)
    {
      crf_outputs.push_back(name);
    }
    archive.write("crf_outputs", crf_outputs);
  }
}

void BiRnnClassifierForNerImpl::train(const train_params_tagging_t& params,
                                      const std::vector<std::string>& output_names,
                                      const TorchMatrix<int64_t>& train_trainable_input,
                                      const TorchMatrix<float>& train_nontrainable_input,
                                      const TorchMatrix<int64_t>& train_gold,
                                      const TorchMatrix<int64_t>& eval_trainable_input,
                                      const TorchMatrix<float>& eval_nontrainable_input,
                                      const TorchMatrix<int64_t>& eval_gold,
                                      torch::optim::Optimizer& opt,
                                      double& best_eval_accuracy,
                                      const torch::Device& device)
{
  set_tags(params.m_tags);
  /*int64_t num_batches = train_trainable_input.size() / seq_len;
  cerr << train_trainable_input.size() << endl;
  int64_t num_features = (int64_t)train_trainable_input.get_max_feat();
  int64_t seq_len_i64 = (int64_t)seq_len;

  auto aligned_trainable_input = train_trainable_input.get_tensor().index({ Slice(0, num_batches * seq_len_i64), Slice() });
  auto aligned_nontrainable_input = train_nontrainable_input.get_tensor().index({ Slice(0, num_batches * seq_len_i64), Slice() });
  std::cerr << train_gold.get_tensor().sizes() << std::endl;
  auto aligned_gold = train_gold.get_tensor().index({ Slice(0, num_batches * seq_len_i64), Slice() });
  std::cerr << aligned_gold.sizes() << std::endl;
  auto trainable_input_batches
      = aligned_trainable_input.reshape({ num_batches, seq_len_i64, num_features }).transpose(0, 1);
  auto nontrainable_input_batches
      = aligned_nontrainable_input.reshape({ num_batches, seq_len_i64, -1 }).transpose(0, 1);
  auto gold_batches
      = aligned_gold.reshape({ num_batches, seq_len_i64, -1 }).transpose(0, 1);
  std::cerr << gold_batches.sizes() << std::endl;*/

  // A training set shorter than a sequence (UD_Bengali-BRU: test-only, split
  // in three) gave 0 batches and aborted the trainer ("cannot reshape tensor
  // of 0 elements"): train on sequences as long as the set then.
  const int64_t num_tokens = (int64_t)train_trainable_input.size();
  if (num_tokens < 2)
  {
    throw std::runtime_error("Training set too small: " + std::to_string(num_tokens) + " tokens");
  }
  const int64_t seq_len_i64 = std::min<int64_t>(params.m_sequence_length, num_tokens);
  if (seq_len_i64 < (int64_t)params.m_sequence_length)
  {
    std::cerr << "Training set of " << num_tokens << " tokens, shorter than a sequence ("
              << params.m_sequence_length << "): sequences of " << seq_len_i64 << " tokens" << std::endl;
  }
  // Each epoch shifts the batch boundaries by one token. The shift was the
  // epoch number, which dropped one more token from every epoch and left
  // nothing to train on for small sets: it now cycles within a sequence,
  // keeping at least one full sequence.
  const int64_t max_shift = std::min<int64_t>(seq_len_i64 - 1, num_tokens - seq_len_i64);

  double best_eval_loss = std::numeric_limits<double>::max();
  size_t count_below_best = 0;
  double lr_copy = 0;
  for (size_t e = 1; e < params.m_max_epochs; e++)
  {
    nets::epoch_stat_t train_stat, eval_stat;
    Module::train(true);

    //{
      const int64_t shift = max_shift > 0 ? int64_t(e) % (max_shift + 1) : 0;
      int64_t num_batches = (num_tokens - shift) / seq_len_i64;
      // std::cerr << "train_trainable_input.size() == " << train_trainable_input.size() << endl;
      int64_t num_features = (int64_t)train_trainable_input.get_max_feat();

      auto aligned_trainable_input = train_trainable_input.get_tensor().index({ Slice(shift, num_batches * seq_len_i64 + shift), Slice() });
      auto aligned_nontrainable_input = train_nontrainable_input.get_tensor().index({ Slice(shift, num_batches * seq_len_i64 + shift), Slice() });
      //std::cerr << train_gold.get_tensor().sizes() << std::endl;
      auto aligned_gold = train_gold.get_tensor().index({ Slice(shift, num_batches * seq_len_i64 + shift), Slice() });
      //std::cerr << aligned_gold.sizes() << std::endl;

      auto trainable_input_batches
          = aligned_trainable_input.reshape({ num_batches, seq_len_i64, num_features }).transpose(0, 1);
      // std::cerr << "aligned_non_trainable_input.sizes() == " << aligned_nontrainable_input.sizes() << endl;
      auto nontrainable_input_batches
          = aligned_nontrainable_input.reshape({ num_batches, seq_len_i64, -1 }).transpose(0, 1);
      auto gold_batches
          = aligned_gold.reshape({ num_batches, seq_len_i64, -1 }).transpose(0, 1);
      // std::cerr << gold_batches.sizes() << std::endl;
    //}

    chrono::steady_clock::time_point begin = chrono::steady_clock::now();

    train_epoch(params.m_batch_size,
                seq_len_i64,
                output_names,
                trainable_input_batches,
                nontrainable_input_batches,
                gold_batches,
                opt,
                train_stat,
                device);

    chrono::steady_clock::time_point train_end = chrono::steady_clock::now();

    evaluate(output_names, eval_trainable_input, eval_nontrainable_input, eval_gold, eval_stat, device);

    // Entity F1 of the main output when its classes are IOB2 tags (Viterbi
    // decoding, as at run time): the checkpoint is chosen on it, the tag
    // accuracy being dominated by the O tag
    double eval_f1 = -1;
    {
      eval();
      torch::NoGradGuard no_grad;
      map<string, torch::Tensor> eval_inputs;
      split_input(eval_trainable_input.get_tensor(), eval_inputs, device);
      eval_inputs["raw"] = eval_nontrainable_input.get_tensor()
                               .reshape({ 1, eval_nontrainable_input.get_tensor().size(0), -1 })
                               .transpose(0, 1).to(device);
      auto outputs = forward_in_windows(eval_inputs, { output_names[0] });
      const auto& o = outputs[output_names[0]];
      auto eval_target = eval_gold.get_tensor().reshape({ -1, eval_gold.get_tensor().size(-1) })
                             .index({ Slice(), 0 });
      eval_f1 = iob2_f1(o.reshape({ -1, o.size(2) }), eval_target, 0);
    }

    chrono::steady_clock::time_point eval_end = chrono::steady_clock::now();

    auto train_duration = std::chrono::duration_cast<std::chrono::milliseconds>(train_end - begin).count();
    auto eval_duration = std::chrono::duration_cast<std::chrono::milliseconds>(eval_end - train_end).count();

    std::cout << "EPOCH " << e << " | LR=" << lr_copy << " | ";
    for (const string& task_name : output_names)
    {
      if (task_name == "upos")
      {
        const task_stat_t& train = train_stat[task_name];
        const task_stat_t& eval = eval_stat[task_name];
        char buff[128];
        if (2 == eval.m_num_classes)
        {
          snprintf(buff, 128, "%16s | TRAIN LOSS=%4.4f ACC=%.4f | EVAL LOSS=%4.4f ACC=%.4f PR=%.4f RC=%.4f F1=%.4f",
                  task_name.c_str(),
                  train.m_loss, train.m_accuracy, eval.m_loss, eval.m_accuracy,
                  eval.m_precision, eval.m_recall,
                  eval.m_f1);
        }
        else
        {
          snprintf(buff, 128, "%16s | TRAIN LOSS=%4.4f ACC=%.4f | EVAL LOSS=%4.4f ACC=%.4f",
                  task_name.c_str(),
                  train.m_loss, train.m_accuracy, eval.m_loss, eval.m_accuracy);
        }
        std::cout << buff << std::endl << std::flush;
        break;
      }
    }

    char buff[128];
    for (const string& task_name : output_names)
    {
      const task_stat_t& train = train_stat[task_name];
      const task_stat_t& eval = eval_stat[task_name];
      if (2 == eval.m_num_classes)
      {
        snprintf(buff, 128, "%16s | TRAIN LOSS=%4.4f ACC=%.4f | EVAL LOSS=%4.4f ACC=%.4f PR=%.4f RC=%.4f F1=%.4f",
                 task_name.c_str(),
                 train.m_loss, train.m_accuracy, eval.m_loss, eval.m_accuracy,
                 eval.m_precision, eval.m_recall,
                 eval.m_f1);
      }
      else
      {
        snprintf(buff, 128, "%16s | TRAIN LOSS=%4.4f ACC=%.4f | EVAL LOSS=%4.4f ACC=%.4f",
                 task_name.c_str(),
                 train.m_loss, train.m_accuracy, eval.m_loss, eval.m_accuracy);
      }
      std::cout << buff << std::endl << std::flush;
    }
    if (eval_f1 >= 0)
    {
      std::cout << "EVAL ENTITY F1=" << eval_f1 << std::endl << std::flush;
    }
    std::cout << "TIME: train=" << train_duration << "[ms] eval=" << eval_duration << "[ms]" << std::endl << std::flush;

    task_stat_t& main_task_eval = eval_stat[output_names[0]];
    // The selection score: entity F1 for IOB2 outputs, else tag accuracy
    const double score = eval_f1 >= 0 ? eval_f1 : main_task_eval.m_accuracy;

    best_eval_loss = min(best_eval_loss, main_task_eval.m_loss);
    if (score > best_eval_accuracy)
    {
      best_eval_accuracy = score;
      if (params.m_output_model_name.size() > 0)
      {
        torch::save(*this, params.m_output_model_name + ".pt");
      }
      count_below_best = 0;
    }
    else if (score < best_eval_accuracy)
    {
      for (auto &group : opt.param_groups())
      {
          if (group.has_options())
          {
              auto& options = static_cast<torch::optim::AdamOptions &>(group.options());
              options.lr(options.lr() * (0.9));
              lr_copy = options.lr();
          }
      }
      if (lr_copy < 0.0000001)
      {
        return;
      }
      count_below_best++;
      if (main_task_eval.m_loss > best_eval_loss && count_below_best > params.m_max_epochs_without_improvement)
      {
        return;
      }
    }
  }
}

void BiRnnClassifierForNerImpl::train_epoch(int64_t batch_size,
                                            size_t seq_len,
                                            const vector<string>& output_names,
                                            const torch::Tensor& trainable_input_batches,
                                            const torch::Tensor& nontrainable_input_batches,
                                            const torch::Tensor& gold_batches,
                                            torch::optim::Optimizer& opt,
                                            epoch_stat_t& stat,
                                            const torch::Device& device)
{
  // double running_loss = 0.0;
  // int64_t num_correct = 0;

  for (int64_t b = 0; b < trainable_input_batches.size(1); b += batch_size)
  {
    int64_t current_batch_size
        = (b + batch_size > trainable_input_batches.size(1)) ? trainable_input_batches.size(1) - b : batch_size;

    // double batch_loss = 0;
    // double batch_correct = 0;

    train_batch(current_batch_size, seq_len, output_names,
                trainable_input_batches.index({Slice(), Slice(b, b + current_batch_size), Slice()}),
                nontrainable_input_batches.index({Slice(), Slice(b, b + current_batch_size), Slice()}),
                gold_batches.index({Slice(), Slice(b, b + current_batch_size) }),
                opt, stat, device);
    // running_loss += batch_loss / current_batch_size;
    // num_correct += batch_correct;

    // std::cout << ".";
    // std::cout.flush();
  }
  // std::cout << endl;

  // running_loss = running_loss / (trainable_input_batches.size(1) / batch_size + 1);
  // double accuracy = double(num_correct) / (trainable_input_batches.size(0) * trainable_input_batches.size(1));
}

void BiRnnClassifierForNerImpl::train_batch(size_t batch_size,
                                            size_t seq_len,
                                            const vector<string>& output_names,
                                            const torch::Tensor& trainable_input,
                                            const torch::Tensor& nontrainable_input,
                                            const torch::Tensor& gold,
                                            torch::optim::Optimizer& opt,
                                            epoch_stat_t& stat,
                                            const torch::Device& device)
{
  map<string, torch::Tensor> current_batch_inputs;
  split_input(trainable_input, current_batch_inputs, device);
  //torch::Tensor nontrainable_input_with_noise = nontrainable_input.to(device) + (0.05) * torch::randn(nontrainable_input.sizes());
  current_batch_inputs["raw"] = nontrainable_input.to(device);

  auto target = gold.reshape({-1, gold.size(2)}).to(device);

  if (!has_crf())
  {
    BiRnnClassifierImpl::train_batch(batch_size, seq_len, output_names, current_batch_inputs, target, opt, stat, device);
    return;
  }

  // CRF: the loss is the negative log-likelihood of the gold paths, the
  // emissions being the log-probabilities of the positions
  opt.zero_grad();
  auto output_map = forward(current_batch_inputs, output_names.begin(), output_names.end());
  torch::Tensor loss = torch::zeros({}, torch::TensorOptions().device(device));
  for (size_t i = 0; i < output_names.size(); ++i)
  {
    task_stat_t& task_stat = stat[output_names[i]];
    const auto& emissions = output_map[output_names[i]];                  // [T, B, C]
    auto this_task_target = gold.index({ Slice(), Slice(), int64_t(i) }).to(device); // [T, B]
    torch::Tensor task_loss = crf_nll(emissions, this_task_target, i);
    task_stat.m_loss += task_loss.item<double>();
    auto prediction = emissions.argmax(2);
    task_stat.m_correct += prediction.eq(this_task_target).sum().item<int64_t>();
    task_stat.m_items += this_task_target.numel();
    loss = loss + task_loss;
  }
  loss.backward();
  opt.step();
}

void BiRnnClassifierForNerImpl::evaluate(const vector<string>& output_names,
                                         const TorchMatrix<int64_t>& trainable_input,
                                         const TorchMatrix<float>& nontrainable_input,
                                         const TorchMatrix<int64_t>& gold,
                                         epoch_stat_t& stat,
                                         const torch::Device& device)
{
  map<string, torch::Tensor> current_inputs;
  split_input(trainable_input.get_tensor(), current_inputs, device);
  current_inputs["raw"] = nontrainable_input.get_tensor().reshape({ 1, nontrainable_input.get_tensor().size(0), -1 }).transpose(0, 1).to(device);

  auto target = gold.get_tensor().reshape({-1, gold.get_tensor().size(-1)}).to(device);

  BiRnnClassifierImpl::evaluate(output_names, current_inputs, target, stat, device);
}

void BiRnnClassifierForNerImpl::predict(size_t /*worker_id*/,
             const torch::Tensor& inputs,
             //const torch::Tensor& trainable_input,
             //const torch::Tensor& nontrainable_input,
             int64_t input_begin,
             int64_t input_end,
             int64_t output_begin,
             int64_t output_end,
             std::shared_ptr< StdMatrix<uint8_t> >& output,
             const std::vector<std::string>& outputs_names,
             const torch::Device& device)
{
  assert(output->size() == outputs_names.size());

  int64_t start_shift = output_begin - input_begin;
  assert(start_shift >= 0);
  int64_t end_shift = input_end - output_end;
  assert(end_shift >= 0);

  const torch::Tensor inputs_slice = inputs.index({ Slice(input_begin, input_end), Slice() });

  map<string, torch::Tensor> current_inputs;
  split_input(inputs_slice, current_inputs, device);

  auto output_map = forward(current_inputs, outputs_names.begin(), outputs_names.end());
  for (size_t i = 0; i < outputs_names.size(); i++)
  {
    torch::Tensor& one_task_output = output_map[outputs_names[i]];
    torch::Tensor o = one_task_output.reshape({-1, one_task_output.size(2)});
    const torch::Tensor output_tensor = o.argmax(1);
    torch::TensorAccessor<int64_t, 1> accessor = output_tensor.accessor<int64_t, 1>();
    for (int64_t p = start_shift; p < output_tensor.size(0) - end_shift; p++)
    {
      (*output)[i][input_begin + p] = accessor[p];
    }
  }
}

} // namespace train
} // namespace tagging
} // namespace deeplima

