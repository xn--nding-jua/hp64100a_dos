@echo off
rem Baut hcc.exe mit dem C#-Compiler, der zu Windows gehoert
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize /warn:4 /out:"%~dp0..\hcc.exe" /r:System.dll /r:System.Core.dll "%~dp0*.cs"
