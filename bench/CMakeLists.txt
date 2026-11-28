file(GLOB MYSTL_BENCH_SOURCES CONFIGURE_DEPENDS *.cpp)

find_package(Threads REQUIRED)

foreach(bench_src ${MYSTL_BENCH_SOURCES})
    get_filename_component(bench_name ${bench_src} NAME_WE)
    add_executable(${bench_name} ${bench_src})
    target_link_libraries(${bench_name} PRIVATE mystl Threads::Threads)
    target_compile_options(${bench_name} PRIVATE -O2 -Wall)
endforeach()
