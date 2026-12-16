[Setup]
AppName=Simulador de memoria y Round Robin
AppVersion=1.0
DefaultDirName={autopf}\SimuladorSO
DefaultGroupName=Simulador SO
OutputBaseFilename=Instalador_Simulador_SO
Compression=lzma
SolidCompression=yes

[Files]
Source: "simulador.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "gui\*"; DestDir: "{app}\gui"; Excludes: "*.c,*.h"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{group}\Simulador (grafico)"; Filename: "{app}\gui\simulador_gui.exe"; WorkingDir: "{app}\gui"
Name: "{group}\Simulador (consola)"; Filename: "{app}\simulador.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\Simulador SO"; Filename: "{app}\gui\simulador_gui.exe"; WorkingDir: "{app}\gui"