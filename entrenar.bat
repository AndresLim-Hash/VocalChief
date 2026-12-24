@echo off
rem Entrenamientos de VocalChief. Todos se pueden cortar con Ctrl+C; CLONE e INDEPENDENT continuan donde se quedaron.
rem   entrenar.bat preparar      convierte los datos de voz descargados (solo lo que falte)
rem   entrenar.bat comprobar     comprueba datos y modelos, no entrena
rem   entrenar.bat gpu           prueba de estabilidad de la grafica (1 min)
rem   entrenar.bat acordes       modelo de acordes (validacion cruzada y modelo final)
rem   entrenar.bat clone         vocoder CLONE
rem   entrenar.bat independent   voces INDEPENDENT (despues de clone)
rem   entrenar.bat todo          los tres, en ese orden
setlocal
cd /d "%~dp0"
set "PY=.venv-ml\Scripts\python.exe"
set "PYTHONUTF8=1"
if "%1"=="preparar" goto :preparar
if "%1"=="comprobar" goto :comprobar
if "%1"=="gpu" goto :gpu
if "%1"=="acordes" goto :acordes
if "%1"=="clone" goto :clone
if "%1"=="independent" goto :independent
if "%1"=="todo" goto :acordes
echo Uso: entrenar.bat preparar ^| comprobar ^| acordes ^| clone ^| independent ^| todo
exit /b 1

:preparar
%PY% -W ignore tools\ml\prepare.py audio || goto :fail
build\VcF0Export.exe data\voces44 || goto :fail
%PY% -W ignore tools\ml\prepare.py contenido || goto :fail
exit /b 0

:gpu
%PY% tools\ml\check_gpu.py || goto :fail
exit /b 0

:comprobar
%PY% -W ignore tools\train_chords.py || goto :fail
%PY% -W ignore tools\ml\train_clone.py || goto :fail
%PY% -W ignore tools\ml\train_independent.py || goto :fail
exit /b 0

:acordes
%PY% -W ignore tools\train_chords.py --entrenar --validacion progresion || goto :fail
%PY% -W ignore tools\train_chords.py --entrenar --validacion guitarrista || goto :fail
%PY% -W ignore tools\train_chords.py --entrenar --validacion ninguna || goto :fail
if not "%1"=="todo" exit /b 0

:clone
%PY% -W ignore tools\ml\train_clone.py --entrenar || goto :fail
if not "%1"=="todo" exit /b 0

:independent
if not exist data\models\clone\ultimo.pt echo Aviso: sin CLONE entrenado no se generaran audios de escucha.
%PY% -W ignore tools\ml\train_independent.py --entrenar || goto :fail
exit /b 0

:fail
echo ERROR: el proceso se ha detenido.
exit /b 1
