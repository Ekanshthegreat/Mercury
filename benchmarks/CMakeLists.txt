cmake_minimum_required(VERSION 3.20)

# Benchmarks are plain executables with hand-rolled timing so the project keeps
# zero external dependencies. Each prints machine-readable lines
# ("bench,<name>,<metric>,<value>,<unit>") that scripts/ can collect, and each
# records the hypothesis it is testing at the top of the source.

add_executable(bench_submit_latency bench_submit_latency.cpp)
target_link_libraries(bench_submit_latency PRIVATE mercury_engine)

add_executable(bench_mixed bench_mixed.cpp)
target_link_libraries(bench_mixed PRIVATE mercury_engine)
add_executable(bench_allocations bench_allocations.cpp)
target_link_libraries(bench_allocations PRIVATE mercury_engine)
add_executable(bench_itch bench_itch.cpp)
target_link_libraries(bench_itch PRIVATE mercury_engine)
if(MERCURY_BUILD_TESTS)
    add_test(NAME itch_replay_smoke COMMAND bench_itch)
    add_test(NAME allocation_workload_smoke COMMAND bench_allocations)
    add_test(NAME mixed_workload_smoke COMMAND bench_mixed
        ${CMAKE_CURRENT_BINARY_DIR}/mixed-smoke.csv 100 10)
endif()

add_executable(bench_fifo bench_fifo.cpp)
target_link_libraries(bench_fifo PRIVATE mercury_engine)
