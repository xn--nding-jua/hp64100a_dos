@echo off
rem Baut HPITool.exe (Fenster) und hpi.exe (Kommandozeile) mit dem C#-Compiler, der zu Windows gehoert
setlocal
set C="%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize /warn:4 /codepage:65001 /r:System.dll /r:System.Core.dll
%C% /target:exe /out:"%~dp0hpi.exe" "%~dp0src\image.cs" "%~dp0src\fs.cs" "%~dp0src\cli.cs" || exit /b 1
%C% /target:winexe /out:"%~dp0HPITool.exe" /r:System.Drawing.dll /r:System.Windows.Forms.dll "%~dp0src\image.cs" "%~dp0src\fs.cs" "%~dp0src\gui.cs" || exit /b 1
