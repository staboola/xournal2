cmake_minimum_required(VERSION 3.12)
cmake_policy(VERSION 3.12)

file(GLOB_RECURSE xournalpp_sources *.cpp *.h)

if(NOT ENABLE_AUDIO)
    list(FILTER xournalpp_sources EXCLUDE REGEX "${PROJECT_SOURCE_DIR}/src/core/audio/.*" )
    list(FILTER xournalpp_sources EXCLUDE REGEX "${PROJECT_SOURCE_DIR}/src/core/control/AudioController.cpp" )
endif()
set(xournalpp_include_dirs "${CMAKE_CURRENT_SOURCE_DIR}")

# The graph engine (parser, evaluator, curve sampling) is pure C++ without GTK/GLib.
# It is built as its own library so that this stays enforced by the compiler.
list(FILTER xournalpp_sources EXCLUDE REGEX "${CMAKE_CURRENT_SOURCE_DIR}/graph/engine/.*")
file(GLOB_RECURSE graph_engine_sources graph/engine/*.cpp graph/engine/*.h)
add_library(graph-engine STATIC ${graph_engine_sources})
target_compile_features(graph-engine PUBLIC cxx_std_20)
target_link_libraries(graph-engine PUBLIC xoj::defaults)
target_include_directories(graph-engine PUBLIC ${xournalpp_include_dirs})
add_library(xoj::graph-engine ALIAS graph-engine)

add_library(xournalpp-core STATIC ${xournalpp_sources})
target_compile_features(xournalpp-core PUBLIC ${PROJECT_CXX_FEATURES})
target_compile_features(xournalpp-core PUBLIC cxx_std_20)
target_link_libraries(xournalpp-core
        PRIVATE xoj::util ${xournalpp_LDFLAGS}
        PUBLIC xoj::defaults xoj::external_modules xoj::graph-engine
        )
target_include_directories(xournalpp-core PUBLIC ${xournalpp_include_dirs})
add_library(xoj::core ALIAS xournalpp-core)
