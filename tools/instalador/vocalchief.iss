; Instalador de VocalChief para Windows (Inno Setup 7). Lo construye empaquetar.ps1.
; Prueba sin permisos ni tocar el sistema:  "Instalar VocalChief.exe" /CURRENTUSER /PRUEBA=C:\carpeta /DIR=C:\carpeta\app /VERYSILENT
#ifndef Version
  #error Falta /DVersion
#endif
#define MasterLink SourcePath + "master_link"

[Setup]
AppId={{B71D5E02-94C8-4A3F-A6D1-0F8E52C7319B}
AppName=VocalChief
AppVersion={#Version}
AppVerName=VocalChief {#Version}
AppPublisher=Blackpanda
AppCopyright=Blackpanda · uso privado y no comercial
VersionInfoVersion={#Version}
VersionInfoCompany=Blackpanda
VersionInfoDescription=Instalador de VocalChief {#Version}
VersionInfoProductName=VocalChief
DefaultDirName={autopf}\Blackpanda\VocalChief
DefaultGroupName=Blackpanda\VocalChief
DisableProgramGroupPage=yes
DisableDirPage=yes
UsePreviousAppDir=no
InfoBeforeFile={#Origen}\licencia.txt
OutputDir={#Salida}
OutputBaseFilename=Instalar VocalChief {#Version}
SetupIconFile=vocalchief.ico
UninstallDisplayIcon={app}\vocalchief.ico
UninstallDisplayName=VocalChief {#Version}
WizardStyle=modern dynamic
WizardImageFile=lateral_100.bmp,lateral_125.bmp,lateral_150.bmp,lateral_175.bmp,lateral_200.bmp
WizardSmallImageFile=mini_100.bmp,mini_125.bmp,mini_150.bmp,mini_175.bmp,mini_200.bmp
WizardImageStretch=no
Compression=lzma2/ultra64
SolidCompression=yes
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
ShowLanguageDialog=auto
CloseApplications=no
UsedUserAreasWarning=no

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
es.CompVst3=Plugin VST3 (Ableton Live, Cubase, Studio One, FL Studio...)
en.CompVst3=VST3 plugin (Ableton Live, Cubase, Studio One, FL Studio...)
es.CompClap=Plugin CLAP (Bitwig, REAPER, FL Studio...)
en.CompClap=CLAP plugin (Bitwig, REAPER, FL Studio...)
es.CompApp=VocalChief sin DAW (programa independiente)
en.CompApp=VocalChief without a DAW (standalone program)
es.CompManual=Guía (PDF)
en.CompManual=Guide (PDF, in Spanish)
es.TypeFull=Instalación completa
en.TypeFull=Full installation
es.TypeCustom=Personalizada
en.TypeCustom=Custom
es.CloseLive=Cierra Ableton Live antes de continuar.%n%nCuando lo hayas cerrado, pulsa Reintentar.
en.CloseLive=Please close Ableton Live before continuing.%n%nPress Retry once it is closed.
es.NeedAdmin=Hace falta permiso de administrador para instalar los plugins.
en.NeedAdmin=Administrator permission is needed to install the plugins.
es.BackupFailed=No se ha podido guardar una copia de la versión instalada. Cierra tu DAW y vuelve a intentarlo.
en.BackupFailed=The installed version could not be backed up. Close your DAW and try again.
es.Done=VocalChief {#Version} está instalado.%n%nAbre tu DAW y búscalo entre los efectos de audio, en Blackpanda. Si no aparece, vuelve a escanear los plugins.%n%nEl botón ? de su ventana abre una visita guiada.
en.Done=VocalChief {#Version} is installed.%n%nOpen your DAW and look for it among the audio effects, under Blackpanda. If it does not show up, rescan your plugins.%n%nThe ? button in its window opens a guided tour (in Spanish).
es.OpenQuick=Abrir la guía
en.OpenQuick=Open the guide

[Types]
Name: "full"; Description: "{cm:TypeFull}"
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
Name: "vst3"; Description: "{cm:CompVst3}"; Types: full custom
Name: "clap"; Description: "{cm:CompClap}"; Types: full
Name: "app"; Description: "{cm:CompApp}"; Types: full
Name: "manual"; Description: "{cm:CompManual}"; Types: full

[InstallDelete]
; la versión anterior, ya copiada en copia_anterior; también una copia suelta en la raíz de VST3
Type: filesandordirs; Name: "{code:Comun}\VST3\Blackpanda\VocalChief.vst3"; Components: vst3
Type: filesandordirs; Name: "{code:Comun}\VST3\VocalChief.vst3"; Components: vst3
Type: files; Name: "{code:Comun}\CLAP\Blackpanda\VocalChief.clap"; Components: clap

[Files]
Source: "{#Origen}\VST3\VocalChief.vst3\*"; DestDir: "{code:Comun}\VST3\Blackpanda\VocalChief.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Origen}\CLAP\VocalChief.clap"; DestDir: "{code:Comun}\CLAP\Blackpanda"; Components: clap; Flags: ignoreversion
Source: "{#Origen}\App\VocalChief.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Origen}\Manual\*.pdf"; DestDir: "{app}\Manual"; Components: manual; Flags: ignoreversion
Source: "{#Origen}\licencia.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "vocalchief.ico"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\VocalChief"; Filename: "{app}\VocalChief.exe"; Components: app; Check: not EnPrueba
Name: "{group}\VocalChief · Guía"; Filename: "{app}\Manual\VocalChief-Guia.pdf"; Components: manual; Check: not EnPrueba
Name: "{group}\{cm:UninstallProgram,VocalChief}"; Filename: "{uninstallexe}"; IconFilename: "{app}\vocalchief.ico"; Check: not EnPrueba

[Run]
Filename: "{app}\Manual\VocalChief-Guia.pdf"; Description: "{cm:OpenQuick}"; Components: manual; Flags: postinstall shellexec nowait skipifsilent unchecked

[UninstallDelete]
Type: dirifempty; Name: "{code:Comun}\VST3\Blackpanda"
Type: dirifempty; Name: "{code:Comun}\CLAP\Blackpanda"

[Code]
function EnPrueba(): Boolean;
begin
  Result := ExpandConstant('{param:PRUEBA|}') <> '';
end;

function Comun(Param: String): String;
begin
  Result := ExpandConstant('{param:PRUEBA|}');
  if Result = '' then Result := ExpandConstant('{commoncf64}');
end;

function LiveRunning(): Boolean;
var Code: Integer;
begin
  Result := Exec(ExpandConstant('{cmd}'), '/c tasklist /FI "IMAGENAME eq Ableton*" /NH | find /I "Ableton" >nul', '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code = 0);
end;

function WaitForLive(): Boolean;
begin
  Result := True;
  while LiveRunning() do
    if SuppressibleMsgBox(CustomMessage('CloseLive'), mbError, MB_RETRYCANCEL, IDCANCEL) = IDCANCEL then
    begin
      Result := False;
      Exit;
    end;
end;

function InitializeSetup(): Boolean;
begin
  if EnPrueba() then begin Result := True; Exit; end;
  if not IsAdmin() then
  begin
    SuppressibleMsgBox(CustomMessage('NeedAdmin'), mbError, MB_OK, IDOK);
    Result := False;
    Exit;
  end;
  Result := WaitForLive();
end;

function InitializeUninstall(): Boolean;
begin
  Result := (not IsAdmin()) or WaitForLive();
end;

function CopyBundle(Source, Dest: String): Boolean;
var Code: Integer;
begin
  { robocopy: de 0 a 7 es correcto }
  Result := Exec(ExpandConstant('{sys}\robocopy.exe'), '"' + Source + '" "' + Dest + '" /E /NFL /NDL /NJH /NJS /NP /R:2 /W:1', '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code < 8);
end;

{ Antes de quitar nada: una copia de lo instalado. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
var Folder, Installed, Old, Clap: String; Ok: Boolean;
begin
  Result := '';
  Ok := True;
  Folder := ExpandConstant('{localappdata}\Blackpanda\VocalChief\copia_anterior');
  if EnPrueba() then Folder := Comun('') + '\copia_anterior';
  Installed := Comun('') + '\VST3\Blackpanda\VocalChief.vst3';
  Old := Comun('') + '\VST3\VocalChief.vst3';
  Clap := Comun('') + '\CLAP\Blackpanda\VocalChief.clap';
  if not (DirExists(Installed) or DirExists(Old) or FileExists(Clap)) then Exit;
  DelTree(Folder, True, True, True);
  ForceDirectories(Folder);
  if DirExists(Installed) then Ok := CopyBundle(Installed, Folder + '\VocalChief.vst3')
  else if DirExists(Old) then Ok := CopyBundle(Old, Folder + '\VocalChief.vst3');
  if FileExists(Clap) then
    Ok := FileCopy(Clap, Folder + '\VocalChief.clap', False) and Ok;
  if not Ok then Result := CustomMessage('BackupFailed');
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID <> wpFinished then Exit;
  WizardForm.FinishedLabel.Caption := CustomMessage('Done');
  if WizardIsComponentSelected('masterlink') then WizardForm.FinishedLabel.Caption := WizardForm.FinishedLabel.Caption + CustomMessage('DoneMasterLink');
end;

#include "master_link\masterlink.iss"
