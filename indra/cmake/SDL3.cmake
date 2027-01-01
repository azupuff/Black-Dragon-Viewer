# -*- cmake -*-
include_guard()
include(Linking)
include(Prebuilt)

add_library(ll::SDL3 INTERFACE IMPORTED)

use_prebuilt_binary(SDL3)
# A system SDL install may have an absolute install name outside the bundle.
target_link_libraries(ll::SDL3 INTERFACE "${LIBS_PREBUILT_DIR}/lib/release/libSDL3.dylib")
target_include_directories(ll::SDL3 SYSTEM INTERFACE "${LIBS_PREBUILT_DIR}/include/")
