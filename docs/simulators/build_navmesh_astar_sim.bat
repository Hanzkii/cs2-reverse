@echo off
echo Compiling CS2 NavMesh A* Pathfinding Simulator (MSVC x64 C++20)...
cl.exe /nologo /O2 /std:c++20 /EHsc /W4 /WX /DNDEBUG cs2_navmesh_astar_sim.cpp /Fe:cs2_navmesh_astar_sim.exe
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Compilation failed!
    exit /b %ERRORLEVEL%
)
echo Running cs2_navmesh_astar_sim.exe...
cs2_navmesh_astar_sim.exe
