# Charoite

<img src="frontend/public/logo.png" width="96" alt="Charoite logo" />

## Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=clang++
cmake --build build
```

## Run

```sh
./build/main/charoite ~/playground --host 0.0.0.0 --port 13000
```
