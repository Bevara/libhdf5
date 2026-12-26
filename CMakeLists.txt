cmake_minimum_required(VERSION 3.7)
project(Filters)

include(filters.cmake)

# Hidden symbols: the HDF5 library and the stand-ins of hdf5_stubs.c are for this
# module only, not for the others of the page.
add_definitions(-fpic -fvisibility=hidden)

SET(LIBHDF5_SRC
        ${CMAKE_CURRENT_SOURCE_DIR}/dec_hdf5.c
        ${CMAKE_CURRENT_SOURCE_DIR}/hdf5_grid.c
        ${CMAKE_CURRENT_SOURCE_DIR}/hdf5_read.c
        ${CMAKE_CURRENT_SOURCE_DIR}/hdf5_stubs.c
        ${CMAKE_CURRENT_SOURCE_DIR}/sci_select.c
        ${CMAKE_CURRENT_SOURCE_DIR}/sci_picture.c
)

# HDF5, read-only use, and libaec for its szip compression. zlib is
# emscripten's.
SET(LIBHDF5_LIBS
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libhdf5.a
        ${CMAKE_CURRENT_SOURCE_DIR}/lib/libaec.a
)

SET(LIBHDF5_INC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/include/hdf5
)

# It defines functions the compiler knows, some by calling one another.
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/hdf5_stubs.c PROPERTIES
        COMPILE_OPTIONS "-fno-builtin")

add_filter(libhdf5
        "${LIBHDF5_SRC}"
        "${LIBHDF5_LIBS}"
        []
        ""
        "${LIBHDF5_INC}"
        "-s USE_ZLIB=1 -lz"
        "1")
