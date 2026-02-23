; Audio Censor OBS Plugin - NSIS Installer
; Copyright (C) 2025 Audio Censor Plugin Contributors
; SPDX-License-Identifier: GPL-2.0-or-later

!include "MUI2.nsh"

!define PRODUCT_NAME "Audio Censor for OBS"
!define PRODUCT_VERSION "1.0.0"
!define OBS_PLUGINS_DIR "$APPDATA\obs-studio\plugins\audio-censor"

Name "${PRODUCT_NAME}"
OutFile "AudioCensorSetup.exe"
InstallDir "$APPDATA\obs-studio\plugins\audio-censor"
RequestExecutionLevel user
SetCompressor /SOLID lzma

!define MUI_ABORTWARNING
!define MUI_ICON ""
!define MUI_UNICON ""

!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Russian"

Section "MainSection" SEC01
  SetOutPath "${OBS_PLUGINS_DIR}\bin\64bit"
  File "..\..\build\audio-censor-plugin.dll"
  SetOutPath "${OBS_PLUGINS_DIR}\data"
  File "..\..\data\beep_default.wav"
  File "..\..\data\banlist_twitch.txt"
  SetOutPath "${OBS_PLUGINS_DIR}"
  File "..\..\README.md"
  File "..\..\LICENSE"
SectionEnd

Section "Uninstall"
  Delete "${OBS_PLUGINS_DIR}\bin\64bit\audio-censor-plugin.dll"
  Delete "${OBS_PLUGINS_DIR}\data\beep_default.wav"
  Delete "${OBS_PLUGINS_DIR}\data\banlist_twitch.txt"
  Delete "${OBS_PLUGINS_DIR}\README.md"
  Delete "${OBS_PLUGINS_DIR}\LICENSE"
  RMDir "${OBS_PLUGINS_DIR}\bin\64bit"
  RMDir "${OBS_PLUGINS_DIR}\bin"
  RMDir "${OBS_PLUGINS_DIR}\data"
  RMDir "${OBS_PLUGINS_DIR}"
SectionEnd
