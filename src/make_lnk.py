import os
import subprocess

ps_script = r'''
$WshShell = New-Object -comObject WScript.Shell
$desk = "C:\Users\damia\OneDrive\Pulpit"
$lnkPath = Join-Path $desk "Parlament - Democracy 4.lnk"
$Shortcut = $WshShell.CreateShortcut($lnkPath)
$Shortcut.TargetPath = "C:\Users\damia\AppData\Local\Programs\Python\Python313\pythonw.exe"
$Shortcut.Arguments = '"C:\Users\damia\OneDrive\Pulpit\mod\src\companion\launch_parliament_direct.py"'
$Shortcut.WorkingDirectory = "C:\Users\damia\OneDrive\Pulpit\mod"
$Shortcut.Description = "Democracy 4 GSE - Izba Parlamentarna i Glosowania"
$Shortcut.Save()
Write-Host "Created shortcut successfully!"
'''

with open("src/create_shortcut.ps1", "w", encoding="utf-8") as f:
    f.write(ps_script)

res = subprocess.run(["powershell", "-ExecutionPolicy", "Bypass", "-File", "src/create_shortcut.ps1"], capture_output=True, text=True)
print("STDOUT:", res.stdout)
print("STDERR:", res.stderr)
