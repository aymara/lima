# Copyright 2021 CEA LIST
# SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT
# Unit test for the biaffine label decoder. Built only in standalone deeplima
# builds (see the guard around add_subdirectory(tests) in ../CMakeLists.txt).
add_executable(test_label_decoder test_label_decoder.cpp)
target_link_libraries(test_label_decoder PRIVATE torch_modules ${TORCH_LIBRARIES})
add_test(NAME test_label_decoder COMMAND test_label_decoder)

add_executable(test_eigen_label_decoder test_eigen_label_decoder.cpp)
target_link_libraries(test_eigen_label_decoder PRIVATE torch_modules ${TORCH_LIBRARIES})
add_test(NAME test_eigen_label_decoder COMMAND test_eigen_label_decoder)

add_executable(test_segmentation_decoder test_segmentation_decoder.cpp)
target_link_libraries(test_segmentation_decoder PRIVATE ICU::uc)
add_test(NAME test_segmentation_decoder COMMAND test_segmentation_decoder)

# Suffix edit rules for lemmatizing words missing from the dictionary
# (header-only, ICU only)
add_executable(test_lemm_rules test_lemm_rules.cpp)
target_link_libraries(test_lemm_rules PRIVATE ICU::uc)
add_test(NAME test_lemm_rules COMMAND test_lemm_rules)

# Structured (Viterbi) decoding of the tagger outputs (header-only, Eigen)
add_executable(test_viterbi_decoding test_viterbi_decoding.cpp)
add_test(NAME test_viterbi_decoding COMMAND test_viterbi_decoding)

# The word shape feature of the tagger (header-only, ICU)
add_executable(test_word_shape test_word_shape.cpp)
target_link_libraries(test_word_shape PRIVATE ICU::uc)
add_test(NAME test_word_shape COMMAND test_word_shape)
