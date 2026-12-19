# Link Mercury from another project

A standalone application needs two lines after defining its executable.

```cmake
find_package(Mercury CONFIG REQUIRED)
target_link_libraries(match PRIVATE Mercury::engine)
```

## Run the example

From the repository root, install the engine to a local prefix. The example
uses only the installed headers and library. CMake supplies C++20 and threads.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target mercury_engine
cmake --install build --prefix "$PWD/build/prefix"
cmake -S examples/consumer -B build/client -DCMAKE_PREFIX_PATH="$PWD/build/prefix"
cmake --build build/client
./build/client/match
```

```text
order 11 sold 40 at 101
order 12 sold 15 at 101
```

Two asks arrive at 101. The market buy takes 40 from order 11 and 15 from
order 12, leaving 45 on the book. Run `ctest --test-dir build/client` to
check the fill order. Rebuild clients when upgrading the engine.
