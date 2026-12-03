get_filename_component(BLOOMML_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(BLOOMML_LAB_STAGE13_DIR "$ENV{BLOOMML_LAB_STAGE13_DIR}")
if(NOT EXISTS "${BLOOMML_LAB_STAGE13_DIR}/Stage13Weights.h")
  message(FATAL_ERROR "Generate the verified Stage13Weights.h and export BLOOMML_LAB_STAGE13_DIR first")
endif()
idf_component_register(SRCS "benchmark.cpp"
  INCLUDE_DIRS "${BLOOMML_ROOT}/test/lab"
               "${BLOOMML_ROOT}/lib/environment_control/src"
               "${BLOOMML_LAB_STAGE13_DIR}"
  REQUIRES esp_timer heap freertos)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
