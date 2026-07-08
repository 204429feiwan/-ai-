@echo off

setlocal EnableExtensions



rem 一键打包可分发版本：生成 dist\实验报告评语生成工具 并压缩为 zip



set "ROOT=%~dp0"

set "QT_DIR=D:\QT\6.11.1\mingw_64"

set "BUILD_DIR=%ROOT%cmake-build-release"

set "EXE=%BUILD_DIR%\SCJ_design02_1.exe"

set "DIST_NAME=实验报告评语生成工具"

set "DIST_ROOT=%ROOT%dist"

set "DIST_DIR=%DIST_ROOT%\%DIST_NAME%"

set "ZIP_FILE=%DIST_ROOT%\%DIST_NAME%.zip"



if not exist "%EXE%" (

    echo [错误] 未找到 Release 可执行文件：

    echo   %EXE%

    echo.

    echo 请先在 CLion 中选择 Release 配置并 Build 项目。

    exit /b 1

)



if not exist "%QT_DIR%\bin\windeployqt.exe" (

    echo [错误] 未找到 windeployqt：

    echo   %QT_DIR%\bin\windeployqt.exe

    echo.

    echo 请检查 QT_DIR 是否与本机 Qt 安装路径一致。

    exit /b 1

)



echo ========================================

echo  实验报告评语生成工具 - 打包脚本

echo ========================================

echo.

echo [1/4] 部署 Qt 运行库到 Release 目录 ...



"%QT_DIR%\bin\windeployqt.exe" --no-translations --no-system-d3d-compiler --no-opengl-sw "%EXE%"

if errorlevel 1 (

    echo [错误] windeployqt 执行失败。

    exit /b 1

)



if not exist "%BUILD_DIR%\plugins\tls" mkdir "%BUILD_DIR%\plugins\tls"

copy /Y "%QT_DIR%\plugins\tls\qschannelbackend.dll" "%BUILD_DIR%\plugins\tls\" >nul



echo.

echo [2/4] 整理分发目录 ...



if exist "%DIST_DIR%" rmdir /S /Q "%DIST_DIR%"

if not exist "%DIST_ROOT%" mkdir "%DIST_ROOT%"

mkdir "%DIST_DIR%"



copy /Y "%EXE%" "%DIST_DIR%\" >nul



for %%F in (

    Qt6Core.dll

    Qt6Gui.dll

    Qt6Widgets.dll

    Qt6Network.dll

    Qt6Svg.dll

    libgcc_s_seh-1.dll

    libstdc++-6.dll

    libwinpthread-1.dll

) do (

    if exist "%BUILD_DIR%\%%F" copy /Y "%BUILD_DIR%\%%F" "%DIST_DIR%\" >nul

)



for %%D in (

    platforms

    plugins

    tls

    imageformats

    styles

    iconengines

    networkinformation

    generic

) do (

    if exist "%BUILD_DIR%\%%D" (

        xcopy /E /I /Y /Q "%BUILD_DIR%\%%D" "%DIST_DIR%\%%D\" >nul

    )

)



if exist "%ROOT%docs\实验报告评语生成工具-使用说明.md" (

    copy /Y "%ROOT%docs\实验报告评语生成工具-使用说明.md" "%DIST_DIR%\使用说明.md" >nul

)



> "%DIST_DIR%\请先阅读.txt" (

    echo 实验报告评语生成工具

    echo.

    echo 使用方法：

    echo   1. 解压整个文件夹到任意位置

    echo   2. 双击 SCJ_design02_1.exe 启动

    echo   3. 在「AI 接口鉴权设置」中填入 DeepSeek API Key（sk- 开头）

    echo   4. 选择实验报告 docx 文件或文件夹，点击「开始生成评语」

    echo.

    echo 注意：

    echo   - 请勿单独移动 exe，须与本文件夹内 dll、plugins 等保持在一起

    echo   - 需要 Windows 10/11 64 位，并保持网络连接

    echo   - 更详细说明见「使用说明.md」

)



echo.

echo [3/4] 校验关键文件 ...



set "MISSING=0"

for %%F in (

    SCJ_design02_1.exe

    Qt6Core.dll

    Qt6Gui.dll

    Qt6Widgets.dll

    Qt6Network.dll

    platforms\qwindows.dll

    plugins\tls\qschannelbackend.dll

) do (

    if not exist "%DIST_DIR%\%%F" (

        echo   [缺少] %%F

        set "MISSING=1"

    )

)



if "%MISSING%"=="1" (

    echo.

    echo [错误] 分发包不完整，请检查 Release 编译与 Qt 部署。

    exit /b 1

)



echo   关键文件齐全。



echo.

echo [4/4] 压缩为 zip ...



if exist "%ZIP_FILE%" del /F /Q "%ZIP_FILE%"



powershell -NoProfile -Command "Compress-Archive -LiteralPath '%DIST_DIR%' -DestinationPath '%ZIP_FILE%' -Force"

if errorlevel 1 (

    echo [错误] 压缩失败。

    exit /b 1

)



echo.

echo ========================================

echo  打包完成

echo ========================================

echo.

echo  文件夹：%DIST_DIR%

echo  压缩包：%ZIP_FILE%

echo.

echo  将 zip 发给对方，解压后双击 SCJ_design02_1.exe 即可运行。

echo.



endlocal

