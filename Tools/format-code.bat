@echo off
setlocal DisableDelayedExpansion

set "formatter="
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"

for /f "delims=" %%I in ('where clang-format.exe 2^>nul') do if not defined formatter set "formatter=%%I"

if not defined formatter if exist "%vswhere%" for /f "delims=" %%I in ('"%vswhere%" -latest -products * -find VC\Tools\Llvm\x64\bin\clang-format.exe') do if not defined formatter set "formatter=%%I"

if not defined formatter (
    echo clang-format was not found. Add it to PATH or install the LLVM tools for Visual Studio.
    pause
    exit /b 1
)

pushd "%~dp0.." || exit /b 1

set "fileList=%TEMP%\steelengine-format-%RANDOM%-%RANDOM%.txt"

git -c core.quotepath=false ls-files -- "Source/*.c" "Source/*.cpp" "Source/*.h" "Source/*.hpp" > "%fileList%" && "%formatter%" -i --files="%fileList%"

set "formatExitCode=%errorlevel%"

if exist "%fileList%" del /q "%fileList%"

popd

if not "%formatExitCode%"=="0" pause

exit /b %formatExitCode%
