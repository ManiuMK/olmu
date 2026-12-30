@echo off
rem Uzycie: pobierz.bat glos ^| sluch [auto]
cd /d "%~dp0"
set BASE=https://github.com/k2-fsa/sherpa-onnx/releases/download
if "%1"=="glos" (
  set CO=glos AI, ok. 130 MB
  set URL=%BASE%/tts-models/sherpa-onnx-supertonic-3-tts-int8-2026-05-11.tar.bz2
  set SUMA=82fa96f91c4ef8abaae3a14a3f4153facf88bed821d1f7331cec2700f432c427
) else if "%1"=="sluch" (
  set CO=rozumienie mowy, ok. 470 MB
  set URL=%BASE%/asr-models/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8.tar.bz2
  set SUMA=45894326b0394a80b928be7f80dad937e94275acd0ebbd8de356c95f4d539f9d
) else goto :eof
title LMU Overlay - pobieranie
echo Pobieram: %CO%
echo To jednorazowe. Nie zamykaj tego okna.
echo.
curl.exe -L --fail --retry 3 -o %1.pobierany "%URL%"
if errorlevel 1 goto net
certutil -hashfile %1.pobierany SHA256 | findstr /i "%SUMA%" >nul
if errorlevel 1 goto bad
echo.
echo Rozpakowuje, to potrwa do minuty...
if not exist %1 mkdir %1
glos.exe rozpakuj %1.pobierany %1
if errorlevel 1 goto unp
del %1.pobierany
echo Gotowe.
if not "%2"=="auto" pause
exit /b 0
:net
echo Nie udalo sie pobrac. Sprawdz internet. Mozna to powtorzyc z menu overlaya.
goto fail
:bad
echo Pobrany plik jest uszkodzony albo inny niz sprawdzony, usuwam go. Sprobuj jeszcze raz z menu overlaya.
del %1.pobierany
goto fail
:unp
echo Nie udalo sie rozpakowac. Potrzeba ok. 1,2 GB wolnego miejsca. Zamknij overlay i sprobuj jeszcze raz.
:fail
pause
exit /b 1
