cmake_minimum_required(VERSION 3.10)
project(RetrosynthesisOptimizer C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_library(retrocore STATIC
    src/ds/vector.c src/ds/list.c src/ds/stack.c src/ds/queue.c src/ds/heap.c
    src/ds/hashmap.c src/ds/bst.c src/ds/trie.c src/ds/dsu.c
    src/util.c src/ui.c src/strbuf.c src/graph.c src/loader.c src/plan.c
    src/dijkstra.c src/bpath.c src/pareto.c src/scenarios.c src/benchmark.c
    src/smiles.c src/rxntext.c)

if(MSVC)
    target_compile_definitions(retrocore PUBLIC _CRT_SECURE_NO_WARNINGS)
    target_compile_options(retrocore PRIVATE /W3)
else()
    target_compile_options(retrocore PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(retrocore PUBLIC m)
endif()

add_executable(retrosyn src/main.c)
target_link_libraries(retrosyn PRIVATE retrocore)

add_executable(retrosyn_tests tests/test_main.c)
target_link_libraries(retrosyn_tests PRIVATE retrocore)

enable_testing()
add_test(NAME unit_tests COMMAND retrosyn_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
