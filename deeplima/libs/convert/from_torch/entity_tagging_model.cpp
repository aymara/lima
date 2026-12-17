// Copyright 2021 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#include "deeplima/eigen_wrp/tagging_eigen_inference_impl.h"
#include "tasks/tag/model/birnn_classifier_for_tag.h"

#include "convert_from_torch.h"

#include <cstdlib>


using namespace std;
using namespace torch;
using namespace deeplima::convert_from_torch;
using namespace deeplima::eigen_impl;

namespace deeplima
{
namespace tagging
{
namespace eigen_impl
{

void convert_classes(const DictsHolder& src, vector<vector<string>>& classes);

namespace
{
// The transitions that forbid the invalid IOB2 sequences of an output whose
// classes are IOB2 tags (O, B-X, I-X; other names behave as O): I-X only
// after B-X or I-X, never first. False (nothing set) for other outputs, or
// when DEEPLIMA_NO_IOB_CONSTRAINTS is set (to compare with the argmax).
template <typename M, typename V>
bool iob2_constraints(const vector<string>& classes, M& transitions, V& start, V& end,
                      typename M::Scalar forbidden)
{
  if (std::getenv("DEEPLIMA_NO_IOB_CONSTRAINTS") != nullptr)
  {
    return false;
  }
  auto is_tag = [](const string& c, const char* prefix) {
    return c.size() > 2 && c.compare(0, 2, prefix) == 0;
  };
  bool any_inside = false;
  for (const string& c : classes)
  {
    any_inside = any_inside || is_tag(c, "I-");
  }
  if (!any_inside)
  {
    return false;
  }
  const auto n = Eigen::Index(classes.size());
  transitions = M::Zero(n, n);
  start = V::Zero(n);
  end = V::Zero(n);
  for (Eigen::Index to = 0; to < n; to++)
  {
    if (!is_tag(classes[to], "I-"))
    {
      continue;
    }
    start(to) = forbidden;
    const string type = classes[to].substr(2);
    for (Eigen::Index from = 0; from < n; from++)
    {
      const bool same_entity = (is_tag(classes[from], "B-") || is_tag(classes[from], "I-"))
                               && classes[from].substr(2) == type;
      if (!same_entity)
      {
        transitions(from, to) = forbidden;
      }
    }
  }
  return true;
}
}


template <typename AuxScalar>
void BiRnnEigenInferenceForTagging<AuxScalar>::convert_from_torch(const std::string& fn)
{
  train::BiRnnClassifierForNerImpl src;
  torch::load(src, fn, torch::Device(torch::kCPU));

  // dicts and embeddings
  Parent::convert_dicts_and_embeddings(src);
  // The names of the embedded features, in the order of their dicts
  Parent::m_input_str_dicts_names.clear();
  for (const auto& d : src.get_embd_descr())
  {
    if (d.m_name != "raw")
    {
      Parent::m_input_str_dicts_names.push_back(d.m_name);
    }
  }
  m_embd_fn.push_back(src.get_embd_fn(0));
  assert(m_embd_fn[0].size() > 0);

  // classes
  convert_classes(src.get_classes(), Parent::m_output_str_dicts);
  Parent::m_output_str_dicts_names = src.get_class_names();

  // torch modules
  Parent::m_lstm.reserve(src.get_layers_lstm().size());
  for (size_t i = 0; i < src.get_layers_lstm().size(); i++)
  {
    const std::string name = src.get_module_name(i, "lstm");
    Parent::m_lstm_idx[name] = i;

    const nn::LSTM& m = src.get_layers_lstm()[i];
    Parent::m_lstm.emplace_back(typename Parent::params_bilstm_spec_t());
    typename Parent::params_bilstm_spec_t& layer = Parent::m_lstm.back();

    convert_module_from_torch(m, layer);
  }

  Parent::m_linear.reserve(src.get_layers_linear().size());
  for (size_t i = 0; i < src.get_layers_linear().size(); i++)
  {
    const std::string name = src.get_module_name(i, "linear");
    Parent::m_linear_idx[name] = i;

    const nn::Linear& m = src.get_layers_linear()[i];
    Parent::m_linear.emplace_back(params_linear_t<Eigen::MatrixXf, Eigen::VectorXf>());
    params_linear_t<Eigen::MatrixXf, Eigen::VectorXf>& layer = Parent::m_linear.back();

    convert_module_from_torch(m, layer);
  }

  // temp: create exec plan
  Parent::m_ops.push_back(std::make_shared<op_bilstm_dense_argmax_t>());
  Parent::m_params.push_back(std::make_shared<typename op_bilstm_dense_argmax_t::params_t>());
  auto p = std::dynamic_pointer_cast<typename op_bilstm_dense_argmax_t::params_t>(Parent::m_params.back());
  p->bilstm = Parent::m_lstm[0];
  for (size_t i = 0; i < Parent::m_linear.size(); ++i)
  {
    p->linear.push_back(Parent::m_linear[i]);
  }
  // Structured decoding of the IOB2 outputs
  const auto outputs = Parent::m_output_str_dicts.size();
  p->transitions.resize(outputs);
  p->start.resize(outputs);
  p->end.resize(outputs);
  for (size_t i = 0; i < outputs; ++i)
  {
    const bool constrained = iob2_constraints(Parent::m_output_str_dicts[i], p->transitions[i],
                                              p->start[i], p->end[i],
                                              op_bilstm_dense_argmax_t::params_t::kForbidden);
    if (!src.has_crf())
    {
      continue;
    }
    // The learned CRF scores, added to the constraints
    auto to_eigen = [](const torch::Tensor& t) {
      auto c = t.detach().to(torch::kCPU).to(torch::kFloat32).contiguous();
      Eigen::MatrixXf m(c.size(0), c.dim() > 1 ? c.size(1) : 1);
      for (int64_t r = 0; r < m.rows(); r++)
        for (int64_t k = 0; k < m.cols(); k++)
          m(r, k) = c.dim() > 1 ? c[r][k].item<float>() : c[r].item<float>();
      return m;
    };
    const Eigen::MatrixXf trans = to_eigen(src.crf_transitions(i));
    const Eigen::VectorXf start = to_eigen(src.crf_start(i)).col(0);
    const Eigen::VectorXf end = to_eigen(src.crf_end(i)).col(0);
    if (constrained)
    {
      p->transitions[i] += trans;
      p->start[i] += start;
      p->end[i] += end;
    }
    else
    {
      p->transitions[i] = trans;
      p->start[i] = start;
      p->end[i] = end;
    }
  }
  p->sentence_end = m_sentence_end;
  p->precompute();
  Parent::m_wb.resize(1);

  // tags
  /*cerr << "TAGS:" << endl;
  for ( const auto& it : src.get_tags() )
  {
    cerr << "\t" << it.first << " = " << it.second << endl;
  }
  cerr << endl;*/
}

template <typename AuxScalar>
void BiRnnEigenInferenceForTagging<AuxScalar>::convert_classes_from_fn(
        const std::string& fn,
        std::vector<std::string>& class_names,
        std::vector<std::vector<std::string>>& classes) {
  train::BiRnnClassifierForNerImpl src;
  torch::load(src, fn, torch::Device(torch::kCPU));

  // dicts and embeddings
  Parent::convert_dicts_and_embeddings(src);
  // classes
  convert_classes(src.get_classes(), classes);
  class_names = src.get_class_names();
}

void convert_classes(const DictsHolder& src, vector<vector<string>>& classes)
{
  classes.resize(src.size());
  for (size_t i = 0; i < classes.size(); ++i)
  {
    shared_ptr<StringDict> d = dynamic_pointer_cast<StringDict, DictBase>(src[i]);
    classes[i].reserve(d->size());
    for (size_t j = 0; j < d->size(); ++j)
    {
      classes[i].push_back(d->get_value(j));
    }
  }
}

// After the definitions of the members: an explicit instantiation only
// instantiates the members defined before it (clang applies this strictly)
template class BiRnnEigenInferenceForTagging<float>;
template class BiRnnEigenInferenceForTagging<int16_t>;

} // namespace eigen_impl
} // namespace tagging
} // namespace deeplima

