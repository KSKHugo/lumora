@echo off
rem Lumora Sync fuer Windows: Doppelklick startet Lumora Sync und oeffnet die Oberflaeche im Browser.
rem Braucht Python 3.8 oder neuer (https://www.python.org). Fehlt es, oeffnet sich die Download-Seite.
setlocal
chcp 65001 >nul
cd /d "%~dp0"
set "PYTHONIOENCODING=utf-8"
set "PYTHONDONTWRITEBYTECODE=1"

rem Sprache fuer die Meldungen (de, en, es, fr, ja)
set "LANG2=en"
for /f %%L in ('powershell -NoProfile -Command "(Get-Culture).TwoLetterISOLanguageName" 2^>nul') do set "LANG2=%%L"

rem Python suchen: zuerst der py-Launcher von python.org, dann "python" (Microsoft Store oder PATH).
rem Der Platzhalter "python" von Windows ohne installiertes Python scheitert an dieser Pruefung.
set "PY="
set "CHECK=import sys; sys.exit(0 if sys.version_info >= (3, 8) else 1)"
py -3 -c "%CHECK%" >nul 2>nul && set "PY=py -3"
if not defined PY python -c "%CHECK%" >nul 2>nul && set "PY=python"
if not defined PY python3 -c "%CHECK%" >nul 2>nul && set "PY=python3"

if not defined PY goto nopython

%PY% -I lumora_sync_gui.py
if errorlevel 1 (
  echo.
  pause
)
exit /b

:nopython
if /i "%LANG2%"=="de" (
  echo Lumora Sync braucht Python 3. Es ist kostenlos.
  echo Die Download-Seite von python.org oeffnet sich jetzt. Installiere Python
  echo und starte danach "Lumora Sync.bat" erneut.
) else if /i "%LANG2%"=="es" (
  echo Lumora Sync necesita Python 3. Es gratuito.
  echo Ahora se abre la pagina de descarga de python.org. Instala Python
  echo y despues vuelve a abrir "Lumora Sync.bat".
) else if /i "%LANG2%"=="fr" (
  echo Lumora Sync a besoin de Python 3. Il est gratuit.
  echo La page de telechargement de python.org va s'ouvrir. Installez Python,
  echo puis relancez "Lumora Sync.bat".
) else if /i "%LANG2%"=="ja" (
  echo Lumora SyncにはPython 3が必要です（無料）。
  echo python.orgのダウンロードページを開きます。Pythonをインストールしてから、
  echo もう一度「Lumora Sync.bat」を開いてください。
) else (
  echo Lumora Sync needs Python 3. It is free.
  echo The python.org download page opens now. Install Python
  echo and then open "Lumora Sync.bat" again.
)
start "" "https://www.python.org/downloads/windows/"
echo.
pause
exit /b 1
