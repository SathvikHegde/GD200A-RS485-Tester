@echo off
echo ===================================================
echo  Building INVT GD200A RS485 Tester (C++ / MSVC)
echo ===================================================

if not exist build (
    mkdir build
)

echo.
echo [1/2] Configuring CMake Project...
cmake -B build -G "Visual Studio 17 2022" -A x64

if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [Fallback] Trying default CMake generator...
    cmake -B build
)

echo.
echo [2/2] Compiling Release Build...
cmake --build build --config Release

if %ERRORLEVEL% EQU 0 (
    echo.
    echo ===================================================
    echo  SUCCESS: Build Complete!
    echo  Executable: build\Release\GD200A_Tester.exe
    echo ===================================================
) else (
    echo.
    echo ===================================================
    echo  ERROR: Compilation failed. Check output above.
    echo ===================================================
)
