# QuickJS-ng v0.18.0, d7215b0ad3fc2c562e8317fd9bca058fd4863804
# Only the interpreter core is linked. The CLI and its OS modules are unused.
add_library(footnotes_quickjs STATIC quickjs.c dtoa.c libregexp.c libunicode.c)
set_target_properties(footnotes_quickjs PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES
                      FOLDER "External Libraries")
target_compile_definitions(footnotes_quickjs PRIVATE _GNU_SOURCE)
if(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
  target_compile_options(footnotes_quickjs PRIVATE /experimental:c11atomics /bigobj)
endif()
if(WIN32)
  target_compile_definitions(footnotes_quickjs PRIVATE WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0601
                             _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_DEPRECATE)
else()
  find_package(Threads REQUIRED)
  target_link_libraries(footnotes_quickjs PUBLIC m ${CMAKE_DL_LIBS} Threads::Threads)
endif()
disable_project_warnings(footnotes_quickjs)
