cmake_minimum_required(VERSION 3.25)
project(RAGDatabaseUtility VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT DEFINED QAIRT_SDK_ROOT AND DEFINED ENV{QAIRT_SDK_ROOT})
    set(QAIRT_SDK_ROOT "$ENV{QAIRT_SDK_ROOT}")
endif()
if(NOT DEFINED QAIRT_SDK_ROOT)
    message(FATAL_ERROR "QAIRT_SDK_ROOT is not set. Pass -DQAIRT_SDK_ROOT=<path> or set env var QAIRT_SDK_ROOT.")
endif()
file(TO_CMAKE_PATH "${QAIRT_SDK_ROOT}" QAIRT_SDK_ROOT)

# Embedding (Genie) and vector-store (Annoy/VectorDB) implementations are shared with the
# ue-llmpipelines plugin rather than vendored here. LLMPIPELINES_PLUGIN_ROOT is the
# one required path; everything below it is derived but can still be overridden individually.
if(NOT DEFINED LLMPIPELINES_PLUGIN_ROOT AND DEFINED ENV{LLMPIPELINES_PLUGIN_ROOT})
    set(LLMPIPELINES_PLUGIN_ROOT "$ENV{LLMPIPELINES_PLUGIN_ROOT}")
endif()
if(NOT DEFINED LLMPIPELINES_PLUGIN_ROOT)
    message(FATAL_ERROR "LLMPIPELINES_PLUGIN_ROOT is not set. Pass -DLLMPIPELINES_PLUGIN_ROOT=<path> or set env var LLMPIPELINES_PLUGIN_ROOT.")
endif()
file(TO_CMAKE_PATH "${LLMPIPELINES_PLUGIN_ROOT}" LLMPIPELINES_PLUGIN_ROOT)

set(_llmp_src "${LLMPIPELINES_PLUGIN_ROOT}/Source")
if(NOT DEFINED GENIE_PROVIDER_ROOT)
    set(GENIE_PROVIDER_ROOT "${_llmp_src}/GenieLLMProvider/GenieLLMProvider")
endif()
if(NOT DEFINED VECTORDB_PROVIDER_ROOT)
    set(VECTORDB_PROVIDER_ROOT "${_llmp_src}/VectorDBProvider/VectorDBProvider")
endif()
if(NOT DEFINED LLMPIPELINES_NATIVE_ROOT)
    set(LLMPIPELINES_NATIVE_ROOT "${_llmp_src}/LLMPipelines/LLMPipelines")
endif()
if(NOT DEFINED ANNOY_ROOT)
    set(ANNOY_ROOT "${_llmp_src}/VectorDBProvider/ThirdParty/Annoy")
endif()
if(NOT DEFINED JSON_ROOT)
    set(JSON_ROOT "${_llmp_src}/ThirdParty/json")
endif()

# CMAKE_GENERATOR_PLATFORM is set only by the multi-config Visual Studio generators (from the
# presets' "architecture"). Any other generator leaves it empty, which silently selects the x64
# SDK libs and skips the NPU install rules below.
if(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64")
    set(_qairt_arch "aarch64-windows-msvc")
else()
    set(_qairt_arch "x86_64-windows-msvc")
endif()

add_subdirectory(third_party/spdlog)

# Genie headers are included plugin-style as "Genie/GenieXxx.h", so the include dir is one level
# up from the Genie/ folder itself.
set(GENIE_INCLUDE "${QAIRT_SDK_ROOT}/include")
set(GENIE_LIB     "${QAIRT_SDK_ROOT}/lib/${_qairt_arch}/Genie.lib")

add_executable(RAGDatabaseUtility
    src/RAGDatabaseUtility/main.cpp
    src/RAGDatabaseUtility/Chunkers.cpp
    src/RAGDatabaseUtility/RAGDatabase.cpp
    src/RAGDatabaseUtility/WritableChunkStore.cpp
    src/RAGDatabaseUtility/WritableVectorStore/WritableVectorStore.cpp
    src/RAGDatabaseUtility/WritableVectorDB.cpp
    "${GENIE_PROVIDER_ROOT}/Private/GenieEmbedder.cpp"
    "${GENIE_PROVIDER_ROOT}/Private/GenieInstances.cpp"
    "${GENIE_PROVIDER_ROOT}/Private/GenieHandles.cpp"
    "${GENIE_PROVIDER_ROOT}/Private/GenieConfig.cpp"
    "${GENIE_PROVIDER_ROOT}/Private/GenieLogUtils.cpp"
    "${VECTORDB_PROVIDER_ROOT}/Private/VectorStore/VectorStore.cpp"
    "${VECTORDB_PROVIDER_ROOT}/Private/ChunkStore.cpp"
    "${VECTORDB_PROVIDER_ROOT}/Private/VectorDB.cpp"
    "${LLMPIPELINES_NATIVE_ROOT}/Private/LLMPipelinesNative/Logging.cpp"
    "${LLMPIPELINES_NATIVE_ROOT}/Private/LLMPipelinesNative/Utils.cpp"
)

target_include_directories(RAGDatabaseUtility PRIVATE
    "${GENIE_INCLUDE}"
    # Parent of the args submodule, so its single header resolves as <args/args.hxx>.
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/spdlog/include"
    # The shared plugin sources are compiled into this target rather than linked, so the providers'
    # Private headers are part of this build's API -- narrowing their visibility breaks this build.
    "${GENIE_PROVIDER_ROOT}/Private"
    "${GENIE_PROVIDER_ROOT}/Public"
    "${VECTORDB_PROVIDER_ROOT}/Private"
    "${VECTORDB_PROVIDER_ROOT}/Public"
    "${LLMPIPELINES_NATIVE_ROOT}/Public"
    "${ANNOY_ROOT}/src"
    "${JSON_ROOT}/include"
)
# Annoy, pulled in through the vector-store backing header, calls fopen/strcpy/strerror directly.
target_compile_definitions(RAGDatabaseUtility PRIVATE _CRT_SECURE_NO_WARNINGS)
target_link_libraries(RAGDatabaseUtility PRIVATE "${GENIE_LIB}" spdlog::spdlog)

# ---- QAIRT runtime deployment -------------------------------------------------
# Unnamed component: exe + the platform's own QAIRT DLLs (CPU/GPU backends). An install that names
# no component still runs every rule below, npu included.
install(TARGETS RAGDatabaseUtility RUNTIME DESTINATION ".")
install(DIRECTORY "${QAIRT_SDK_ROOT}/lib/${_qairt_arch}/"
    DESTINATION "." FILES_MATCHING PATTERN "*.dll")

# ARM64 only: single "npu" component bundling all Hexagon versions, for the HTP backend. The exe and
# platform DLLs are repeated under the component so installing it alone yields a runnable folder.
# The skel dirs are flattened into one destination, so the few files they name identically across
# Hexagon versions end up being whichever version is installed last.
if(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64")
    install(TARGETS RAGDatabaseUtility RUNTIME DESTINATION "." COMPONENT npu)
    file(GLOB _hexagon_skel_dirs "${QAIRT_SDK_ROOT}/lib/hexagon-v*/unsigned")
    foreach(_skel_dir ${_hexagon_skel_dirs})
        install(DIRECTORY "${_skel_dir}/" DESTINATION "." COMPONENT npu)
    endforeach()
    install(DIRECTORY "${QAIRT_SDK_ROOT}/lib/${_qairt_arch}/"
        DESTINATION "." COMPONENT npu FILES_MATCHING PATTERN "*.dll")
endif()
