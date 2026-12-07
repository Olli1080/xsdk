# probe_stacktrace built through cmake/xsdk.cmake, for its side of XSDK_STACKTRACE (docs/scope/79-cpp-library.md,
# step 6): configured with -DXSDK_STACKTRACE=elf, as make cmake_stacktrace does, the link takes the ELF reader and the
# build puts the .elf beside the .xex.
cmake_minimum_required(VERSION 3.25)
project(cmake_stacktrace CXX)

find_package(Threads REQUIRED)

add_executable(cmake_stacktrace ../probe_stacktrace.cpp)
target_compile_features(cmake_stacktrace PRIVATE cxx_std_23)
# -g is the title's to choose; file and line come from its DWARF.
target_compile_options(cmake_stacktrace PRIVATE -O2 -g -Wall -Wextra -Werror)
target_link_libraries(cmake_stacktrace PRIVATE Threads::Threads)
xsdk_add_xex(cmake_stacktrace TITLE_ID 0x58534457 NAME "xsdk cmake_stacktrace")
