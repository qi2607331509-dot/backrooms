@echo off
rem ==========================================================================
rem  build.bat -- 用 MSVC (VS2022 x64) 直接编译，无需 CMake
rem  用法：在仓库根目录双击或在命令行执行 build.bat
rem ==========================================================================
setlocal

set VCVARS="D:\Visual Studio\Visual Studio 2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist %VCVARS% (
    echo [!] 未找到 vcvars64.bat，请修改 build.bat 里的 VCVARS 路径
    exit /b 1
)
call %VCVARS% >nul

if not exist build mkdir build

cl /nologo /std:c++17 /EHsc /O2 /MD /W3 /utf-8 /D_CRT_SECURE_NO_WARNINGS ^
   /I third_party\glad_include /I third_party /I third_party\glfw-3.4\include ^
   /D_GLFW_WIN32 ^
   src\main.cpp src\Level.cpp src\Renderer.cpp src\Minimap.cpp src\Capture.cpp ^
   third_party\glad\src\glad.c ^
   third_party\glfw-3.4\src\context.c third_party\glfw-3.4\src\init.c ^
   third_party\glfw-3.4\src\input.c third_party\glfw-3.4\src\monitor.c ^
   third_party\glfw-3.4\src\platform.c third_party\glfw-3.4\src\vulkan.c ^
   third_party\glfw-3.4\src\window.c third_party\glfw-3.4\src\egl_context.c ^
   third_party\glfw-3.4\src\osmesa_context.c third_party\glfw-3.4\src\null_init.c ^
   third_party\glfw-3.4\src\null_joystick.c third_party\glfw-3.4\src\null_monitor.c ^
   third_party\glfw-3.4\src\null_window.c third_party\glfw-3.4\src\win32_init.c ^
   third_party\glfw-3.4\src\win32_joystick.c third_party\glfw-3.4\src\win32_module.c ^
   third_party\glfw-3.4\src\win32_monitor.c third_party\glfw-3.4\src\win32_thread.c ^
   third_party\glfw-3.4\src\win32_time.c third_party\glfw-3.4\src\win32_window.c ^
   third_party\glfw-3.4\src\wgl_context.c ^
   /Fo:build\ /Fe:build\backrooms.exe ^
   user32.lib gdi32.lib shell32.lib opengl32.lib

if errorlevel 1 (
    echo [!] 编译失败
    exit /b 1
)
echo.
echo [OK] build\backrooms.exe
endlocal