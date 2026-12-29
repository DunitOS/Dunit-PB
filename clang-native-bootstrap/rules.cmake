# Link objects via LLD using the known static musl ELF loader ABI.
# The Dunit triple is deliberately retained for compilation; its generic
# driver otherwise delegates executable linking to the host GCC toolchain.
set(native_link "--no-default-config --target=x86_64-unknown-linux-musl --ld-path=${B}/ld.lld --sysroot=${S} -nostdlib -static -Wl,-z,separate-loadable-segments,-z,noexecstack,-z,relro,-z,now,--gc-sections,--no-undefined")
set(crt_start "${S}/lib/crt1.o ${S}/lib/crti.o")
set(crt_end "${S}/lib/crtn.o")
set(runtime_libs "${P}/libcxx/lib/libc++.a ${P}/libcxxabi/lib/libc++abi.a ${P}/libunwind/lib/libunwind.a ${RT} ${S}/lib/libc.a")
set(CMAKE_C_LINK_EXECUTABLE "${B}/clang <FLAGS> <CMAKE_C_LINK_FLAGS> <LINK_FLAGS> ${native_link} ${crt_start} <OBJECTS> -o <TARGET> -Wl,--start-group <LINK_LIBRARIES> ${RT} ${S}/lib/libc.a -Wl,--end-group ${crt_end}")
set(CMAKE_CXX_LINK_EXECUTABLE "${B}/clang++ <FLAGS> <CMAKE_CXX_LINK_FLAGS> <LINK_FLAGS> ${native_link} ${crt_start} <OBJECTS> -o <TARGET> -Wl,--start-group <LINK_LIBRARIES> ${runtime_libs} -Wl,--end-group ${crt_end}")
