#ifndef PayloadDir
  #define PayloadDir "..\payload"
#endif
#ifndef DistDir
  #define DistDir "..\dist"
#endif
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif

[Setup]
AppId=RollyDorian.HashTableCourse
AppName=HashTableCourse
AppVersion={#AppVersion}
AppPublisher=Мухаджинов Ролан Ренатович
DefaultDirName={localappdata}\Programs\HashTableCourse
DefaultGroupName=HashTableCourse
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
DisableWelcomePage=no
DisableDirPage=no
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\HashTableCourse.exe
OutputDir={#DistDir}
OutputBaseFilename=Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "Создать ярлык на рабочем столе"; Flags: unchecked

[Files]
Source: "{#PayloadDir}\HashTableCourse.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PayloadDir}\data\*"; DestDir: "{app}\data"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#PayloadDir}\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\HashTableCourse"; Filename: "{app}\HashTableCourse.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\HashTableCourse"; Filename: "{app}\HashTableCourse.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\HashTableCourse.exe"; Description: "Запустить HashTableCourse"; Flags: nowait postinstall skipifsilent
