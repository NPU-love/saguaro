# NemoChonk (Mistral 5 Nano) family. N0.1: the reference fixtures every N0 kernel test reads.
add_library(nemochonk_ref INTERFACE)
target_include_directories(nemochonk_ref INTERFACE ${PROJECT_SOURCE_DIR}/models)
target_link_libraries(nemochonk_ref INTERFACE maya_artifact)
target_compile_definitions(nemochonk_ref INTERFACE NEMOCHONK_FIXTURE_DIR="${PROJECT_BINARY_DIR}/nemochonk-fixtures")

# N0.2: the loader + describe() + --describe CLI. The library is the header under loader/ (reachable
# through nemochonk_ref's include path, like ref/fixture.hpp); this is the family's one executable.
add_executable(nemochonk_describe loader/describe_main.cpp)
target_link_libraries(nemochonk_describe PRIVATE nemochonk_ref)

if(MAYA_BUILD_TESTS)
  find_program(MAYA_PYTHON3 python3)
  if(MAYA_PYTHON3)
    # the tiny GGUFs (sha256-checked) + the goldens = committed llama.cpp seams + ref.py, in the build dir
    add_test(NAME nemochonk_fixtures
             COMMAND ${MAYA_PYTHON3} ${PROJECT_SOURCE_DIR}/tools/nemochonk/goldens.py check
                     --out ${PROJECT_BINARY_DIR}/nemochonk-fixtures)
    set_tests_properties(nemochonk_fixtures PROPERTIES FIXTURES_SETUP nemochonk_fixtures LABELS nemochonk)
    add_executable(nemochonk_ref_test tests/ref_fixture_test.cpp)
    target_link_libraries(nemochonk_ref_test PRIVATE nemochonk_ref)
    add_test(NAME nemochonk_ref_test COMMAND nemochonk_ref_test)
    set_tests_properties(nemochonk_ref_test PROPERTIES FIXTURES_REQUIRED nemochonk_fixtures LABELS nemochonk)
    # N0.2: the loader's C++ test and the CLI's Python test (the CLI path is passed in; the test writes its
    # own tiny + nano-metadata GGUFs, so it needs no fixtures)
    add_executable(nemochonk_loader_test tests/loader_test.cpp)
    target_link_libraries(nemochonk_loader_test PRIVATE nemochonk_ref)
    add_test(NAME nemochonk_loader_test COMMAND nemochonk_loader_test)
    set_tests_properties(nemochonk_loader_test PROPERTIES FIXTURES_REQUIRED nemochonk_fixtures LABELS nemochonk)
    add_test(NAME nemochonk_loader_py
             COMMAND ${MAYA_PYTHON3} ${PROJECT_SOURCE_DIR}/tools/nemochonk/test_loader.py
                     --describe-bin $<TARGET_FILE:nemochonk_describe>)
    set_tests_properties(nemochonk_loader_py PROPERTIES LABELS nemochonk)
  else()
    message(WARNING "nemochonk: python3 not found - nemochonk_fixtures and nemochonk_ref_test are NOT registered")
  endif()
endif()
