@echo off
setlocal
pushd "%~dp0"
where cl.exe >nul 2>&1
if errorlevel 1 (
    echo Open an x64 Native Tools Command Prompt for Visual Studio 2022.
    goto failed
)

if not defined IRIT_MMA_IRIT_DIR set "IRIT_MMA_IRIT_DIR=.."
if not defined IRIT_MMA_NLOPT_DIR if exist ".build\dependencies\nlopt-2.11.0\include\nlopt.h" set "IRIT_MMA_NLOPT_DIR=%CD%\.build\dependencies\nlopt-2.11.0"
if not defined IRIT_MMA_NLOPT_DIR set "IRIT_MMA_NLOPT_DIR=%IRIT_MMA_IRIT_DIR%\windowsVC2022\nlopt"
if not defined IRIT_MMA_THIRD_PARTY_DIR set "IRIT_MMA_THIRD_PARTY_DIR=C:\C"
set "IRIT_MMA_BUILD_DIR=.build\mma-release"
if not exist "%IRIT_MMA_BUILD_DIR%" mkdir "%IRIT_MMA_BUILD_DIR%"
if errorlevel 1 goto failed

cl /nologo /TC /O2 /W4 /MD /DNDEBUG /DHAVE_NLOPT ^
  /DWIN64 /D_AMD64_ /D__WINNT__ /D__OPENGL__ /D_CRT_SECURE_NO_WARNINGS ^
  /I"%IRIT_MMA_IRIT_DIR%" /I"%IRIT_MMA_NLOPT_DIR%\include" ^
  /Fo%IRIT_MMA_BUILD_DIR%\ /Fe%IRIT_MMA_BUILD_DIR%\test64.exe ^
  test.c optimization_config_parser.c /link /LTCG ^
  /LIBPATH:"%IRIT_MMA_IRIT_DIR%\windowsVC2022\lib64" ^
  /LIBPATH:"%IRIT_MMA_NLOPT_DIR%\lib" nlopt.lib ^
  iritExt64.lib iritGrap64.lib iritRndr64.lib iritUser64.lib ^
  iritBool64.lib iritPrsr64.lib iritVMdl64.lib iritMdl64.lib iritMvar64.lib ^
  iritTrim64.lib iritTriv64.lib iritTrng64.lib iritSymb64.lib ^
  iritCagd64.lib iritGeom64.lib iritMisc64.lib iritXtra64.lib ^
  "%IRIT_MMA_THIRD_PARTY_DIR%\libpng\lpng126\vs2022\libpng64.lib" ^
  "%IRIT_MMA_THIRD_PARTY_DIR%\giflib\lib\vs2022\libgif64.lib" ^
  "%IRIT_MMA_THIRD_PARTY_DIR%\ezxml\vs2022\libezxml64.lib" ^
  "%IRIT_MMA_THIRD_PARTY_DIR%\zlib\vs2022\zlib64.lib" ^
  comctl32.lib wsock32.lib ws2_32.lib mswsock.lib opengl32.lib glu32.lib ^
  gdi32.lib user32.lib advapi32.lib shell32.lib
if errorlevel 1 goto failed
copy /Y "%IRIT_MMA_NLOPT_DIR%\bin\nlopt.dll" "%IRIT_MMA_BUILD_DIR%\nlopt.dll" >nul
if errorlevel 1 goto failed
popd
exit /b 0

:failed
popd
exit /b 1
