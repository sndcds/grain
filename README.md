# grain
A modern C++ framework for building native, cross-platform applications with a clean platform-independent API.


## Build the Library

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel 2
```


## Build the Demos

```bash
cmake -S demo -B build-demo-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-demo-release --parallel 2
```

## Build all tests

```bash
cmake -S . -B build-catch311 \
-DGRAIN_BUILD_TESTS=ON \
-DGRAIN_BUILD_EXAMPLES=OFF
```
