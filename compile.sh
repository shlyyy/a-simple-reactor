#!/bin/bash

set -e  # 遇到错误立即退出

if [[ "$1" == "--help" || "$1" == "-h" ]]; then
    echo "用法: $0 [选项]"
    echo "选项:"
    echo "  clean        清理构建目录"
    echo "  --help, -h   显示此帮助信息"
    exit 0
fi

# clean 和 rebuild 选项
if [[ "$1" == "clean" ]]; then
    echo "正在清理构建目录..."
    rm -rf build/ bin/
    echo "清理完成"
    exit 0
fi

echo "=========================================="
# 运行 CMake 配置
echo "正在配置 CMake..."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

# 编译项目
echo ""
echo "正在编译项目..."
cmake --build build -j$(nproc)

echo ""
tree -L 2 bin/
