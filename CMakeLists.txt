cmake_minimum_required(VERSION 3.16)
project(kaede_puyo_core CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(puyocore STATIC src/field.cpp src/controller.cpp)
target_include_directories(puyocore PUBLIC include)
if(MSVC)
  target_compile_options(puyocore PUBLIC /arch:AVX2 /O2)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
  target_compile_options(puyocore PUBLIC -mavx2 -mbmi2 -mpopcnt -O3)
else()
  target_compile_options(puyocore PUBLIC -O3)
endif()

add_executable(puyo_bench bench/bench.cpp)
target_link_libraries(puyo_bench PRIVATE puyocore)

add_executable(puyo_test test/test.cpp)
target_link_libraries(puyo_test PRIVATE puyocore)

enable_testing()
add_test(NAME puyo_test COMMAND puyo_test)
