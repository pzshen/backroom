#!/usr/bin/env bash
# Linux / macOS 一键编译（需先安装 GLFW，见 README.md）
set -e
cd "$(dirname "$0")"

mkdir -p build
g++ -std=c++17 -O2 main.cpp src/glad.c -Iinclude -o build/backrooms \
    $(pkg-config --cflags --libs glfw3 2>/dev/null || echo "-lglfw") \
    -lGL -lm -ldl -lpthread 2>/dev/null || \
g++ -std=c++17 -O2 main.cpp src/glad.c -Iinclude -o build/backrooms \
    -lglfw -framework OpenGL -framework Cocoa -framework IOKit   # macOS 回退

cp -r shaders build/shaders
echo "编译完成：cd build && ./backrooms"
