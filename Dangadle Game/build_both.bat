@echo off
setlocal

set "ROOT_DIR=%~dp0"
if "%ROOT_DIR:~-1%"=="\" set "ROOT_DIR=%ROOT_DIR:~0,-1%"

set "NATIVE_BUILD_DIR=%ROOT_DIR%\build"
set "WEB_BUILD_DIR=%ROOT_DIR%\build-web"

echo ==> Dangadle: building native (Windows) and web targets

if not exist "%NATIVE_BUILD_DIR%\CMakeCache.txt" (
  echo ==> Native build directory not configured. Configuring...
  cmake -S "%ROOT_DIR%" -B "%NATIVE_BUILD_DIR%"
  if errorlevel 1 goto :fail
)

echo ==> Building native Release target
cmake --build "%NATIVE_BUILD_DIR%" --config Release -j 8
if errorlevel 1 goto :fail

if not exist "%WEB_BUILD_DIR%\CMakeCache.txt" (
  echo ==> Web build directory not configured. Configuring with emcmake...
  where emcmake >nul 2>&1
  if errorlevel 1 (
    echo ERROR: emcmake not found in PATH. Install/activate Emscripten first.
    goto :fail
  )
  emcmake cmake -S "%ROOT_DIR%" -B "%WEB_BUILD_DIR%" -G Ninja
  if errorlevel 1 goto :fail
)

echo ==> Building web target
cmake --build "%WEB_BUILD_DIR%" -j 8
if errorlevel 1 goto :fail

echo ==> Done
echo Native output: %NATIVE_BUILD_DIR%\Release\Dangadle.exe
echo Web output dir: %WEB_BUILD_DIR%\web
exit /b 0

:fail
echo ==> Build failed.
exit /b 1
