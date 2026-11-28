file(GLOB MYSTL_TEST_SOURCES CONFIGURE_DEPENDS *.cpp)

find_package(Threads REQUIRED)

add_executable(mystl_tests ${MYSTL_TEST_SOURCES})
target_link_libraries(mystl_tests PRIVATE mystl Threads::Threads)
target_compile_options(mystl_tests PRIVATE
    -Wall -Wextra -Wno-sign-compare -Wno-unused-parameter)

add_test(NAME mystl_tests COMMAND mystl_tests)
