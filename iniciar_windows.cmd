@echo off
setlocal
cd /d "%~dp0"

rem Verificar archivo de configuracion.
if not exist ".env" (
    echo [ERROR] No se encontro el archivo .env.
    pause
    exit /b 1
)

rem Configurar bibliotecas DLL de MSYS2 UCRT64.
set "PATH=C:\msys64\ucrt64\bin;%PATH%"

rem Verificar ejecutable actualizado (se prefiere la compilacion local).
set "SERVIDOR_EXE="
if exist "build-ucrt-local\servidor_estudiantes.exe" set "SERVIDOR_EXE=build-ucrt-local\servidor_estudiantes.exe"
if not defined SERVIDOR_EXE if exist "build-ucrt-nuevo\servidor_estudiantes.exe" set "SERVIDOR_EXE=build-ucrt-nuevo\servidor_estudiantes.exe"
if not defined SERVIDOR_EXE (
    echo [ERROR] No se encontro el ejecutable de AcademIA.
    pause
    exit /b 1
)

rem Clave interna compartida entre C++ y el servicio de IA.
rem Se genera en cada inicio y no se guarda en ningun archivo.
if not defined ACADEMIA_IA_API_KEY (
    for /f %%k in ('powershell -NoProfile -Command "[guid]::NewGuid().ToString('N') + [guid]::NewGuid().ToString('N')"') do set "ACADEMIA_IA_API_KEY=%%k"
)

rem Iniciar servicio de IA predictiva (FastAPI) en otra ventana.
set "IA_PYTHON="
if exist "IA\venv_local\Scripts\python.exe" set "IA_PYTHON=%~dp0IA\venv_local\Scripts\python.exe"
if not defined IA_PYTHON if exist "IA\venv\Scripts\python.exe" set "IA_PYTHON=%~dp0IA\venv\Scripts\python.exe"

if defined IA_PYTHON (
    echo Iniciando servicio de IA en http://127.0.0.1:8000 ...
    start "AcademIA - Servicio IA" /D "%~dp0IA\servicio" "%IA_PYTHON%" -m uvicorn main:app --host 127.0.0.1 --port 8000
) else (
    echo [AVISO] No se encontro el entorno de Python de la IA.
    echo         Las predicciones no estaran disponibles.
)

rem Iniciar servidor AcademIA.
echo ========================================
echo          INICIANDO ACADEMIA
echo ========================================
echo.
echo Direccion: http://127.0.0.1:8080
echo.

"%SERVIDOR_EXE%"

pause
endlocal
