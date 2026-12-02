@echo off
setlocal
where cl >nul 2>&1
if %errorlevel% equ 0 (
    echo [Build] Compiling with MSVC...
    cl /nologo /W4 /WX /O2 /std:c11 /DUNICODE /D_UNICODE src\core.c src\report_html.c src\nvml_diag.c src\win32_sys.c src\win32_ui.c src\win32_tray.c src\main.c /Fe:gamepulse.exe advapi32.lib powrprof.lib user32.lib gdi32.lib shell32.lib
    if errorlevel 1 exit /b 1
    cl /nologo /W4 /WX /O2 /std:c11 /DUNICODE /D_UNICODE src\core.c src\report_html.c tests\test_core.c /Fe:test_core.exe
    if errorlevel 1 exit /b 1
    test_core.exe
    exit /b %errorlevel%
)

where gcc >nul 2>&1
if %errorlevel% equ 0 (
    echo [Build] Compiling with MinGW-w64 GCC...
    gcc -std=c11 -DUNICODE -D_UNICODE -D__USE_MINGW_ANSI_STDIO=1 -Wall -Wextra -Werror -O2 -s src/core.c src/report_html.c src/nvml_diag.c src/win32_sys.c src/win32_ui.c src/win32_tray.c src/main.c -o gamepulse.exe -ladvapi32 -lpowrprof -luser32 -lgdi32 -lshell32
    if errorlevel 1 exit /b 1
    gcc -std=c11 -DUNICODE -D_UNICODE -D__USE_MINGW_ANSI_STDIO=1 -Wall -Wextra -Werror -O2 src/core.c src/report_html.c tests/test_core.c -o test_core.exe
    if errorlevel 1 exit /b 1
    test_core.exe
    exit /b %errorlevel%
)

echo [ERROR] Neither MSVC (cl.exe) nor MinGW-w64 (gcc.exe) found in PATH.
exit /b 1
