@echo off
chcp 65001 >nul
setlocal

set "SCRIPT_DIR=%~dp0"
set "MD=%SCRIPT_DIR%实验报告评语生成工具-使用说明.md"
set "DOCX=%SCRIPT_DIR%实验报告评语生成工具-使用说明.docx"

where pandoc >nul 2>&1
if not errorlevel 1 (
    echo 使用 pandoc 转换...
    pandoc "%MD%" -o "%DOCX%" --from markdown --to docx
    if not errorlevel 1 (
        echo 完成: %DOCX%
        exit /b 0
    )
    echo pandoc 转换失败，尝试 Python 脚本...
)

where python >nul 2>&1
if errorlevel 1 (
    where py >nul 2>&1
    if errorlevel 1 (
        echo [错误] 未找到 pandoc 或 python。请安装 Pandoc 或 Python 后重试。
        echo 下载 Pandoc: https://pandoc.org/installing.html
        echo 备选: 用 Word 打开 %MD% 并另存为 .docx
        exit /b 1
    )
    set "PY=py -3"
) else (
    set "PY=python"
)

echo 使用 Python 脚本转换...
%PY% "%SCRIPT_DIR%md_to_docx.py" "%MD%" "%DOCX%"
if errorlevel 1 (
    echo [错误] 转换失败。
    exit /b 1
)

echo 完成: %DOCX%
exit /b 0
