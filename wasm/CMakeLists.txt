# WASM版 C ABI。Node用（試験）とブラウザ用（画面）を別々に作る。計算核とアダプターはネイティブと同じソース。
set(LBC_EMSCRIPTEN_VERSION 7.0.5)
if(NOT EMSCRIPTEN_VERSION VERSION_EQUAL LBC_EMSCRIPTEN_VERSION)
  message(FATAL_ERROR
    "Emscripten ${LBC_EMSCRIPTEN_VERSION} is required, found '${EMSCRIPTEN_VERSION}'")
endif()

set(LBC_WASM_EXPORTS
  _lbc_abi_version
  _lbc_sizeof_assess_input _lbc_sizeof_assess_output
  _lbc_sizeof_uart_input _lbc_sizeof_uart_output
  _lbc_assess _lbc_uart_time
  _malloc _free)
list(JOIN LBC_WASM_EXPORTS "," LBC_WASM_EXPORTS)

function(lbc_add_wasm_module target environment output_dir)
  add_executable(${target} $<TARGET_OBJECTS:lbc_c_abi>)
  target_link_libraries(${target} PRIVATE lbc_core)
  set_target_properties(${target} PROPERTIES
    LINKER_LANGUAGE CXX
    SUFFIX .mjs
    RUNTIME_OUTPUT_DIRECTORY ${output_dir})
  target_link_options(${target} PRIVATE
    --no-entry
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sENVIRONMENT=${environment}
    -sFILESYSTEM=0
    -sDYNAMIC_EXECUTION=0
    -sALLOW_MEMORY_GROWTH=0
    -sEXPORTED_FUNCTIONS=${LBC_WASM_EXPORTS}
    -sEXPORTED_RUNTIME_METHODS=HEAPU8)
endfunction()

set(LBC_SITE_DIR ${CMAKE_BINARY_DIR}/site)
lbc_add_wasm_module(lbc-node node ${CMAKE_BINARY_DIR}/node)
lbc_add_wasm_module(lbc-web web ${LBC_SITE_DIR})

# 画面一式を site/ にそろえる（この1フォルダーをローカルHTTPで配る）。
set(LBC_WEB_SOURCE ${PROJECT_SOURCE_DIR}/web)
set(site_files "")
foreach(name index.html style.css app.mjs input.mjs format.mjs messages.mjs lbc-abi.mjs)
  add_custom_command(
    OUTPUT ${LBC_SITE_DIR}/${name}
    COMMAND ${CMAKE_COMMAND} -E copy ${LBC_WEB_SOURCE}/${name} ${LBC_SITE_DIR}/${name}
    DEPENDS ${LBC_WEB_SOURCE}/${name})
  list(APPEND site_files ${LBC_SITE_DIR}/${name})
endforeach()
add_custom_target(lbc_site ALL DEPENDS ${site_files})
add_dependencies(lbc_site lbc-web)

if(LBC_BUILD_TESTS)
  set(LBC_NATIVE_REPLAY "" CACHE FILEPATH "Native lbc_abi_replay executable used as the reference")
  set(LBC_NODE "${CMAKE_CROSSCOMPILING_EMULATOR}" CACHE FILEPATH "Node.js executable for the WASM tests")
  set(test_dir ${PROJECT_SOURCE_DIR}/tests/wasm)
  add_test(NAME wasm_input COMMAND ${LBC_NODE} ${test_dir}/test_input.mjs)
  add_test(NAME wasm_abi COMMAND ${LBC_NODE} ${test_dir}/test_abi.mjs
    ${CMAKE_BINARY_DIR}/node/lbc-node.mjs)
  # ブラウザ試験ページ（照合・画面シナリオ）。input.bin と native.bin は wasm_parity が書き出す。
  set(browser_test_dir ${CMAKE_BINARY_DIR}/site-test)
  add_custom_target(lbc_site_test ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${LBC_SITE_DIR} ${browser_test_dir}
    COMMAND ${CMAKE_COMMAND} -E copy ${test_dir}/browser_parity.html ${test_dir}/browser_parity.mjs
      ${test_dir}/browser_ui.html ${test_dir}/browser_ui.mjs ${test_dir}/compare.mjs
      ${browser_test_dir})
  add_dependencies(lbc_site_test lbc_site)
  if(LBC_NATIVE_REPLAY)
    add_test(NAME wasm_parity COMMAND ${LBC_NODE} ${test_dir}/test_parity.mjs
      ${CMAKE_BINARY_DIR}/node/lbc-node.mjs ${LBC_NATIVE_REPLAY} ${browser_test_dir})
  else()
    message(WARNING "LBC_NATIVE_REPLAY is not set: the native/WASM parity test (wasm_parity) is NOT run")
  endif()
endif()
