// Copyright 2026 CEA LIST
// SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
//
// SPDX-License-Identifier: MIT

// Unit tests for word_shape, the word shape feature of the tagger.

#include <algorithm>
#include <iostream>
#include <string>

#include "deeplima/feat_extractors.h"

static int g_failures = 0;

static void check(const std::string& form, const std::string& expected)
{
  const std::string shape = deeplima::word_shape(form);
  if (shape != expected)
  {
    std::cerr << "FAIL: word_shape(\"" << form << "\") = \"" << shape << "\", expected \""
              << expected << "\"" << std::endl;
    ++g_failures;
  }
  const auto shapes = deeplima::word_shapes();
  if (std::find(shapes.begin(), shapes.end(), shape) == shapes.end())
  {
    std::cerr << "FAIL: \"" << shape << "\" missing from word_shapes()" << std::endl;
    ++g_failures;
  }
}

int main()
{
  check("maison", "lower");
  check("Paris", "Title");
  check("NASA", "UPPER");
  check("A", "U");
  check("a", "lower");
  check("iPhone", "Mixed");
  check("McDonald", "Mixed");
  check("1995", "digits");
  check("3,5", "digits");
  check("A380", "alnum");
  check(",", "punct");
  check("-", "punct");
  check("Jean-Pierre", "Title-");
  check("U.S.", "UPPER");
  check("Élysée", "Title");
  check("ÉTATS-UNIS", "UPPER-");
  check("Москва", "Title");
  check("北京", "lower");  // no case: as lowercase letters
  if (g_failures == 0) std::cout << "All tests passed" << std::endl;
  return g_failures == 0 ? 0 : 1;
}
