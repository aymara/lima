// Copyright 2021 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef DEEPLIMA_FASTTEXT_WRP_H
#define DEEPLIMA_FASTTEXT_WRP_H

#include "fastText/src/fasttext.h"
#include <eigen3/Eigen/Dense>

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

namespace deeplima
{

/**
 * @brief the fastText model of a file, loaded once for the whole process.
 *
 * The tagger and the dependency parser of a language use the same embeddings
 * file, and so do the analyzers of the media sharing a model (e.g. ud and
 * ud-eng): each one loading it took about 0.8 GB for a 300 MB quantized
 * English model. The model is shared while someone uses it and freed with its
 * last user; it is only read after loading (getWordVector and getDictionary
 * are const), so the threads of the units can share it.
 *
 * The cache is in an inline function: on Linux, its statics are unique in the
 * process even if several plugins include this header. Elsewhere, each plugin
 * may have its own cache, which is still correct but shares less.
 */
inline std::shared_ptr<const fasttext::FastText> shared_fasttext_model(
    const std::string& fn, bool load_output)
{
  // Never destroyed: units released at the process exit, after the
  // destruction of the statics, still use them
  static auto* mutex = new std::mutex();
  static auto* models = new std::map<std::pair<std::string, bool>,
                                     std::weak_ptr<const fasttext::FastText>>();

  // Locked during the loading too: a second user waits for the model instead
  // of loading it again
  std::lock_guard<std::mutex> lock(*mutex);
  for (auto it = models->begin(); it != models->end(); )
  {
    it = it->second.expired() ? models->erase(it) : std::next(it);
  }
  auto& entry = (*models)[std::make_pair(fn, load_output)];
  if (auto model = entry.lock())
  {
    return model;
  }
  auto model = std::make_shared<fasttext::FastText>();
  model->loadModel(fn, load_output);
  entry = model;
  return model;
}

template <class Idx=uint64_t>
class FeatureVectorizerBase
{
public:
  virtual ~FeatureVectorizerBase() = default;
  virtual Idx dim() const = 0;
};

template <class Matrix, class Type, class Idx=uint64_t>
class FeatureVectorizerToMatrix : public FeatureVectorizerBase<Idx>
{
public:
  virtual ~FeatureVectorizerToMatrix() = default;
  virtual void get(const Type value, Matrix& target, Idx time, Idx pos) const = 0;

};

template <class Matrix, class Idx=uint64_t>
class DirectDict : public deeplima::FeatureVectorizerToMatrix<Matrix, uint64_t, Idx>
{
public:
  DirectDict(size_t ) {}

  virtual Idx dim() const override
  {
    return 1;
  }

  virtual void get(const uint64_t value, Matrix& target, Idx time, Idx feat) const override
  {
    target.set(time, feat, value);
  }
};

template <>
class DirectDict<Eigen::MatrixXf, Eigen::Index> : public deeplima::FeatureVectorizerToMatrix<Eigen::MatrixXf, uint64_t, Eigen::Index>
{
public:
  DirectDict(size_t )
  {
  }

  virtual Eigen::Index dim() const override
  {
    return 1;
  }

  virtual void get(const uint64_t value, Eigen::MatrixXf& target, Eigen::Index time, Eigen::Index feat) const override
  {
    target.block<1,1>(feat, time) << value;
    //target.set(time, feat, value);
  }
};

class FastTextExt : public fasttext::FastText
{

};

template <class Matrix, class Idx=uint64_t>
class FastTextVectorizer : public FeatureVectorizerToMatrix<Matrix, const std::string&, Idx>
{
protected:
  std::shared_ptr<const fasttext::FastText> m_fasttext;
  Idx m_dim;
  std::shared_ptr<fasttext::Vector> m_vec;
public:

  FastTextVectorizer(const std::string& fn = "")
    : m_dim(0),
      m_vec(nullptr)
  {
    if (!fn.empty())
    {
      load(fn);
    }
  }

  virtual ~FastTextVectorizer() = default;

  virtual void load(const std::string& fn)
  {
    if (fn.empty())
    {
      throw std::invalid_argument("empty file name in FastTextVectorizer::load()");
    }
    m_fasttext = shared_fasttext_model(fn, false);

    m_dim = m_fasttext->getDimension();
    assert(m_dim > 0);
    m_vec = std::make_shared<fasttext::Vector>(m_dim);
    assert(nullptr != m_vec);
    m_vec->zero();
  }

  virtual Idx dim() const override
  {
    return m_dim;
  }

  virtual void get(const std::string& value, Matrix& target, Idx time, Idx pos) const override
  {
    assert(m_dim > 0);
    assert(nullptr != m_vec);

    m_fasttext->getWordVector(*m_vec, value);
    for (Idx i = 0; i < m_dim; i++)
    {
      target.set(time, pos + i, (*m_vec)[i]);
    }
  }
};

template <>
class FastTextVectorizer<Eigen::MatrixXf, Eigen::Index>
    : public FeatureVectorizerToMatrix<Eigen::MatrixXf, const std::string&, Eigen::Index>
{
protected:
  std::shared_ptr<const fasttext::FastText> m_fasttext;
  Eigen::Index m_dim;
  std::shared_ptr<fasttext::Vector> m_vec;
public:

  FastTextVectorizer(const std::string& fn = "")
    : m_dim(0),
      m_vec(nullptr)
  {
    if (!fn.empty())
    {
      load(fn);
    }
  }

  virtual ~FastTextVectorizer() = default;

  virtual void load(const std::string& fn)
  {
    if (fn.empty())
    {
      throw std::invalid_argument("empty file name in FastTextVectorizer::load()");
    }
    m_fasttext = shared_fasttext_model(fn, true);

    m_dim = m_fasttext->getDimension();
    assert(m_dim > 0);
    m_vec = std::make_shared<fasttext::Vector>(m_dim);
    assert(nullptr != m_vec);
    m_vec->zero();
  }

  virtual Eigen::Index dim() const override
  {
    return m_dim;
  }

  virtual void get(const std::string& value, Eigen::MatrixXf& target, Eigen::Index time, Eigen::Index pos) const override
  {
    assert(m_dim > 0);
    assert(nullptr != m_vec);

    m_fasttext->getWordVector(*m_vec, value);
    auto blk = target.block(pos, time, m_dim, 1);
    for (Eigen::Index i = 0; i < m_dim; i++)
    {
      blk(i, 0) = (*m_vec)[i];
    }
  }

  typedef std::function< void (const std::string& word) > word_callback_t;
  void get_words(word_callback_t fn)
  {
    std::shared_ptr<const fasttext::Dictionary> pd = m_fasttext->getDictionary();
    for (int32_t i = 0; i < pd->nwords(); ++i)
    {
      fn(pd->getWord(i));
    }
  }
};

}

#endif
