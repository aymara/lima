# Copyright 2002-2020 CEA LIST
# SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

########### next test ###############

SET(LimaAnalyzerTest0_SRCS
    LimaAnalyzerTest0.cpp
)

set (LimaAnalyzerTest0_MOC_HEADERS LimaAnalyzerTest0.h)

add_executable(LimaAnalyzerTest0 ${LimaAnalyzerTest0_SRCS} ${LimaAnalyzerTest0_MOC_OUTFILES})
target_link_libraries(LimaAnalyzerTest0
    Qt${QT_VERSION_MAJOR}::Test

    lima-linguisticprocessing
    lima-common-datahandler
    lima-common-data
    lima-common-factory
    lima-common-fsaaccess
    lima-common-mediaprocessors
    lima-common-mediaticdata
    lima-common-misc
    lima-common-processunitframework
    lima-common
    lima-common-time
    lima-common-tools
    lima-common-xmlconfigurationfiles
    lima-linguisticprocessing
    lima-lp-analysisdumpers
    lima-lp-analysishandlers
    lima-lp-applyrecognizer
    lima-lp-automatoncompiler
    lima-lp-automaton
    lima-lp-bagofwords
    lima-lp-client
    lima-lp-compounds
    lima-lp-conllureader
    lima-lp-corefsolver
    lima-lp-entitytracker
    lima-lp-eventanalyzer
    lima-lp-helpers
    lima-lp-langdetector
    lima-lp-lineartextrepresentation
    lima-lp-linguisticanalysisstructure
    lima-lp-linguisticdata
    lima-lp-linguisticprocessing-core
    lima-lp-linguisticprocessors
    lima-lp-linguisticresources
    lima-lp-misc
    lima-lp-propertycode
    lima-lp-regexmatcher
    lima-lp-se-datetime
    lima-lp-semanticanalysis
    lima-lp-se-number
    lima-lp-se-person
    lima-lp-specificentities
    lima-lp-syntacticanalysis
    lima-lp-textsegmentation
    lima-lp-tgv
    lima-lp-wordsensetagger
    lima-xp-client
    lima-xp-core
    lima-xp-documentsreader
    lima-xp-qtsgmlentities
    lima-lp-analyzer
)

if (WITH_LEGACY_PIPELINES)
  target_compile_definitions(LimaAnalyzerTest0 PRIVATE LIMA_WITH_LEGACY_PIPELINES=1)
else()
  target_compile_definitions(LimaAnalyzerTest0 PRIVATE LIMA_WITH_LEGACY_PIPELINES=0)
endif()
# One test (and process) per test function, named from the header: each
# deepud analyzer uses about 3 GB that LIMA does not release when it is
# destroyed (issue on the memory of LimaAnalyzer), and the ten or so of one
# process exhausted the CI runners' memory (the test program was killed)
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/LimaAnalyzerTest0.h _lima_analyzer_tests
     REGEX "^[ \t]*void test_[A-Za-z0-9_]+\\(\\);")
foreach(_line ${_lima_analyzer_tests})
  string(REGEX REPLACE "^[ \t]*void (test_[A-Za-z0-9_]+)\\(\\);.*" "\\1" _test "${_line}")
  add_test(NAME LimaAnalyzerTest0.${_test} COMMAND LimaAnalyzerTest0 ${_test})
endforeach()

########### next test ###############

SET(LimaAnalyzerTestForgedPipeline_SRCS
    LimaAnalyzerTestForgedPipeline.cpp
)

set (LimaAnalyzerTestForgedPipeline_MOC_HEADERS LimaAnalyzerTestForgedPipeline.h)

add_executable(LimaAnalyzerTestForgedPipeline ${LimaAnalyzerTestForgedPipeline_SRCS} ${LimaAnalyzerTestForgedPipeline_MOC_OUTFILES})
target_link_libraries(LimaAnalyzerTestForgedPipeline
    Qt${QT_VERSION_MAJOR}::Test

    lima-linguisticprocessing
    lima-common-datahandler
    lima-common-data
    lima-common-factory
    lima-common-fsaaccess
    lima-common-mediaprocessors
    lima-common-mediaticdata
    lima-common-misc
    lima-common-processunitframework
    lima-common
    lima-common-time
    lima-common-tools
    lima-common-xmlconfigurationfiles
    lima-linguisticprocessing
    lima-lp-analysisdumpers
    lima-lp-analysishandlers
    lima-lp-applyrecognizer
    lima-lp-automatoncompiler
    lima-lp-automaton
    lima-lp-bagofwords
    lima-lp-client
    lima-lp-compounds
    lima-lp-conllureader
    lima-lp-corefsolver
    lima-lp-entitytracker
    lima-lp-eventanalyzer
    lima-lp-helpers
    lima-lp-langdetector
    lima-lp-lineartextrepresentation
    lima-lp-linguisticanalysisstructure
    lima-lp-linguisticdata
    lima-lp-linguisticprocessing-core
    lima-lp-linguisticprocessors
    lima-lp-linguisticresources
    lima-lp-misc
    lima-lp-propertycode
    lima-lp-regexmatcher
    lima-lp-se-datetime
    lima-lp-semanticanalysis
    lima-lp-se-number
    lima-lp-se-person
    lima-lp-specificentities
    lima-lp-syntacticanalysis
    lima-lp-textsegmentation
    lima-lp-tgv
    lima-lp-wordsensetagger
    lima-xp-client
    lima-xp-core
    lima-xp-documentsreader
    lima-xp-qtsgmlentities
    lima-lp-analyzer
)

add_test(NAME LimaAnalyzerTestForgedPipeline COMMAND LimaAnalyzerTestForgedPipeline)

########### next test ###############

# A ModEx package found through LIMA_MODEX (#125)
set (LimaAnalyzerTestModexPackage_MOC_HEADERS LimaAnalyzerTestModexPackage.h)

add_executable(LimaAnalyzerTestModexPackage LimaAnalyzerTestModexPackage.cpp
  ${LimaAnalyzerTestModexPackage_MOC_OUTFILES})
target_link_libraries(LimaAnalyzerTestModexPackage
    Qt${QT_VERSION_MAJOR}::Test

    lima-linguisticprocessing
    lima-common-datahandler
    lima-common-data
    lima-common-factory
    lima-common-fsaaccess
    lima-common-mediaprocessors
    lima-common-mediaticdata
    lima-common-misc
    lima-common-processunitframework
    lima-common
    lima-common-time
    lima-common-tools
    lima-common-xmlconfigurationfiles
    lima-linguisticprocessing
    lima-lp-analysisdumpers
    lima-lp-analysishandlers
    lima-lp-applyrecognizer
    lima-lp-automatoncompiler
    lima-lp-automaton
    lima-lp-bagofwords
    lima-lp-client
    lima-lp-compounds
    lima-lp-conllureader
    lima-lp-corefsolver
    lima-lp-entitytracker
    lima-lp-eventanalyzer
    lima-lp-helpers
    lima-lp-langdetector
    lima-lp-lineartextrepresentation
    lima-lp-linguisticanalysisstructure
    lima-lp-linguisticdata
    lima-lp-linguisticprocessing-core
    lima-lp-linguisticprocessors
    lima-lp-linguisticresources
    lima-lp-misc
    lima-lp-propertycode
    lima-lp-regexmatcher
    lima-lp-se-datetime
    lima-lp-semanticanalysis
    lima-lp-se-number
    lima-lp-se-person
    lima-lp-specificentities
    lima-lp-syntacticanalysis
    lima-lp-textsegmentation
    lima-lp-tgv
    lima-lp-wordsensetagger
    lima-xp-client
    lima-xp-core
    lima-xp-documentsreader
    lima-xp-qtsgmlentities
    lima-lp-analyzer
)

add_test(NAME LimaAnalyzerTestModexPackage COMMAND LimaAnalyzerTestModexPackage)

