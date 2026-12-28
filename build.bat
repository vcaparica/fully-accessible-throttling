@rem Six files at a time: with all cores busy, the compiler has crashed at random on the builder's computer.
@rem Builds everything and runs the C++ tests. Extra arguments go to cmake, for example -DFTA_PROBE=ON.
@call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
@cd /d "%~dp0"
@if "%FTA_BUILD%"=="" set FTA_BUILD=build
@cmake -S . -B %FTA_BUILD% -G Ninja -DCMAKE_BUILD_TYPE=Release %* >%FTA_BUILD%.cmake.log || (type %FTA_BUILD%.cmake.log & exit /b 1)
@cmake --build %FTA_BUILD% -j 6 || exit /b 1
@ctest --test-dir %FTA_BUILD% --output-on-failure
