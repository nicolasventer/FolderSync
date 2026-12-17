#!/usr/bin/env bash

cmake --build build "$@" || exit $?

cp -f "build/folder_sync" "."

echo "folder_sync built"
