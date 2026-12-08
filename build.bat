@echo off
setlocal
where cl >nul 2>&1
if %errorlevel% equ 0 (
    echo [Build] Compiling resources and binary with MSVC...
    rc /nologo /I res /fo gamepulse.res res\gamepulse.rc
    if errorlevel 1 exit /b 1
    cl /nologo /utf-8 /W4 /WX /O2 /std:c11 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS src\core.c src\report_html.c src\nvml_diag.c src\win32_gdiplus.c src\win32_sys.c src\win32_ui.c src\win32_tray.c src\main.c gamepulse.res /Fe:gamepulse.exe advapi32.lib powrprof.lib user32.lib gdi32.lib shell32.lib comdlg32.lib comctl32.lib
    if errorlevel 1 exit /b 1
    cl /nologo /utf-8 /W4 /WX /O2 /std:c11 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS src\core.c src\report_html.c tests\test_core.c /Fe:test_core.exe
    if errorlevel 1 exit /b 1
    test_core.exe
    exit /b %errorlevel%
)

where gcc >nul 2>&1
if %errorlevel% equ 0 (
    echo [Build] Compiling resources and binary with MinGW-w64 GCC...
    windres -I res res/gamepulse.rc -O coff -o gamepulse.res
    if errorlevel 1 exit /b 1
    gcc -std=c11 -finput-charset=UTF-8 -DUNICODE -D_UNICODE -D__USE_MINGW_ANSI_STDIO=1 -Wall -Wextra -Werror -O2 -s src/core.c src/report_html.c src/nvml_diag.c src/win32_gdiplus.c src/win32_sys.c src/win32_ui.c src/win32_tray.c src/main.c gamepulse.res -o gamepulse.exe -ladvapi32 -lpowrprof -luser32 -lgdi32 -lshell32 -lcomdlg32 -lcomctl32
    if errorlevel 1 exit /b 1
    gcc -std=c11 -finput-charset=UTF-8 -DUNICODE -D_UNICODE -D__USE_MINGW_ANSI_STDIO=1 -Wall -Wextra -Werror -O2 src/core.c src/report_html.c tests/test_core.c -o test_core.exe
    if errorlevel 1 exit /b 1
    test_core.exe
    exit /b %errorlevel%
)

echo [ERROR] Neither MSVC (cl.exe) nor MinGW-w64 (gcc.exe) found in PATH.
exit /b 1
