# NemoChonk (Mistral 5 Nano) family. N0.1: the reference fixtures every N0 kernel test reads.
add_library(nemochonk_ref INTERFACE)
target_include_directories(nemochonk_ref INTERFACE ${PROJECT_SOURCE_DIR}/models)
target_link_libraries(nemochonk_ref INTERFACE maya_artifact)
target_compile_definitions(nemochonk_ref INTERFACE NEMOCHONK_FIXTURE_DIR="${PROJECT_BINARY_DIR}/nemochonk-fixtures")

# N0.9: the dense / residual / head kernel library - one API per component (kernels/mm.hpp's matmuls,
# squared-ReLU dense FFN and FP32 head logits; kernels/hc.hpp's wide residual read / write), one
# implementation per build: the CPU backends (kernels/mm_cpu.cpp + kernels/hc_cpu.cpp, what the parity
# tests run) or the CUDA/HIP single source (kernels/mm.cu + kernels/hc.cu).
if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)
  set(NEMOCHONK_KERNELS_SRC kernels/mm.cu kernels/hc.cu)
else()
  set(NEMOCHONK_KERNELS_SRC kernels/mm_cpu.cpp kernels/hc_cpu.cpp)
endif()
add_library(nemochonk_kernels ${NEMOCHONK_KERNELS_SRC})
target_include_directories(nemochonk_kernels PUBLIC ${PROJECT_SOURCE_DIR}/models)
target_link_libraries(nemochonk_kernels PRIVATE maya_warnings)
if(MAYA_ENABLE_HIP)
  # the root's HIP GLOB covers src/ bench/ tests/ only; the family's source names its own language, and
  # maya_hip_runtime brings the compat cuda_runtime.h (-include) and the HIP runtime
  set_source_files_properties(kernels/mm.cu kernels/hc.cu PROPERTIES LANGUAGE HIP)
  target_link_libraries(nemochonk_kernels PRIVATE maya_hip_runtime)
endif()

if(MAYA_BUILD_TESTS)
  # N0.9's kernel tests: the synthetic ones (the rounding's tie / idempotence rules, the rows
  # dimension, the no-op contracts) need no fixtures; the golden-parity one walks the tiny model's
  # trunk with the library's own kernels and reads the tiny goldens like nemochonk_ref_test does.
  add_executable(nemochonk_dense_test tests/dense_test.cpp)
  target_link_libraries(nemochonk_dense_test PRIVATE nemochonk_kernels)
  if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)
    target_link_libraries(nemochonk_dense_test PRIVATE ${_maya_gpu_runtime_target})
  endif()
  add_test(NAME nemochonk_dense_test COMMAND nemochonk_dense_test)
  set_tests_properties(nemochonk_dense_test PROPERTIES LABELS nemochonk)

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
    add_executable(nemochonk_dense_fixture_test tests/dense_fixture_test.cpp)
    target_link_libraries(nemochonk_dense_fixture_test PRIVATE nemochonk_ref nemochonk_kernels)
    if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)
      target_link_libraries(nemochonk_dense_fixture_test PRIVATE ${_maya_gpu_runtime_target})
    endif()
    add_test(NAME nemochonk_dense_fixture_test COMMAND nemochonk_dense_fixture_test)
    set_tests_properties(nemochonk_dense_fixture_test PROPERTIES FIXTURES_REQUIRED nemochonk_fixtures
                     LABELS nemochonk)
  else()
    message(WARNING "nemochonk: python3 not found - nemochonk_fixtures, nemochonk_ref_test and nemochonk_dense_fixture_test are NOT registered")
  endif()
endif()