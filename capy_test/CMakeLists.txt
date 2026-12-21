cmake_minimum_required(VERSION 3.11)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    capy
    GIT_REPOSITORY https://github.com/cppalliance/capy.git
    GIT_TAG master
)
set(BOOST_CAPY_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BOOST_CAPY_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BOOST_CAPY_BUILD_BENCH OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(capy)

add_executable(hello_coro hello_coro.cpp)
add_executable(hello hello.cpp)
target_link_libraries(hello PRIVATE Boost::capy)
target_link_libraries(hello_coro PRIVATE Boost::capy)