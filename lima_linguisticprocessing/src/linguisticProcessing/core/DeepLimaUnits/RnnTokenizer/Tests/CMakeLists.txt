# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

########### next test ###############

add_executable(AbbreviationRepairTest AbbreviationRepairTest.cpp)
target_include_directories(AbbreviationRepairTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(AbbreviationRepairTest Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Test)
target_compile_definitions(AbbreviationRepairTest PRIVATE
  ABBREVIATIONS_ENG="${CMAKE_CURRENT_SOURCE_DIR}/../abbreviations/abbreviations-eng.txt")

add_test(NAME AbbreviationRepairTest COMMAND AbbreviationRepairTest)
