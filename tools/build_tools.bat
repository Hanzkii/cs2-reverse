@echo off
setlocal
echo =================================================================
echo  Building CS2 Native C++20 Reverse Engineering Tools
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

cl.exe /nologo /std:c++20 /EHsc /W4 /WX /O2 scan_signatures.cpp /Fe:scan_signatures.exe
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

cl.exe /nologo /std:c++20 /EHsc /W4 /WX /O2 audit_portal_links.cpp /Fe:audit_portal_links.exe
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

cl.exe /nologo /std:c++20 /EHsc /W4 /WX /O2 generate_docs_bundle.cpp /Fe:generate_docs_bundle.exe
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

cl.exe /nologo /std:c++20 /EHsc /W4 /WX /O2 pe_profiler.cpp /Fe:pe_profiler.exe /link bcrypt.lib
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

cl.exe /nologo /std:c++20 /EHsc /W4 /WX /O2 xref_scan.cpp /Fe:xref_scan.exe
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

cl.exe /nologo /std:c++20 /EHsc /W4 /WX /O2 vtable_diff.cpp /Fe:vtable_diff.exe
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

del *.obj >nul 2>&1
echo [OK] Built scan_signatures.exe, audit_portal_links.exe, generate_docs_bundle.exe, pe_profiler.exe, xref_scan.exe, vtable_diff.exe
