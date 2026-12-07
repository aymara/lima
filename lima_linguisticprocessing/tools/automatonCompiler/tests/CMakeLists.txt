# Copyright 2021 CEA LIST
# SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

macro (TEST_RULES_DEPLOY)

  add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/execEnv/tests/src/rules/test.rules ${CMAKE_BINARY_DIR}/execEnv/tests/src/petit.lst
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/execEnv/tests/src
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_BINARY_DIR}/execEnv/tests/src
    DEPENDS src/rules/test.rules src/petit.lst
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    VERBATIM
  )

  add_custom_target(
    test_rules_deploy
    ALL
    DEPENDS
      ${CMAKE_BINARY_DIR}/execEnv/tests/src/rules/test.rules
      ${CMAKE_BINARY_DIR}/execEnv/tests/src/petit.lst
  )

endmacro ()
########### next test ###############
TEST_RULES_DEPLOY()

SET(AutomatonCompilerUseTest0_SRCS
   AutomatonCompilerUseTest0.cpp
)

add_executable(AutomatonCompilerUseTest0 ${AutomatonCompilerUseTest0_SRCS} ${AutomatonCompilerUseTest0_MOC_OUTFILES})

target_link_libraries(AutomatonCompilerUseTest0
  Qt${QT_VERSION_MAJOR}::Test
)

if (WIN32)
  set(_lima_path_sep "$<SEMICOLON>")
else()
  set(_lima_path_sep ":")
endif()
add_test(
  NAME AutomatonCompilerUseTest0
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/execEnv
  COMMAND  ${CMAKE_COMMAND} -E env
    LIMA_PWD=${CMAKE_BINARY_DIR}/execEnv
    COMPILE_RULES=$<TARGET_FILE:compile-rules>
    LIMA_CONF=${CMAKE_BINARY_DIR}/execEnv/src/conf${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/config
    LIMA_RESOURCES=${CMAKE_BINARY_DIR}/execEnv/resources
    LD_LIBRARY_PATH=${CMAKE_BINARY_DIR}/execEnv/lib/:${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_LIBDIR}:$ENV{LD_LIBRARY_PATH}
    $<TARGET_FILE:AutomatonCompilerUseTest0>
  )


########### next test ###############

SET(SubPartIndexTest_SRCS
   SubPartIndexTest.cpp
)

add_executable(SubPartIndexTest ${SubPartIndexTest_SRCS})

target_include_directories(SubPartIndexTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)

target_link_libraries(SubPartIndexTest
  lima-lp-automatoncompiler
  Qt${QT_VERSION_MAJOR}::Test
)

add_test(NAME SubPartIndexTest COMMAND SubPartIndexTest)

########### next test ###############

SET(SubAutomatonNamedIndexTest_SRCS
   SubAutomatonNamedIndexTest.cpp
)

add_executable(SubAutomatonNamedIndexTest ${SubAutomatonNamedIndexTest_SRCS})

target_link_libraries(SubAutomatonNamedIndexTest
  Qt${QT_VERSION_MAJOR}::Test
)

# compile-rules finds TEST-modex.xml in src/conf and its plugins in the
# execution environment, as for the compilation of LIMA's own rules.
add_test(
  NAME SubAutomatonNamedIndexTest
  COMMAND  ${CMAKE_COMMAND} -E env
    COMPILE_RULES=$<TARGET_FILE:compile-rules>
    RULES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/src/rules
    LIMA_CONF=${CMAKE_CURRENT_SOURCE_DIR}/src/conf${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/config${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/lib
    LIMA_RESOURCES=${CMAKE_BINARY_DIR}/execEnv/resources
    $<TARGET_FILE:SubAutomatonNamedIndexTest>
  )

########### next test ###############

# Issue #34: a repetition on one element of an alternative.
SET(RepetitionInAlternativeTest_SRCS
   RepetitionInAlternativeTest.cpp
)

add_executable(RepetitionInAlternativeTest ${RepetitionInAlternativeTest_SRCS})

target_link_libraries(RepetitionInAlternativeTest
  Qt${QT_VERSION_MAJOR}::Test
)

add_test(
  NAME RepetitionInAlternativeTest
  COMMAND  ${CMAKE_COMMAND} -E env
    COMPILE_RULES=$<TARGET_FILE:compile-rules>
    RULES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/src/rules
    LIMA_CONF=${CMAKE_CURRENT_SOURCE_DIR}/src/conf${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/config${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/lib
    LIMA_RESOURCES=${CMAKE_BINARY_DIR}/execEnv/resources
    $<TARGET_FILE:RepetitionInAlternativeTest>
  )

########### next test ###############

# Issue #43: the index of an element of a group or of a sub-automaton
# containing an alternative.
SET(SubPartInGroupTest_SRCS
   SubPartInGroupTest.cpp
)

add_executable(SubPartInGroupTest ${SubPartInGroupTest_SRCS})

target_link_libraries(SubPartInGroupTest
  Qt${QT_VERSION_MAJOR}::Test
)

add_test(
  NAME SubPartInGroupTest
  COMMAND  ${CMAKE_COMMAND} -E env
    COMPILE_RULES=$<TARGET_FILE:compile-rules>
    RULES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/src/rules
    LIMA_CONF=${CMAKE_CURRENT_SOURCE_DIR}/src/conf${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/config${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/lib
    LIMA_RESOURCES=${CMAKE_BINARY_DIR}/execEnv/resources
    $<TARGET_FILE:SubPartInGroupTest>
  )

########### next test ###############

# Issue #42: sub-automatons shared by several rules files.
SET(SharedSubAutomatonTest_SRCS
   SharedSubAutomatonTest.cpp
)

add_executable(SharedSubAutomatonTest ${SharedSubAutomatonTest_SRCS})

target_link_libraries(SharedSubAutomatonTest
  Qt${QT_VERSION_MAJOR}::Test
)

add_test(
  NAME SharedSubAutomatonTest
  COMMAND  ${CMAKE_COMMAND} -E env
    COMPILE_RULES=$<TARGET_FILE:compile-rules>
    RULES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/src/rules
    LIMA_CONF=${CMAKE_CURRENT_SOURCE_DIR}/src/conf${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/config${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/lib
    LIMA_RESOURCES=${CMAKE_BINARY_DIR}/execEnv/resources
    $<TARGET_FILE:SharedSubAutomatonTest>
  )

########### next test ###############

# Issue #64: the units re"<regex>", and the negated units.
SET(RegexUnitTest_SRCS
   RegexUnitTest.cpp
)

add_executable(RegexUnitTest ${RegexUnitTest_SRCS})

target_link_libraries(RegexUnitTest
  Qt${QT_VERSION_MAJOR}::Test
)

add_test(
  NAME RegexUnitTest
  COMMAND  ${CMAKE_COMMAND} -E env
    COMPILE_RULES=$<TARGET_FILE:compile-rules>
    RULES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/src/rules
    LIMA_CONF=${CMAKE_CURRENT_SOURCE_DIR}/src/conf${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/config${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/lib
    LIMA_RESOURCES=${CMAKE_BINARY_DIR}/execEnv/resources
    $<TARGET_FILE:RegexUnitTest>
  )

########### next test ###############

# Issue #251: ModEx constraints and actions written in Python. The test embeds
# a Python interpreter (skipped if no Python library is found).
SET(PythonModexTest_SRCS
   PythonModexTest.cpp
)

add_executable(PythonModexTest ${PythonModexTest_SRCS})

target_include_directories(PythonModexTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../../../src)

target_link_libraries(PythonModexTest
  lima-lp-automaton
  Qt${QT_VERSION_MAJOR}::Test
)

add_test(
  NAME PythonModexTest
  COMMAND  ${CMAKE_COMMAND} -E env
    COMPILE_RULES=$<TARGET_FILE:compile-rules>
    RULES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/src/rules
    LIMA_CONF=${CMAKE_CURRENT_SOURCE_DIR}/src/conf${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/config${_lima_path_sep}${CMAKE_BINARY_DIR}/execEnv/lib
    LIMA_RESOURCES=${CMAKE_BINARY_DIR}/execEnv/resources
    PYTHONPATH=${CMAKE_CURRENT_SOURCE_DIR}/src/python
    $<TARGET_FILE:PythonModexTest>
  )
