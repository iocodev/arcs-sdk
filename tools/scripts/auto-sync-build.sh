#!/bin/bash
set -e
# 此脚本用于修改根目录的 build.sh 后
# 自动将 build.sh 复制到各个项目目录

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
SDK_ROOT=$(cd "$SCRIPT_DIR/../.." && pwd)

if [ ! -f "$SDK_ROOT/build.sh" ]; then
    echo "Error: $SDK_ROOT/build.sh not found" >&2
    exit 1
fi

count=0
while IFS= read -r cmake_file; do
    if grep -q "find_package(listenai-cmake" "$cmake_file"; then
        project_dir=$(dirname "$cmake_file")
        cp "$SDK_ROOT/build.sh" "$project_dir/"
        echo "  -> $project_dir"
        ((count++)) || true
    fi
done < <(find "$SDK_ROOT" -type f -name "CMakeLists.txt")

echo "已同步 $count 个项目目录"
