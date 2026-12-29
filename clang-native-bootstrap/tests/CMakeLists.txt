cmake_minimum_required(VERSION 3.20)
project(DunitNativeLLVMSmoke LANGUAGES CXX)
add_executable(clang-support-probe probe.cpp "${LLVM_SRC}/lib/Demangle/ItaniumDemangle.cpp")
target_include_directories(clang-support-probe PRIVATE "${LLVM_SRC}/include")
set_property(TARGET clang-support-probe PROPERTY CXX_STANDARD 20)
set_property(TARGET clang-support-probe PROPERTY CXX_STANDARD_REQUIRED ON)
target_compile_options(clang-support-probe PRIVATE -Oz -g0 -fno-rtti)
# The standalone demangler uses this generated header solely for its symbol
# export annotations. Explicit static build disables export annotations.
target_include_directories(clang-support-probe PRIVATE "${LLVM_CFG}")
target_compile_definitions(clang-support-probe PRIVATE LLVM_BUILD_STATIC=1)
