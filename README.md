# grain
A modern C++ framework for building native, cross-platform applications with a clean platform-independent API.


## Build the Library

```bash
rm -rf build-release

cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel 2
```


## Build the Demos

```bash
cmake -S demo -B build-demo-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-demo-release --parallel 2


```

## Tests


### Build all
```bash
rm -rf build-catch311

cmake -S . -B build-catch311 \
    -DGRAIN_BUILD_TESTS=ON \
    -DGRAIN_BUILD_EXAMPLES=OFF
cmake --build build-catch311 --target GrainTests --parallel 2
```

### Run specific tests
```bash
./build-catch311/tests/GrainTests "[Text][Glyph]" \
--success \
--verbosity high \
-d yes
```


## Run tests

```bash
ctest --test-dir build-catch311 --output-on-failure
```

### Run tests by tag
```bash
./build-catch311/tests/GrainTests "[Text][Glyph]"
```


### List all available tests
```bash
./build-catch311/tests/GrainTests --list-tests
```







# Benchmarks

# Release build
cmake -S . -B build-bench-release \
-DCMAKE_BUILD_TYPE=Release \
-DGRAIN_BUILD_TESTS=OFF \
-DGRAIN_BUILD_BENCHMARKS=ON

cmake --build build-bench-release \
--target GrainFFTBenchmarks \
--parallel 2

## Configure
cmake -S . -B build-catch311 \
-DGRAIN_BUILD_TESTS=ON \
-DGRAIN_BUILD_BENCHMARKS=ON

## Build
cmake --build build-catch311 \
--target GrainFFTBenchmarks \
--parallel 2

## Run
./build-catch311/benchmarks/GrainFFTBenchmarks