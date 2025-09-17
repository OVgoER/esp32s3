@echo off
echo 正在设置ESP-IDF环境...

REM 清理可能冲突的环境变量
set CMAKE_GENERATOR=
set CMAKE_MAKE_PROGRAM=

REM 设置ESP-IDF环境变量
set IDF_PATH=F:\Espressif\frameworks\esp-idf-v5.4.2
set IDF_TOOLS_PATH=F:\Espressif\tools
set IDF_PYTHON_ENV_PATH=F:\Espressif\python_env\idf5.4_py3.11_env

REM 设置正确的PATH，ESP-IDF工具优先，排除STM32工具
set PATH=F:\Espressif\python_env\idf5.4_py3.11_env\Scripts;F:\Espressif\tools\ninja\1.12.1;F:\Espressif\tools\cmake\3.30.2\bin;F:\Espressif\tools\xtensa-esp-elf\esp-14.2.0_20241119\xtensa-esp-elf\bin;C:\Windows\system32;C:\Windows

REM 强制使用ESP-IDF的CMake和Ninja
set CMAKE_PROGRAM=F:\Espressif\tools\cmake\3.30.2\bin\cmake.exe
set NINJA_PROGRAM=F:\Espressif\tools\ninja\1.12.1\ninja.exe

REM 禁用CCACHE以避免编译器内部错误
set CCACHE_DISABLE=1

echo 清理构建目录...
if exist build\CMakeCache.txt del /f build\CMakeCache.txt
if exist build\CMakeFiles rmdir /s /q build\CMakeFiles

echo 准备构建目录...
if not exist build mkdir build

echo 开始构建项目...
F:\Espressif\python_env\idf5.4_py3.11_env\Scripts\python.exe F:\Espressif\frameworks\esp-idf-v5.4.2\tools\idf.py build

if %ERRORLEVEL% EQU 0 (
    echo.
    echo ✅ 构建成功！
    echo.
    echo 现在可以烧录固件：
    echo   build_project.bat flash
    echo.
    echo 或者烧录并监控：
    echo   build_project.bat flash monitor
) else (
    echo.
    echo ❌ 构建失败，请检查错误信息
)

if "%1"=="flash" (
    echo 正在烧录固件...
    F:\Espressif\python_env\idf5.4_py3.11_env\Scripts\python.exe F:\Espressif\frameworks\esp-idf-v5.4.2\tools\idf.py flash
)

if "%1"=="monitor" (
    echo 启动串口监控...
    F:\Espressif\python_env\idf5.4_py3.11_env\Scripts\python.exe F:\Espressif\frameworks\esp-idf-v5.4.2\tools\idf.py monitor
)

if "%2"=="monitor" (
    echo 启动串口监控...
    F:\Espressif\python_env\idf5.4_py3.11_env\Scripts\python.exe F:\Espressif\frameworks\esp-idf-v5.4.2\tools\idf.py monitor
)