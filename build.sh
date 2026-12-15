#!/usr/bin/env bash

cmake --build build "$@" || exit $?

cp -f "build/folder_sync.exe" "."
cp -f "build/project_generator.exe" "."

echo "folder_sync.exe built"
echo "project_generator.exe built"
