@echo off
if exist "build\Release\GD200A_Tester.exe" (
    start "" "build\Release\GD200A_Tester.exe"
) else if exist "build\GD200A_Tester.exe" (
    start "" "build\GD200A_Tester.exe"
) else (
    echo Executable not found. Running build first...
    call build.bat
    if exist "build\Release\GD200A_Tester.exe" (
        start "" "build\Release\GD200A_Tester.exe"
    )
)
