# SPDX-FileCopyrightText: 2026 CEA LIST <gael.de-chalendar@cea.fr>
#
# SPDX-License-Identifier: MIT

# Runs tvx on a test file of the XML documents reader, for CTest:
#   cmake -DTVX=<tvx> -DMEDIA=<media> -DUDLANG=<model> -DTEST_FILE=<file>
#         -DINSTALL_RESOURCES=<dir> -P RunTvxTest.cmake
# The test fails when tvx returns a non-zero code. It is skipped (the test
# has SKIP_REGULAR_EXPRESSION "TVX_TEST_SKIPPED") when the deeplima models it
# needs are not installed, as the deepud tests of LimaAnalyzerTest0.

foreach(_var TVX MEDIA UDLANG TEST_FILE)
  if(NOT DEFINED ${_var})
    message(FATAL_ERROR "RunTvxTest.cmake: ${_var} is not set")
  endif()
endforeach()

# The resources directories searched by LIMA (buildResourcesDirectoriesList
# in lima_common/src/common/tools/FileUtils.cpp): the data home (where
# lima_models.py installs the models), then LIMA_RESOURCES or else the
# installed resources
set(_dirs)
if(NOT "$ENV{XDG_DATA_HOME}" STREQUAL "")
  list(APPEND _dirs "$ENV{XDG_DATA_HOME}/lima/resources")
elseif(CMAKE_HOST_WIN32 AND NOT "$ENV{USERPROFILE}" STREQUAL "")
  list(APPEND _dirs "$ENV{USERPROFILE}/.local/share/lima/resources")
elseif(NOT "$ENV{HOME}" STREQUAL "")
  list(APPEND _dirs "$ENV{HOME}/.local/share/lima/resources")
endif()
if(NOT "$ENV{LIMA_RESOURCES}" STREQUAL "")
  set(_lima_resources "$ENV{LIMA_RESOURCES}")
  if(NOT CMAKE_HOST_WIN32)
    string(REPLACE ":" ";" _lima_resources "${_lima_resources}")
  endif()
  list(APPEND _dirs ${_lima_resources})
elseif(DEFINED INSTALL_RESOURCES)
  list(APPEND _dirs "${INSTALL_RESOURCES}")
endif()

foreach(_model "RnnTokenizer/ud/tokenizer-${UDLANG}.pt"
               "RnnTagger/ud/tagger-${UDLANG}.pt")
  set(_found FALSE)
  foreach(_dir ${_dirs})
    if(EXISTS "${_dir}/${_model}")
      set(_found TRUE)
      break()
    endif()
  endforeach()
  if(NOT _found)
    message(STATUS "TVX_TEST_SKIPPED: model ${_model} not found in ${_dirs}")
    return()
  endif()
endforeach()

execute_process(
  COMMAND "${TVX}" "--language=${MEDIA}" "--meta" "udlang:${UDLANG}"
          "${TEST_FILE}"
  RESULT_VARIABLE _result)
if(NOT _result EQUAL 0)
  message(FATAL_ERROR "tvx failed on ${TEST_FILE} (exit code: ${_result})")
endif()
