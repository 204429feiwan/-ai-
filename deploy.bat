@echo off
setlocal

set QT_DIR=D:\QT\6.11.1\mingw_64
set BUILD_DIR=%~dp0cmake-build-debug
set EXE=%BUILD_DIR%\SCJ_design02_1.exe

if not exist "%EXE%" (
    echo 未找到 %EXE%
    echo 请先在 CLion 中编译项目。
    exit /b 1
)

echo 正在部署 Qt 依赖到 %BUILD_DIR% ...

"%QT_DIR%\bin\windeployqt.exe" --no-translations --no-system-d3d-compiler --no-opengl-sw "%EXE%"

if not exist "%BUILD_DIR%\plugins\tls" mkdir "%BUILD_DIR%\plugins\tls"
copy /Y "%QT_DIR%\plugins\tls\qschannelbackend.dll" "%BUILD_DIR%\plugins\tls\" >nul

echo.
echo 部署完成。请确认以下文件存在：
echo   %BUILD_DIR%\plugins\tls\qschannelbackend.dll
echo   %BUILD_DIR%\Qt6Network.dll
echo.
echo 然后重新运行程序。
echo.
echo 若要打包发给别人，请使用 Release 编译后运行 package.bat。

endlocal
