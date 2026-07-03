cmake_minimum_required(VERSION 3.10)
project(ForexArbitrageEngine CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Default to Release if not specified
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
    # MSVC: aggressive optimization, no architecture-specific code
    add_compile_options(/O2 /Oi /Ot /GL)
    add_link_options(/LTCG)
else()
    # GCC/Clang: -O3 with safe baseline (not -march=native which breaks portability)
    add_compile_options(-O3 -march=x86-64-v2)
    add_link_options(-flto)
endif()

add_executable(ForexArbitrageEngine main.cpp ArbitrageEngine.cpp)
