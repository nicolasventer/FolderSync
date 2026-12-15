@echo off
cmake --build build %*
if errorlevel 1 exit /b %errorlevel%

copy /Y "build\folder_sync.exe" "."
copy /Y "build\project_generator.exe" "."

echo "folder_sync.exe built"
echo "project_generator.exe built"