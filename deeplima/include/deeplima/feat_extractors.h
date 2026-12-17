// Copyright 2021 CEA LIST
// SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

#ifndef DEEPLIMA_FEAT_EXTRACTORS_H
#define DEEPLIMA_FEAT_EXTRACTORS_H

#include <vector>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <limits>
#include <algorithm>
#include <cassert>
#include <cstdint>

#include <unicode/uchar.h>
#include <unicode/utf8.h>

#include "deeplima/utils/split_string.h"

namespace deeplima
{

/**
 * The shape of a word, for named entities: the case pattern of its letters
 * and the presence of digits, as one of a few classes ("lower", "Title",
 * "UPPER", "U" for a single capital, "Mixed", "digits", "alnum" for letters
 * and digits, "punct" for neither), "-" appended when the word has a hyphen
 * between other characters.
 */
inline std::string word_shape(const std::string& form)
{
  bool upper = false, lower = false, digit = false, first_upper = false, later_upper = false;
  bool hyphen = false, part_start = true;
  int32_t letters = 0, i = 0;
  const int32_t length = int32_t(form.size());
  const auto* s = reinterpret_cast<const uint8_t*>(form.data());
  while (i < length)
  {
    const int32_t position = i;
    UChar32 c;
    U8_NEXT(s, i, length, c);
    if (c < 0)
    {
      continue;
    }
    if (u_isalpha(c))
    {
      const bool is_upper = u_isupper(c) || u_istitle(c);
      upper = upper || is_upper;
      lower = lower || u_islower(c);
      // A capital starting a part of a hyphenated word (Jean-Pierre) is
      // still a title case
      if (letters == 0) first_upper = is_upper;
      else if (!part_start) later_upper = later_upper || is_upper;
      part_start = false;
      letters++;
    }
    else if (u_isdigit(c))
    {
      digit = true;
    }
    else if (c == '-' && position > 0 && i < length)
    {
      hyphen = true;
      part_start = true;
    }
  }
  std::string shape;
  if (letters == 0)
  {
    shape = digit ? "digits" : "punct";
  }
  else if (digit)
  {
    shape = "alnum";
  }
  else if (!upper)
  {
    shape = "lower";
  }
  else if (!lower)
  {
    shape = letters == 1 ? "U" : "UPPER";
  }
  else
  {
    shape = (first_upper && !later_upper) ? "Title" : "Mixed";
  }
  return hyphen ? shape + "-" : shape;
}

/** All the values of word_shape */
inline std::vector<std::string> word_shapes()
{
  std::vector<std::string> shapes;
  for (const char* s : { "lower", "Title", "UPPER", "U", "Mixed", "digits", "alnum", "punct" })
  {
    shapes.push_back(s);
    shapes.push_back(std::string(s) + "-");
  }
  return shapes;
}

template <typename Token>
class TokenStrFeatExtractor
{
protected:
  inline static std::string to_lower(const std::string& src)
  {
    std::string copy = src;
    std::transform(copy.begin(), copy.end(), copy.begin(),
      [](unsigned char c){ return std::tolower(c); });
    return copy;
  }

public:
  TokenStrFeatExtractor()
  {
  }

  inline static bool needs_preprocessing()
  {
    return false;
  }

  inline void preprocess(const Token& token)
  {
  }

  inline static size_t get_feat_id(const std::string& name)
  {
    if (name == "form") return 0;
    if (name == "lc(form)") return 1;
    if (name == "shape(form)") return 2;
    throw std::runtime_error("Unknown feature name.");
  }

  inline static std::string feat_value(const Token& token, size_t feat_no)
  {
    switch (feat_no)
    {
    case 0: // form as is
      return token.form();
    case 1: // form in lower case
      return to_lower(token.form());
    case 2: // its shape (see word_shape)
      return word_shape(token.form());
    default:
      throw std::runtime_error("Unknown feature id.");
    }
  }

  inline bool should_preprocess_feature(int /*feat_no*/) const
  {
    return true;
  }

  inline static size_t size()
  {
    return 2;
  }
};

template <typename Token>
class TokenUIntFeatExtractor
{
public:
  inline static size_t get_feat_id(const std::string& name)
  {
    if (name == "eos") return 0;
    throw std::runtime_error("Unknown feature name.");
  }

  inline static uint64_t feat_value(const Token& token, size_t feat_no)
  {
    switch (feat_no)
    {
    case 0: // form as is
      return token.eos();
    default:
      throw std::runtime_error("Unknown feature id.");
    }
  }

  inline static size_t size()
  {
    return 1;
  }
};

template <typename Token>
class TokenUIntClsFeatExtractor
{
  std::vector<std::string> m_idx2feat;
  std::unordered_map<std::string, int> m_feat2idx;
  std::vector<uint32_t> m_idx2cls;

public:
  // Sentinel class id meaning "the source provides no column for this feature";
  // feat_value() then returns 0 (the UNK / unknown-value index).
  static constexpr uint32_t NO_COLUMN = std::numeric_limits<uint32_t>::max();

  TokenUIntClsFeatExtractor()
  {
  }

  void add_feature(const std::string& name, size_t cls_id)
  {
    m_feat2idx[name] = m_idx2feat.size();
    m_idx2feat.push_back(name);
    m_idx2cls.push_back(cls_id);
  }

  inline size_t get_feat_id(const std::string& name) const
  {
    const auto it = m_feat2idx.find(name);
    if (m_feat2idx.cend() == it)
    {
      throw std::runtime_error("Unknown feature name.");
    }
    return it->second;
  }

  inline uint64_t feat_value(const Token& token, size_t feat_no) const
  {
    if (feat_no < m_idx2cls.size())
    {
      // Feature absent from the source (e.g. a morph class the tagger does not
      // produce but the parser was trained with): fall back to UNK (id 0).
      if (NO_COLUMN == m_idx2cls[feat_no])
      {
        return 0;
      }
      return token.cls(m_idx2cls[feat_no]);
    }

    throw std::runtime_error("Unknown feature id.");
  }

  inline size_t size() const
  {
    return m_idx2feat.size();
  }
};

template <typename Token>
class ConlluFeatExtractor
{
protected:
  std::vector<std::string> m_idx2feat;
  std::unordered_map<std::string, size_t> m_feat2idx;
  std::unordered_set<std::string> m_prohibited_feats;
  std::unordered_set<int> m_dont_preprocess;
  int m_form = -1;
  int m_form_lc = -1;
  int m_upos = -1;
  int m_xpos = -1;
  int m_eos = -1;
  int m_rel = -1;
  bool m_feats = false;
  bool m_explicit_feats = false;

  void add_feature(const std::string& name)
  {
    m_feat2idx[name] = m_idx2feat.size();
    m_idx2feat.push_back(name);
  }

public:

  ConlluFeatExtractor() = default;

  ConlluFeatExtractor(const ConlluFeatExtractor& other) = default;

  ConlluFeatExtractor(const std::string& feats_to_train)
  {
    for (const std::string& s : utils::split(feats_to_train, ','))
    {
      assert(s.size() > 0);

      bool dont_preprocess = false;
      std::string feat_name = s;
      if (s[0] == '*')
      {
        dont_preprocess = true;
        feat_name = s.substr(1);
      }

      if (feat_name == "form")
      {
        add_feature(feat_name);
        m_form = m_feat2idx[feat_name];
      }
      else if (feat_name == "lc(form)")
      {
        add_feature(feat_name);
        m_form_lc = m_feat2idx[feat_name];
      }
      else if (feat_name == "upos")
      {
        add_feature("upos");
        m_upos = m_feat2idx["upos"];
      }
      else if (feat_name == "xpos")
      {
        add_feature("xpos");
        m_xpos = m_feat2idx["xpos"];
      }
      else if (feat_name == "feats")
      {
        m_feats = true;
      }
      else if (feat_name == "eos")
      {
        add_feature("eos");
        m_eos = m_feat2idx["eos"];
      }
      else if (feat_name == "rel")
      {
        add_feature("rel");
        m_rel = m_feat2idx["rel"];
      }
      else if (s[0] == '-')
      {
        std::string feat_name = s.substr(1);
        assert(feat_name.size() > 0);
        m_prohibited_feats.insert(feat_name);
      }
      else if (feat_name[0] >= 'A' && feat_name[0] <= 'Z')
      {
        // A single morphological feature (FEATS key, capitalized in UD, e.g.
        // "Gender"), as opposed to "feats" which takes all the keys found in
        // the data
        if (m_feat2idx.end() == m_feat2idx.find(feat_name))
        {
          add_feature(feat_name);
        }
        m_explicit_feats = true;
      }
      else
      {
        throw std::invalid_argument("Can't parse list of features: \"" + feats_to_train + "\"");
      }

      if (dont_preprocess)
      {
        m_dont_preprocess.insert(m_feat2idx[s.substr(1)]);
      }
    }
  }

  inline static bool needs_preprocessing()
  {
    return true;
  }

  inline void preprocess(const Token& token)
  {
    if (m_feats)
    {
      for (const auto& fv : token.feats())
      {
        if (m_prohibited_feats.end() != m_prohibited_feats.find(fv.first))
        {
          continue;
        }
        if (m_feat2idx.end() == m_feat2idx.find(fv.first))
        {
          m_feat2idx[fv.first] = m_idx2feat.size();
          m_idx2feat.push_back(fv.first);
        }
      }
    }
  }

  inline size_t get_feat_id(const std::string& name) const
  {
    const auto it = m_feat2idx.find(name);
    if (m_feat2idx.cend() == it)
    {
      throw std::runtime_error("Unknown feature name.");
    }
    return it->second;
  }

  // An empty UPOS or XPOS ("_" in the CoNLL-U file) as a class of its own
  inline static std::string missing_as_underscore(const std::string& value)
  {
    return value.empty() ? std::string("_") : value;
  }

  inline std::string feat_value(const Token& token, int feat_no) const
  {
    assert(feat_no >= 0);

    if (-1 != m_form && m_form == feat_no)
    {
      return TokenStrFeatExtractor<Token>::feat_value(token, 0);
    }
    else if (-1 != m_form && m_form == feat_no)
    {
      return TokenStrFeatExtractor<Token>::feat_value(token, 1);
    }
    else if (-1 != m_upos && m_upos == feat_no)
    {
      return missing_as_underscore(token.upos());
    }
    else if (-1 != m_xpos && m_xpos == feat_no)
    {
      // A treebank without xpos (all "_", read as "") must not be learned as
      // a real tag: the tagger's class dictionaries have no UNK, the empty
      // value is left out of them and get_idx("") returns 0, the first tag
      // ("ADJ" for Greek GDT+GUD), which LIMA then output as the UPOS. As
      // input of the parser, "_" is unknown to the models trained before
      // (UNK, as "" was) and a value of its own for the new ones.
      return missing_as_underscore(token.xpos());
    }
    else if (-1 != m_rel && m_rel == feat_no)
    {
      return token.deprel();
    }
    else if (-1 != m_eos && m_eos == feat_no)
    {
      return token.eos() ? "Yes" : "No";
    }
    else if (m_feats || m_explicit_feats)
    {
      assert(size_t(feat_no) < m_idx2feat.size());
      const std::string feat_name = m_idx2feat[feat_no];
      const auto& fv = token.feats();
      auto it = fv.find(feat_name);
      if (fv.end() == it)
      {
        return "-";
      }
      assert(!it->second.empty());
      assert(it->second.size() == 1);
      return *(it->second.begin());
    }

    throw std::invalid_argument("Unknown feature identifier");
  }

  inline bool should_preprocess_feature(int feat_no) const
  {
    return m_dont_preprocess.cend() == m_dont_preprocess.find(feat_no);
  }

  inline size_t size() const
  {
    return m_idx2feat.size();
  }

  std::vector<std::string> feats() const
  {
    return m_idx2feat;
  }
};

} // namespace deeplima

#endif
