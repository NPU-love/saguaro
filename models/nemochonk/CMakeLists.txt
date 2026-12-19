# NemoChonk (Mistral 5 Nano) family. N0.1: the reference fixtures every N0 kernel test reads.
add_library(nemochonk_ref INTERFACE)
target_include_directories(nemochonk_ref INTERFACE ${PROJECT_SOURCE_DIR}/models)
target_link_libraries(nemochonk_ref INTERFACE maya_artifact)
target_compile_definitions(nemochonk_ref INTERFACE NEMOCHONK_FIXTURE_DIR="${PROJECT_BINARY_DIR}/nemochonk-fixtures")

# N0.3: the GDP kernel library - one API (kernels/gdp.hpp), one implementation per build: the CPU backend
# (kernels/gdp_cpu.cpp, what the parity tests run) or the CUDA/HIP single source (kernels/gdp.cu).
# N0.4 adds the chunked WY prefill (kernels/gdp_chunk.hpp) to the same target: gdp_chunk_cpu.cpp /
# gdp_chunk.cu on the same switch.  The backend macro tells the header's gdp_chunk_tile_max() (and the
# tests that read it) which tiers this build has - PUBLIC so a test reads the library's own answer.
if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)
  set(NEMOCHONK_KERNELS_SRC kernels/gdp.cu kernels/gdp_chunk.cu)
else()
  set(NEMOCHONK_KERNELS_SRC kernels/gdp_cpu.cpp kernels/gdp_chunk_cpu.cpp)
endif()
add_library(nemochonk_kernels ${NEMOCHONK_KERNELS_SRC})
target_include_directories(nemochonk_kernels PUBLIC ${PROJECT_SOURCE_DIR}/models)
target_link_libraries(nemochonk_kernels PRIVATE maya_warnings)
if(MAYA_ENABLE_CUDA)
  target_compile_definitions(nemochonk_kernels PUBLIC NEMOCHONK_BACKEND_CUDA=1)
elseif(MAYA_ENABLE_HIP)
  target_compile_definitions(nemochonk_kernels PUBLIC NEMOCHONK_BACKEND_HIP=1)
  # the root's HIP GLOB covers src/ bench/ tests/ only; the family's sources name their own language, and
  # maya_hip_runtime brings the compat cuda_runtime.h (-include) and the HIP runtime
  set_source_files_properties(kernels/gdp.cu kernels/gdp_chunk.cu PROPERTIES LANGUAGE HIP)
  target_link_libraries(nemochonk_kernels PRIVATE maya_hip_runtime)
else()
  target_compile_definitions(nemochonk_kernels PUBLIC NEMOCHONK_BACKEND_CPU=1)
endif()

if(MAYA_BUILD_TESTS)
  # N0.3's kernel tests: the synthetic ones (rollback by update count, the rows dimension, the element
  # ops) need no fixtures; the golden-parity ones read the tiny goldens like nemochonk_ref_test does.
  add_executable(nemochonk_gdp_test tests/gdp_test.cpp)
  target_link_libraries(nemochonk_gdp_test PRIVATE nemochonk_kernels)
  if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)
    target_link_libraries(nemochonk_gdp_test PRIVATE ${_maya_gpu_runtime_target})
  endif()
  add_test(NAME nemochonk_gdp_test COMMAND nemochonk_gdp_test)
  set_tests_properties(nemochonk_gdp_test PROPERTIES LABELS nemochonk)

  # N0.4's chunked WY prefill tests: the parity one (vs the step kernel, the f64 recurrence, the rows
  # dimension and the chunk boundaries) needs no fixtures; the gate one pins the dispatch rules alone
  # (no device); the fixture one walks the tiny goldens' GDP blocks through the chunk prefill.
  add_executable(nemochonk_gdp_chunk_test tests/gdp_chunk_test.cpp)
  target_link_libraries(nemochonk_gdp_chunk_test PRIVATE nemochonk_kernels)
  if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)
    target_link_libraries(nemochonk_gdp_chunk_test PRIVATE ${_maya_gpu_runtime_target})
  endif()
  add_test(NAME nemochonk_gdp_chunk_test COMMAND nemochonk_gdp_chunk_test)
  set_tests_properties(nemochonk_gdp_chunk_test PROPERTIES LABELS nemochonk)

  add_executable(nemochonk_gdp_chunk_gate_test tests/gdp_chunk_gate_test.cpp)
  target_link_libraries(nemochonk_gdp_chunk_gate_test PRIVATE nemochonk_kernels)
  add_test(NAME nemochonk_gdp_chunk_gate_test COMMAND nemochonk_gdp_chunk_gate_test)
  set_tests_properties(nemochonk_gdp_chunk_gate_test PROPERTIES LABELS nemochonk)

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

    add_executable(nemochonk_gdp_fixture_test tests/gdp_fixture_test.cpp)
    target_link_libraries(nemochonk_gdp_fixture_test PRIVATE nemochonk_ref nemochonk_kernels)
    if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)
      target_link_libraries(nemochonk_gdp_fixture_test PRIVATE ${_maya_gpu_runtime_target})
    endif()
    add_test(NAME nemochonk_gdp_fixture_test COMMAND nemochonk_gdp_fixture_test)
    set_tests_properties(nemochonk_gdp_fixture_test PROPERTIES FIXTURES_REQUIRED nemochonk_fixtures
                     LABELS nemochonk)

    add_executable(nemochonk_gdp_chunk_fixture_test tests/gdp_chunk_fixture_test.cpp)
    target_link_libraries(nemochonk_gdp_chunk_fixture_test PRIVATE nemochonk_ref nemochonk_kernels)
    if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)
      target_link_libraries(nemochonk_gdp_chunk_fixture_test PRIVATE ${_maya_gpu_runtime_target})
    endif()
    add_test(NAME nemochonk_gdp_chunk_fixture_test COMMAND nemochonk_gdp_chunk_fixture_test)
    set_tests_properties(nemochonk_gdp_chunk_fixture_test PROPERTIES FIXTURES_REQUIRED nemochonk_fixtures
                     LABELS nemochonk)
  else()
    message(WARNING "nemochonk: python3 not found - nemochonk_fixtures, nemochonk_ref_test, nemochonk_gdp_fixture_test and nemochonk_gdp_chunk_fixture_test are NOT registered")
  endif()
endif()
