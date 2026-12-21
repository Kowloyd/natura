@echo off
rem NATURA - Windows 10/11 build (Visual Studio 2022, x64). Run ONLY after explicit approval.
cd /d "%~dp0\.."
cmake -B build-win -G "Visual Studio 17 2022" -A x64 -DNATURA_BUILD_TESTS=ON || exit /b 1
cmake --build build-win --config Release --parallel || exit /b 1
ctest --test-dir build-win -C Release --output-on-failure
