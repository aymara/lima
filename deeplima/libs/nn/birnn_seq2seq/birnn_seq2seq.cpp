// Copyright 2002-2022 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include <string>

#include "birnn_seq2seq.h"

using namespace std;
using namespace torch;
using torch::indexing::Slice;

namespace deeplima
{
namespace nets
{

std::map<std::string, torch::Tensor> BiRnnSeq2SeqImpl::forward_teacher_forced(
    const std::vector<std::string>& output_names,
    const torch::Tensor& input,
    const std::vector<torch::Tensor>& input_cat,
    const torch::Tensor& target,
    const torch::Device& device)
{
  // The decoder reads the gold lemma shifted by one step, starting with START
  int64_t l = target.sizes()[0];
  torch::Tensor gold_input = torch::empty({1, target.sizes()[1]},
                                          torch::TensorOptions().dtype(torch::kInt64))
                                 .fill_(DECODER_START_IDX).to(device);
  gold_input = torch::cat({gold_input, target.index({Slice(0, l-1), Slice()})}, 0);
  std::map<string, torch::Tensor> input_map
      = { { "enc_chars", input }, { "dec_chars", gold_input } };

  assert(input_cat.size() == m_cat_embd_descr.size());
  for (size_t feat_idx = 0; feat_idx < m_cat_embd_descr.size(); ++feat_idx)
  {
    input_map[m_cat_embd_descr[feat_idx].m_name] = torch::squeeze(input_cat[feat_idx], 0).to(device);
  }
  return forward(input_map, output_names.begin(), output_names.end());
}

void BiRnnSeq2SeqImpl::train_batch(const std::vector<std::string>& output_names,
                                   const torch::Tensor& input,
                                   const vector<torch::Tensor>& input_cat,
                                   const torch::Tensor& target,
                                   torch::optim::Optimizer& opt,
                                   epoch_stat_t& stat,
                                   const torch::Device& device)
{
  opt.zero_grad();
  auto output_map = forward_teacher_forced(output_names, input, input_cat, target, device);

  for (size_t i = 0; i < output_names.size(); ++i)
  {
    const string& task_name = output_names[i];
    task_stat_t& task_stat = stat[task_name];

    auto output = output_map[task_name].to(device);
    auto o = output.reshape({ -1, output.size(2) }).to(device);
    auto this_task_target = target.reshape({ -1 }).to(device);
    torch::Tensor loss_tensor = torch::nn::functional::nll_loss(o, this_task_target);
    double loss_value = loss_tensor.mean().item<double>();
    task_stat.m_loss += loss_value;
    auto prediction = o.argmax(1);
    int64_t correct_predictions = prediction.eq(this_task_target).sum().item<int64_t>();
    task_stat.m_correct += correct_predictions;
    task_stat.m_items += this_task_target.size(0);

    loss_tensor.backward({}, true);
  }
  opt.step();
}

void BiRnnSeq2SeqImpl::evaluate(const vector<string>& output_names,
                                const torch::Tensor& input,
                                const vector<torch::Tensor>& input_cat,
                                const torch::Tensor& target,
                                epoch_stat_t& stat,
                                const torch::Device& device)
{
  torch::NoGradGuard no_grad;
  eval();

  auto output_map = forward_teacher_forced(output_names, input, input_cat, target, device);
  const auto target_d = target.to(device);
  const int64_t n_samples = target_d.size(1);

  // Lemma positions up to and including the first EOS: the gold is padded
  // with EOS up to the longest lemma of the bucket, the padding is ignored.
  const auto is_eos = target_d.eq(DECODER_EOS_IDX).to(torch::kInt64);
  const auto in_lemma = (is_eos.cumsum(0) - is_eos).eq(0);

  for (const string& task_name : output_names)
  {
    task_stat_t& task_stat = stat[task_name];
    auto output = output_map[task_name].to(device);  // [len, n_samples, n_classes]

    auto loss_tensor = torch::nn::functional::nll_loss(
        output.reshape({ -1, output.size(2) }), target_d.reshape({ -1 }),
        torch::nn::functional::NLLLossFuncOptions().reduction(torch::kNone))
        .reshape(target_d.sizes());
    // Sum, over the samples, of the mean loss of each lemma
    auto lemma_loss = (loss_tensor * in_lemma).sum(0) / in_lemma.sum(0);
    task_stat.m_loss += lemma_loss.sum().item<double>();

    // With teacher forcing, a lemma whose characters are all predicted right
    // is the one greedy decoding produces: this is the lemma accuracy.
    auto prediction = output.argmax(2);
    auto lemma_ok = prediction.eq(target_d).logical_or(in_lemma.logical_not()).all(0);
    task_stat.m_correct += lemma_ok.sum().item<int64_t>();
    task_stat.m_items += n_samples;
  }
}

void BiRnnSeq2SeqImpl::load(torch::serialize::InputArchive& archive)
{
  BiRnnClassifierImpl::load(archive);
}

void BiRnnSeq2SeqImpl::save(torch::serialize::OutputArchive& archive) const
{
  BiRnnClassifierImpl::save(archive);
}

} // namespace lemmatization
} // namespace deeplima

