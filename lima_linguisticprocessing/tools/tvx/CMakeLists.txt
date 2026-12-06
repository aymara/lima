# SPDX-FileCopyrightText: 2022 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

include_directories(BEFORE ${CMAKE_SOURCE_DIR}/. ${CMAKE_SOURCE_DIR}/src )


########### next target ###############

SET(tvx_SRCS
   ReaderTestCase.cpp
   tvx.cpp
)

add_executable(tvx ${tvx_SRCS})

target_link_libraries(tvx
  lima-common-data
  lima-common-datahandler
  lima-common-factory
  lima-common-fsaaccess
  lima-common-mediaprocessors
  lima-common-mediaticdata
  lima-common-misc
  lima-common-processunitframework
  lima-common-tools
  lima-common-tools
  lima-common-xmlconfigurationfiles
  lima-lp-analysisdict
  lima-lp-analysisdumpers
  lima-lp-analysishandlers
  lima-lp-annotationgraph
  lima-lp-applyrecognizer
  lima-lp-automaton
  lima-lp-bagofwords
  lima-lp-client
  lima-lp-flattokenizer
  lima-lp-linguisticanalysisstructure
  lima-lp-linguisticdata
  lima-lp-linguisticprocessing-core
  lima-lp-linguisticprocessors
  lima-lp-linguisticresources
  lima-lp-misc
  lima-lp-morphologicanalysis
  lima-lp-postagger
  lima-lp-propertycode
  lima-lp-specificentities
  lima-lp-syntacticanalysis
  lima-lp-textsegmentation
  lima-lp-tgv
#   lima-xp-multimediadocumenthandler
  lima-xp-client
  lima-xp-core

  ${Boost_LIBRARIES}
  ${QT_LIBRARIES}
  ${optionalLibs}
)

install(TARGETS tvx DESTINATION bin
        COMPONENT runtime)


########### install files ###############

########### tests ###############

# The XML documents reader test (issue #138): tvx analyzes the documents of
# test-fre.xmlreader.xml with the ud-fra media and checks the offsets of the
# elements and tokens in the BoW output. It needs the installed configuration
# (run ctest after install) and the fra-UD_French-MERGE models
# (lima_models.py -l fra); it is skipped without them. The data is copied in
# the build tree because tvx writes its outputs next to its inputs.
set(TVX_TEST_DATA_DIR ${CMAKE_CURRENT_BINARY_DIR}/xmlreader)
foreach(_file
    test-fre.xmlreader.xml
    text-fre.xmlreader.1.xml
    text-fre.xmlreader.2.xml
    text-fre.xmlreader.3.xml
    text-fre.xmlreader.4.xml
    text-fre.xmlreader.5.xml
    text-fre.xmlreader.6.xml)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/../../data/${_file}
                 ${TVX_TEST_DATA_DIR}/${_file} COPYONLY)
endforeach()
add_test(NAME TvxXmlReaderFre
  COMMAND ${CMAKE_COMMAND}
    -DTVX=$<TARGET_FILE:tvx>
    -DMEDIA=ud-fra
    -DUDLANG=fra-UD_French-MERGE
    -DTEST_FILE=test-fre.xmlreader.xml
    -DINSTALL_RESOURCES=${CMAKE_INSTALL_PREFIX}/share/apps/lima/resources
    -P ${CMAKE_CURRENT_SOURCE_DIR}/RunTvxTest.cmake
  WORKING_DIRECTORY ${TVX_TEST_DATA_DIR})
set_tests_properties(TvxXmlReaderFre PROPERTIES
  SKIP_REGULAR_EXPRESSION "TVX_TEST_SKIPPED")
