cmake_minimum_required(VERSION 3.5)

ADD_COMPILE_OPTIONS(-Wno-unused-result -Werror=format-overflow -Werror)

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    ADD_COMPILE_OPTIONS(-Wno-error=unused-variable -Wno-error=unused-but-set-variable)
endif()

SET(BUILD_SHARED_LIBS OFF)
SET(CMAKE_EXE_LINKER_FLAGS "-static")

# The sample only uses the public header teeio_validator_lib.h.
INCLUDE_DIRECTORIES(${SPDM_DEVICE_DIR}/include)

SET(src_lib_sample
    lib_sample.c
    )

ADD_EXECUTABLE(lib_sample ${src_lib_sample})
TARGET_LINK_LIBRARIES(lib_sample teeio_validator_lib)
