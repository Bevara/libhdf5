# libhdf5
This filter reads the largest array of an HDF5 or NetCDF-4 file, or the picture it holds, and passes it on as NetCDF classic for scigrid, which draws it.

It uses the [HDF5 library](https://github.com/HDFGroup/hdf5) of The HDF Group, for
reading only and from memory: no other file is ever opened.

Which array is taken, its missing values and the way it is turned follow the rules
given in [scigrid](https://github.com/Bevara/scigrid), whose `sci_select.c` and
`sci_picture.c` are also here. What goes out is a NetCDF file (CDF-5) of that array
alone, one value per pixel, at most 4096 a side:

- a grid, as 64-bit floating point, scale and offset applied, NaN where a value is
  missing; a coordinate `y` or `x` says when it has to be turned;
- a picture, as bytes, rows x columns x 3, palette and origin applied.

## What is read

| | Read | Not read |
|---|---|---|
| Storage | contiguous, compact and chunked; deflate, shuffle, fletcher32, szip, n-bit, scale-offset; groups | LZF, Blosc, Zstandard, LZ4, bzip2 and other plug-in filters; virtual datasets, values in other files, external links |
| Numbers | integers and floating point up to 64 bits, both byte orders | compounds, text, booleans and other enumerations, complex numbers |
| Arrays | two dimensions or more | one dimension |

## Building the HDF5 library

`lib/libhdf5.a` is HDF5 2.3.1 with emscripten's zlib and libaec 1.1.6 for szip,
without threads, tools or plug-ins. All its allocations go through `h5_malloc`,
`h5_calloc` and `h5_realloc` of `hdf5_read.c`, which hold damaged files to sizes
in proportion to theirs. A patch leaves out the conversions between types that
have a general form besides (a quarter of the module) and mends five faults met
with damaged files. Its licence and that of libaec, both BSD-style, are beside
it. `hdf5_stubs.c` has the functions of the C library that the solvers do not
export.

## Requirements

[CMake](https://cmake.org/) is used as a build system. To install it, follow
[Debian build instructions](developing_in_debian.md).

[Emscripten SDK](https://emscripten.org/) is required for building
WebAssembly artifacts. To install it, follow the
[Download and Install](https://emscripten.org/docs/getting_started/downloads.html)
guide:

```bash
cd $OPT

# Get the emsdk repo.
git clone https://github.com/emscripten-core/emsdk.git

# Enter that directory.
cd emsdk

# Download and install the latest SDK tools.
./emsdk install latest

# Make the "latest" SDK "active" for the current user. (writes ~/.emscripten file)
./emsdk activate latest
```

## Building the accessor

```bash
# Setup EMSDK and other environment variables. In practice EMSDK is set to be
# $OPT/emsdk.
source $OPT/emsdk/emsdk_env.sh

# Assuming you are in the root level of the cloned repo :
emcmake cmake .
emmake make
```

Once built, you can use and distribute libhdf5_1.wasm with your universal tags.

## Documentation

For more details, please visit our documentation at https://bevara.com/documentation/develop/.
