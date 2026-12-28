@rem Builds the installer. First argument: the build folder. Second: the packaged mod, both counted from the repository.
@rem tools\package.ps1 calls this; see there.
@call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
@cd /d "%~dp0.."
@cmake -S installer -B %1 -G Ninja -DCMAKE_BUILD_TYPE=Release -DPAYLOAD_DIR=%2 >%1.cmake.log || (type %1.cmake.log & exit /b 1)
@cmake --build %1 || exit /b 1
