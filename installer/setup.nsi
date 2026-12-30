; Instalator LMU Overlay: bez praw administratora, z pobieraniem dodatkow i cicha aktualizacja (/S /UPDATE /D=folder).
Unicode true
SetCompressor /SOLID lzma
!include "MUI2.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"
!ifndef VERSION
  !error "Uzyj build.sh"
!endif
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LMU Overlay"
Name "LMU Overlay"
OutFile "..\build\LMU-Overlay-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\LMU Overlay"
InstallDirRegKey HKCU "${KEY}" "InstallLocation"
RequestExecutionLevel user
BrandingText "LMU Overlay ${VERSION}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey /LANG=1045 "ProductName" "LMU Overlay"
VIAddVersionKey /LANG=1045 "FileDescription" "Instalator LMU Overlay"
VIAddVersionKey /LANG=1045 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=1045 "LegalCopyright" "LMU Overlay"
Var Update

!define MUI_ICON "..\src\app.ico"
!define MUI_UNICON "..\src\app.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "Overlay do Le Mans Ultimate: strategia, klasyfikacja, radar, głos inżyniera i rozmowa z AI.$\r$\n$\r$\nJeśli overlay jest teraz włączony, instalator sam go zamknie."
!define MUI_COMPONENTSPAGE_SMALLDESC
!define MUI_FINISHPAGE_RUN "$INSTDIR\LMU-Overlay.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Uruchom LMU Overlay"
!define MUI_FINISHPAGE_TEXT "Pamiętaj: w grze włącz Settings > Gameplay > Enable Plugins i ustaw obraz na Borderless.$\r$\n$\r$\nWszystkie ustawienia są w launcherze, który zaraz się otworzy. Później otworzy go kliknięcie ikony przy zegarze."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Polish"

; Grzecznie prosi dzialajacy overlay o zamkniecie i czeka, az plik bedzie wolny.
!macro CloseApp un
Function ${un}CloseApp
  StrCpy $1 0
  ${Do}
    FindWindow $0 "LMUOverlayMain"
    ${If} $0 <> 0
      SendMessage $0 16 0 0 /TIMEOUT=3000
    ${EndIf}
    ${IfNot} ${FileExists} "$INSTDIR\LMU-Overlay.exe"
      Return
    ${EndIf}
    ClearErrors
    FileOpen $2 "$INSTDIR\LMU-Overlay.exe" a
    ${IfNot} ${Errors}
      FileClose $2
      Return
    ${EndIf}
    Sleep 500
    IntOp $1 $1 + 1
  ${LoopUntil} $1 > 30
FunctionEnd
!macroend
!insertmacro CloseApp ""
!insertmacro CloseApp "un."

Section "LMU Overlay" SecMain
  SectionIn RO
  Call CloseApp
  SetOutPath "$INSTDIR"
  File "..\build\LMU-Overlay.exe"
  File "..\README.md"
  File "..\LICENSE-pyLMUSharedMemory.txt"
  SetOutPath "$INSTDIR\ai"
  File "..\build\glos.exe"
  File "${SHERPA}\lib\onnxruntime.dll"
  File "${SHERPA}\lib\sherpa-onnx-c-api.dll"
  File "ai\pobierz.bat"
  File "ai\LICENCJE.txt"
  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\Odinstaluj.exe"
  ; Skrot z wersji sprzed launchera otwieralby okno przy kazdym starcie Windows.
  ${If} ${FileExists} "$SMSTARTUP\LMU Overlay.lnk"
    CreateShortcut "$SMSTARTUP\LMU Overlay.lnk" "$INSTDIR\LMU-Overlay.exe" "/tray"
  ${EndIf}
  CreateShortcut "$SMPROGRAMS\LMU Overlay.lnk" "$INSTDIR\LMU-Overlay.exe"
  WriteRegStr HKCU "${KEY}" "DisplayName" "LMU Overlay"
  WriteRegStr HKCU "${KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${KEY}" "DisplayIcon" "$INSTDIR\LMU-Overlay.exe"
  WriteRegStr HKCU "${KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${KEY}" "UninstallString" '"$INSTDIR\Odinstaluj.exe"'
  WriteRegDWORD HKCU "${KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${KEY}" "NoRepair" 1
SectionEnd
Section "Skrót na pulpicie" SecDesk
  ${If} $Update == ""
    CreateShortcut "$DESKTOP\LMU Overlay.lnk" "$INSTDIR\LMU-Overlay.exe"
  ${EndIf}
SectionEnd
Section /o "Uruchamiaj z Windows" SecAuto
  ${If} $Update == ""
    CreateShortcut "$SMSTARTUP\LMU Overlay.lnk" "$INSTDIR\LMU-Overlay.exe" "/tray"
  ${EndIf}
SectionEnd
Section "Głos żywego AI (pobierze 130 MB)" SecVoice
  ${If} $Update == ""
  ${AndIfNot} ${FileExists} "$INSTDIR\ai\glos\voice.bin"
    DetailPrint "Pobieram głos AI..."
    ExecWait '"$INSTDIR\ai\pobierz.bat" glos auto'
  ${EndIf}
SectionEnd
Section "Rozmowa: rozumienie mowy (pobierze 470 MB)" SecEars
  ${If} $Update == ""
  ${AndIfNot} ${FileExists} "$INSTDIR\ai\sluch\tokens.txt"
    DetailPrint "Pobieram rozumienie mowy..."
    ExecWait '"$INSTDIR\ai\pobierz.bat" sluch auto'
  ${EndIf}
SectionEnd
Section "-koniec"
  ${If} $Update != ""
    Exec '"$INSTDIR\LMU-Overlay.exe"'
  ${EndIf}
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecMain} "Overlay, głos inżyniera i nagrane żarty. Działa bez internetu."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecDesk} "Ikona na pulpicie."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecAuto} "Overlay startuje razem z komputerem i czeka na grę."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecVoice} "Potrzebny, żeby AI (Claude lub Groq) mówiło. Można pobrać później z menu overlaya."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecEars} "Potrzebne do rozmowy z inżynierem przez mikrofon. Można pobrać później z menu overlaya."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Function .onInit
  ${GetParameters} $0
  ClearErrors
  ${GetOptions} $0 "/UPDATE" $1
  ${IfNot} ${Errors}
    StrCpy $Update "1"
  ${EndIf}
FunctionEnd

Section "Uninstall"
  Call un.CloseApp
  Delete "$SMPROGRAMS\LMU Overlay.lnk"
  Delete "$DESKTOP\LMU Overlay.lnk"
  Delete "$SMSTARTUP\LMU Overlay.lnk"
  MessageBox MB_YESNO|MB_ICONQUESTION "Usunąć też ustawienia, mapy torów i zapisane klucze?" /SD IDNO IDNO keep
    Delete "$INSTDIR\LMU-Overlay.ini"
    Delete "$INSTDIR\ai.key"
    Delete "$INSTDIR\groq.key"
    Delete "$INSTDIR\voice.log"
    Delete "$INSTDIR\maps\*.map"
    Delete "$INSTDIR\profile\*.ini"
    RMDir "$INSTDIR\profile"
    RMDir "$INSTDIR\maps"
  keep:
  ; Tylko nasze pliki i podfoldery, nigdy caly folder wybrany przez uzytkownika.
  Delete "$INSTDIR\ai\glos\*.onnx"
  Delete "$INSTDIR\ai\glos\*.bin"
  Delete "$INSTDIR\ai\glos\tts.json"
  Delete "$INSTDIR\ai\glos\LICENSE"
  Delete "$INSTDIR\ai\glos\README.md"
  RMDir "$INSTDIR\ai\glos"
  Delete "$INSTDIR\ai\sluch\*.onnx"
  Delete "$INSTDIR\ai\sluch\encoder.int8.weights"
  Delete "$INSTDIR\ai\sluch\tokens.txt"
  Delete "$INSTDIR\ai\sluch\bpe.vocab"
  Delete "$INSTDIR\ai\sluch\ort.config"
  Delete "$INSTDIR\ai\sluch\README.md"
  RMDir "$INSTDIR\ai\sluch"
  Delete "$INSTDIR\ai\out\*.wav"
  RMDir "$INSTDIR\ai\out"
  Delete "$INSTDIR\ai\claude\zasady.txt"
  RMDir "$INSTDIR\ai\claude"
  Delete "$INSTDIR\ai\glos.exe"
  Delete "$INSTDIR\ai\onnxruntime.dll"
  Delete "$INSTDIR\ai\sherpa-onnx-c-api.dll"
  Delete "$INSTDIR\ai\pobierz.bat"
  Delete "$INSTDIR\ai\pobierz-sluch.bat"
  Delete "$INSTDIR\ai\LICENCJE.txt"
  RMDir "$INSTDIR\ai"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\LICENSE-pyLMUSharedMemory.txt"
  Delete "$INSTDIR\LMU-Overlay.exe"
  Delete "$INSTDIR\Odinstaluj.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKCU "${KEY}"
SectionEnd
