@echo off
echo Compiling CS2 Timed Objective & Shockwave Simulator (MSVC x64 C++20)...
cl.exe /nologo /O2 /std:c++20 /EHsc /W4 /WX cs2_objective_radial_sim.cpp /Fe:cs2_objective_radial_sim.exe
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Compilation failed!
    exit /b %ERRORLEVEL%
)
echo Running cs2_objective_radial_sim.exe...
cs2_objective_radial_sim.exe
