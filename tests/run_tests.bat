@echo off
setlocal
set "SCRIPT_DIR=%~dp0"

python -c "import sys" >/dev/null 2>nul
if not errorlevel 1 goto USE_PYTHON
py -3 -c "import sys" >/dev/null 2>nul
if not errorlevel 1 goto USE_PYLAUNCHER

echo [ERROR] Working Python 3 not found on PATH. Install Python 3, or run via Git Bash: bash tests/run_tests.sh
exit /b 2

:USE_PYTHON
python "%SCRIPT_DIR%run_tests.py" %*
exit /b %errorlevel%

:USE_PYLAUNCHER
py -3 "%SCRIPT_DIR%run_tests.py" %*
exit /b %errorlevel%
