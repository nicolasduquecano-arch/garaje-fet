@echo off
rem Arranca el servidor del Garaje FET.
rem La primera vez crea el entorno de Python (.venv) e instala las dependencias.
cd /d "%~dp0"

if not exist ".venv\Scripts\python.exe" (
    echo Creando el entorno de Python por primera vez...
    python -m venv .venv
    if errorlevel 1 (
        echo No se encontro Python. Instala Python 3 y vuelve a intentarlo.
        pause
        exit /b 1
    )
    ".venv\Scripts\python.exe" -m pip install -r requirements.txt
)

call ".venv\Scripts\activate.bat"
python main.py
pause
