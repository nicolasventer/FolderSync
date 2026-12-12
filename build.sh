#!/usr/bin/env bash

cmake --build build "$@" || exit $?

cp -f "build/folder_sync.exe" "."

echo "folder_sync.exe built"
