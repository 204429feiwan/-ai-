@echo off
set GPP=D:\Clion\CLion 2026.1.1\bin\mingw\bin\g++.exe
set OUT=D:\SCJ design02-1\_build_err.txt
echo starting > "%OUT%"
"%GPP%" -c "D:\SCJ design02-1\docxhandler.cpp" -o "D:\SCJ design02-1\cmake-build-release\CMakeFiles\SCJ_design02_1.dir\docxhandler.cpp.obj" -I"D:\SCJ design02-1\cmake-build-release\SCJ_design02_1_autogen\include" -I"D:\SCJ design02-1\third_party\miniz" -isystem D:\QT\6.11.1\mingw_64\include\QtCore -isystem D:\QT\6.11.1\mingw_64\include -isystem D:\QT\6.11.1\mingw_64\mkspecs\win32-g++ -isystem D:\QT\6.11.1\mingw_64\include\QtGui -isystem D:\QT\6.11.1\mingw_64\include\QtWidgets -isystem D:\QT\6.11.1\mingw_64\include\QtNetwork -std=gnu++20 -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_NETWORK_LIB -O0 1>>"%OUT%" 2>&1
echo EXIT=%ERRORLEVEL%>>"%OUT%"
