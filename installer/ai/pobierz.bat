@echo off
chcp 65001 >nul
rem Uzycie: pobierz.bat glos ^| sluch [auto]
cd /d "%~dp0"
set BASE=https://github.com/k2-fsa/sherpa-onnx/releases/download
if "%1"=="glos" (
  set CO=głos AI, ok. 130 MB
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
echo Rozpakowuję, to potrwa do minuty...
if not exist %1 mkdir %1
glos.exe rozpakuj %1.pobierany %1
if errorlevel 1 goto unp
del %1.pobierany
echo Gotowe.
if not "%2"=="auto" pause
exit /b 0
:net
echo Nie udało się pobrać. Sprawdź internet. Możesz to powtórzyć w launcherze, na stronie AI.
goto fail
:bad
echo Pobrany plik jest uszkodzony albo inny niż sprawdzony, więc go usuwam. Spróbuj jeszcze raz w launcherze, na stronie AI.
del %1.pobierany
goto fail
:unp
echo Nie udało się rozpakować. Potrzeba ok. 1,2 GB wolnego miejsca. Zamknij overlay i spróbuj jeszcze raz.
:fail
pause
exit /b 1
