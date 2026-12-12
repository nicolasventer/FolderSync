@echo off
cmake --build build %*
if errorlevel 1 exit /b %errorlevel%

copy /Y "build\folder_sync.exe" "."

echo "folder_sync.exe built"