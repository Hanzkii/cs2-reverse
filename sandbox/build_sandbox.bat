@echo off
setlocal
echo =================================================================
echo  Building CS2 Playable 3D Sandbox (Win32 + DirectX 11 + C++20)
echo =================================================================

where cl.exe >nul 2>&1
if %ERRORLEVEL% neq 0 (
    if defined VCVARS64 (
        call "%VCVARS64%" >nul 2>&1
    ) else if exist "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" (
        call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
    ) else if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" (
        call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
    ) else (
        call vcvars64.bat >nul 2>&1
    )
)

cl.exe /nologo /std:c++20 /EHsc /W4 /WX /O2 /I.. main.cpp /link user32.lib d3d11.lib dxgi.lib d3dcompiler.lib /OUT:cs2_sandbox.exe
if %ERRORLEVEL% equ 0 (
    del *.obj >nul 2>&1
    echo [OK] Built cs2_sandbox.exe
) else (
    echo [FAIL] Build failed with error %ERRORLEVEL%.
    exit /b %ERRORLEVEL%
)
