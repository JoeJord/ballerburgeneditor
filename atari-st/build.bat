@echo off
setlocal

if exist "C:\cygwin64\bin\bash.exe" (
    set "CYGWIN_BASH=C:\cygwin64\bin\bash.exe"
) else if exist "C:\cygwin\bin\bash.exe" (
    set "CYGWIN_BASH=C:\cygwin\bin\bash.exe"
) else (
    echo Cygwin bash.exe was not found in a standard Cygwin installation. 1>&2
    exit /b 1
)

pushd "%~dp0"
"%CYGWIN_BASH%" -c "PATH=/usr/bin:/bin:$PATH; mkdir -p ../out/artifacts && m68k-atari-mintelf-gcc -O2 -g -Wall -Wextra -std=c99 -Isrc -Isrc/io -Isrc/ui -Isrc/util -o ../out/artifacts/ballered.prg src/main.c src/io/file_open.c src/io/castle_data.c src/ui/menu.c src/ui/about_dialog.c src/ui/app_resources.c src/ui/document_window.c src/ui/castle_validator.c src/ui/app_alerts.c src/ui/toolbar.c src/ui/property_palette.c src/ui/util/ui_utils.c src/util/app_logger.c -lgem && cp src/BALLERED.RSC ../out/artifacts/BALLERED.RSC"
set "BUILD_RESULT=%ERRORLEVEL%"
popd
exit /b %BUILD_RESULT%
