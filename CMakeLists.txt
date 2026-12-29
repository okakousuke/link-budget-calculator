cmake_minimum_required(VERSION 3.16)

project(link_budget_calculator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LBC_BUILD_TESTS "Build the native unit tests" ON)
option(LBC_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# 警告は有効化するが、fast-math 等の浮動小数最適化は付けない。
function(lbc_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /fp:precise /utf-8)
    if(LBC_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(LBC_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

add_library(lbc_core STATIC
  src/types.cpp
  src/rational.cpp
  src/video.cpp
  src/link.cpp
  src/compare.cpp
  src/display.cpp
)
target_include_directories(lbc_core
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)
lbc_set_warnings(lbc_core)

# C ABI アダプター（計算核とは別ターゲット）。
add_library(lbc_c_abi STATIC src/c_abi.cpp)
target_link_libraries(lbc_c_abi PUBLIC lbc_core)
lbc_set_warnings(lbc_c_abi)

if(LBC_BUILD_TESTS)
  enable_testing()
endif()

if(EMSCRIPTEN)
  add_subdirectory(wasm)
elseif(LBC_BUILD_TESTS)
  # WASM照合の基準：入力バイト列をネイティブC ABIへ渡し、戻り値と出力バイト列を書き出す。
  add_executable(lbc_abi_replay tests/wasm/abi_replay.cpp)
  target_link_libraries(lbc_abi_replay PRIVATE lbc_c_abi)
  lbc_set_warnings(lbc_abi_replay)
endif()

if(LBC_BUILD_TESTS)
  foreach(name rational video link compare acceptance)
    add_executable(lbc_test_${name} tests/test_${name}.cpp tests/test_main.cpp)
    target_include_directories(lbc_test_${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(lbc_test_${name} PRIVATE lbc_core)
    lbc_set_warnings(lbc_test_${name})
    add_test(NAME ${name} COMMAND lbc_test_${name})
  endforeach()

  # C ABI：C++側の差分・配置試験、代役を使う変換試験。
  add_executable(lbc_test_abi tests/test_abi.cpp tests/test_main.cpp)
  target_link_libraries(lbc_test_abi PRIVATE lbc_c_abi)
  # 代役が assess / uart_transfer_time を定義するため、アダプターは lbc_c_abi ではなくソースから組み込む。
  add_executable(lbc_test_abi_stub tests/test_abi_stub.cpp tests/test_main.cpp src/c_abi.cpp)
  target_link_libraries(lbc_test_abi_stub PRIVATE lbc_core)
  set(lbc_abi_tests abi abi_stub)
  if(WIN32)
    add_executable(lbc_test_abi_guard tests/test_abi_guard.cpp tests/test_main.cpp)
    target_link_libraries(lbc_test_abi_guard PRIVATE lbc_c_abi)
    list(APPEND lbc_abi_tests abi_guard)
  endif()
  foreach(name ${lbc_abi_tests})
    target_include_directories(lbc_test_${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    lbc_set_warnings(lbc_test_${name})
    add_test(NAME ${name} COMMAND lbc_test_${name})
  endforeach()

  # C言語からの呼出し試験。Cコンパイラがなければ黙って省かず警告する。
  include(CheckLanguage)
  check_language(C)
  if(CMAKE_C_COMPILER)
    enable_language(C)
    add_executable(lbc_test_abi_c tests/test_abi_c.c)
    target_include_directories(lbc_test_abi_c PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(lbc_test_abi_c PRIVATE lbc_c_abi)
    set_target_properties(lbc_test_abi_c PROPERTIES
      C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    lbc_set_warnings(lbc_test_abi_c)
    add_test(NAME abi_c COMMAND lbc_test_abi_c)
  else()
    message(WARNING "C compiler not found: the C-language ABI test (abi_c) is NOT built or run")
  endif()
endif()
