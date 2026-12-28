@call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
@cd /d "%~dp0"
@cl /nologo /EHsc /O1 rec.cpp /Fe:rec.exe
