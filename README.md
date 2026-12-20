# AI Report Scorer

Qt/C++ 桌面程序，用于读取 DOCX 实验报告、调用 AI 生成评分与评语，并安全写回结果。

## 功能

- DOCX 实验报告处理、自动评分与评语生成
- 网络与 API 调用异常提示
- 分数统一限制在 0–100；不存在基于姓名调整分数的规则
- 原子保存文件，包含辅助测试脚本

## 环境与构建

Windows、Qt 6.x、MinGW GCC、CMake，以及 CLion 或 Qt Creator。请根据本机 Qt、MinGW 与 CMake 安装位置配置 IDE Toolchain。

使用 CMake 配置后构建目标 `SCJ_design02_1` 并运行。

## 配置

AI API Key 仅通过运行时配置或环境变量提供，不要写入源码或提交到仓库。

## 已验证

DOCX 处理、评分边界、文件保存和 GUI 启动已完成验证。