// Copyright 2002-2022 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <limits>
#include <string>

#include "deeplima/utils/secure_cast.h"

#include "seq2seq_for_lemmatization.h"

using namespace std;
using namespace torch;
using torch::indexing::Slice;
using namespace deeplima::utils;

namespace deeplima
{
namespace lemmatization
{
namespace train
{

void Seq2SeqLemmatizerImpl::train(const train_params_lemmatization_t& params,
                                  const vector<TorchMatrix<int64_t>>& train_input,
                                  const vector<vector<TorchMatrix<int64_t>>>& train_input_cat,
                                  const vector<TorchMatrix<int64_t>>& train_gold,
                                  const vector<TorchMatrix<int64_t>>& eval_input,
                                  const vector<vector<TorchMatrix<int64_t>>>& eval_input_cat,
                                  const vector<TorchMatrix<int64_t>>& eval_gold,
                                  torch::optim::Optimizer& opt,
                                  const torch::Device& device)
{
  assert(train_input.size() == train_gold.size());
  assert(eval_input.size() == eval_gold.size());
  assert(eval_input.size() == eval_input_cat.size());

  set_tags(params.m_tags);

  double best_eval_accuracy = -1;
  double best_eval_loss = std::numeric_limits<double>::max();
  size_t count_below_best = 0;
  double lr = params.m_learning_rate;
  for (size_t e = 1; e < params.m_max_epochs; e++)
  {
    nets::epoch_stat_t train_stat, eval_stat;
    chrono::steady_clock::time_point begin = chrono::steady_clock::now();
    Module::train(true);
    size_t n_batches = 0;
    for (size_t i = 0; i < train_input.size(); ++i)
    {
      const auto& input = train_input[i];
      const auto& input_cat = train_input_cat[i];
      const auto& gold = train_gold[i];

      assert(input.get_max_feat() == gold.get_max_feat());
      assert(input.get_max_feat() == input_cat[0].get_max_feat());
      auto train_subset_stat = train_on_subset(params, input, input_cat, gold, opt, device);
      // m_loss is the sum of the batch losses
      train_stat["output"].m_loss += train_subset_stat["output"].m_loss;
      train_stat["output"].m_correct += train_subset_stat["output"].m_correct;
      train_stat["output"].m_items +=  train_subset_stat["output"].m_items;
      n_batches += (input.get_tensor().size(1) + params.m_batch_size - 1) / params.m_batch_size;
    }
    nets::task_stat_t& train_out = train_stat["output"];
    if (n_batches > 0)
    {
      train_out.m_loss /= n_batches;
    }
    if (train_out.m_items > 0)
    {
      train_out.m_accuracy = float(train_out.m_correct) / train_out.m_items;
    }

    chrono::steady_clock::time_point train_end = chrono::steady_clock::now();

    evaluate(params, eval_input, eval_input_cat, eval_gold, eval_stat, device);
    nets::task_stat_t& eval_out = eval_stat["output"];

    chrono::steady_clock::time_point eval_end = chrono::steady_clock::now();

    char buff[256];
    snprintf(buff, sizeof(buff),
             "EPOCH %zu | lemmatization | LR=%.6g | TRAIN LOSS=%.4f CHAR ACC=%.4f"
             " | EVAL LOSS=%.4f LEMMA ACC=%.4f (%lu/%lu)",
             e, lr, train_out.m_loss, train_out.m_accuracy,
             eval_out.m_loss, eval_out.m_accuracy,
             (unsigned long)eval_out.m_correct, (unsigned long)eval_out.m_items);
    std::cout << buff << std::endl
              << "TIME: train="
              << chrono::duration_cast<chrono::milliseconds>(train_end - begin).count()
              << "[ms] eval="
              << chrono::duration_cast<chrono::milliseconds>(eval_end - train_end).count()
              << "[ms]" << std::endl << std::flush;

    if (0 == eval_out.m_items)
    {
      // Nothing to evaluate on: no early stopping, the last model is kept
      if (!params.m_output_model_name.empty())
      {
        torch::save(*this, params.m_output_model_name + ".pt");
      }
      continue;
    }

    // Better lemma accuracy, or the same with a lower loss: lemmas are only
    // counted when entirely right, the accuracy stays flat for the first epochs
    if (eval_out.m_accuracy > best_eval_accuracy
        || (eval_out.m_accuracy == best_eval_accuracy && eval_out.m_loss < best_eval_loss))
    {
      best_eval_accuracy = eval_out.m_accuracy;
      best_eval_loss = eval_out.m_loss;
      count_below_best = 0;
      if (!params.m_output_model_name.empty())
      {
        torch::save(*this, params.m_output_model_name + ".pt");
        std::cout << "Best model so far, saved" << std::endl;
      }
    }
    else
    {
      count_below_best++;
      if (count_below_best > params.m_max_epochs_without_improvement)
      {
        std::cout << "Early stop: no improvement for " << count_below_best
                  << " epochs, best eval lemma accuracy " << best_eval_accuracy << std::endl;
        return;
      }
      // Same schedule as the tagger: smaller steps when no improvement
      for (auto& group : opt.param_groups())
      {
        if (group.has_options())
        {
          auto& options = static_cast<torch::optim::AdamOptions&>(group.options());
          options.lr(options.lr() * 0.9);
          lr = options.lr();
        }
      }
      if (lr < 0.0000001)
      {
        std::cout << "Early stop: learning rate " << lr << " too small" << std::endl;
        return;
      }
    }
  }
}

nets::epoch_stat_t Seq2SeqLemmatizerImpl::train_on_subset(
    const train_params_lemmatization_t& params,
    const TorchMatrix<int64_t>& train_input,
    const vector<TorchMatrix<int64_t>>& train_input_cat,
    const TorchMatrix<int64_t>& train_gold,
    torch::optim::Optimizer& opt,
    const torch::Device& device)
{
  //cerr << train_input.get_tensor().sizes() << endl;
  //cerr << train_gold.get_tensor().sizes() << endl;
  //cerr << train_input.size() << endl;
  const auto& input_tensor = train_input.get_tensor().to(device);
  const auto& gold_tensor = train_gold.get_tensor().to(device);
  int64_t n_samples = input_tensor.sizes()[1];
  nets::epoch_stat_t stat;
  for (int64_t i = 0; i < n_samples; i += params.m_batch_size)
  {
    int64_t end_sample = std::min(n_samples, i + cast_to_signed<decltype(n_samples)>(params.m_batch_size));
    assert(i < end_sample);
    const auto batch_input = input_tensor.index({ Slice(), Slice(i, end_sample) }).to(device);
    const auto batch_gold = gold_tensor.index({ Slice(), Slice(i, end_sample) }).to(device);

    vector<TorchMatrix<int64_t>::tensor_t> batch_input_cat(train_input_cat.size());
    for (size_t feat_idx = 0; feat_idx < train_input_cat.size(); ++feat_idx)
    {
      const auto& input_cat_tensor = train_input_cat[feat_idx].get_tensor().to(device);
      batch_input_cat[feat_idx] = input_cat_tensor.index({ Slice(), Slice(i, end_sample) }).to(device);
    }

    train_batch({ "output" }, batch_input, batch_input_cat, batch_gold, opt, stat, device);
  }

  if (stat["output"].m_items > 0)
  {
    stat["output"].m_accuracy = float(stat["output"].m_correct) / stat["output"].m_items;
  }
  return stat;
}

void Seq2SeqLemmatizerImpl::evaluate(const train_params_lemmatization_t& params,
                                     const vector<TorchMatrix<int64_t>>& input,
                                     const vector<vector<TorchMatrix<int64_t>>>& input_cat,
                                     const vector<TorchMatrix<int64_t>>& gold,
                                     nets::epoch_stat_t& stat,
                                     const torch::Device& device)
{
  // No gradient is kept: much bigger batches than for training fit in memory
  const int64_t batch_size = std::max<int64_t>(1024, params.m_batch_size);
  for (size_t b = 0; b < input.size(); ++b)
  {
    assert(input[b].get_max_feat() == gold[b].get_max_feat());
    const auto input_tensor = input[b].get_tensor().to(device);
    const auto gold_tensor = gold[b].get_tensor().to(device);
    vector<torch::Tensor> cat_tensors;
    for (const auto& m : input_cat[b])
    {
      cat_tensors.push_back(m.get_tensor().to(device));
    }

    const int64_t n_samples = input_tensor.size(1);
    for (int64_t i = 0; i < n_samples; i += batch_size)
    {
      const auto s = Slice(i, std::min(n_samples, i + batch_size));
      vector<torch::Tensor> batch_cat;
      for (const auto& t : cat_tensors)
      {
        batch_cat.push_back(t.index({ Slice(), s }));
      }
      BiRnnSeq2SeqImpl::evaluate({ "output" },
                                 input_tensor.index({ Slice(), s }),
                                 batch_cat,
                                 gold_tensor.index({ Slice(), s }),
                                 stat, device);
    }
  }

  nets::task_stat_t& out = stat["output"];
  if (out.m_items > 0)
  {
    out.m_loss /= out.m_items;
    out.m_accuracy = double(out.m_correct) / out.m_items;
  }
}

void Seq2SeqLemmatizerImpl::load(torch::serialize::InputArchive& archive)
{
  BiRnnSeq2SeqImpl::load(archive);
  c10::IValue val;
  archive.read("morph_model", val);
  string serialized_morph_model = *(val.toString().get());
  m_morph_model = morph_model::morph_model_t(serialized_morph_model);

  archive.read("fixed_upos", val);
  m_fixed_upos = *(val.toString().get());
}

void Seq2SeqLemmatizerImpl::save(torch::serialize::OutputArchive& archive) const
{
  BiRnnSeq2SeqImpl::save(archive);
  string serialized_morph_model = m_morph_model.to_string();
  archive.write("morph_model", serialized_morph_model);
  archive.write("fixed_upos", m_fixed_upos);
}

} // namespace train
} // namespace lemmatization
} // namespace deeplima

