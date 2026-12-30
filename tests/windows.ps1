# Test na prawdziwym Windowsie: instalacja, start, praca z udawana gra, pobranie dodatkow, mowa, odinstalowanie.
$ErrorActionPreference = 'Stop'
$dir = "$env:LOCALAPPDATA\Programs\LMU Overlay"; $exe = "$dir\LMU-Overlay.exe"
$klucz = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\LMU Overlay'
New-Item -ItemType Directory zrzuty -Force | Out-Null
function Uruchom($plik, $co, $sek) {
    $p = Start-Process $plik $co -PassThru
    if (-not $p.WaitForExit($sek * 1000)) { $p.Kill(); throw "$plik $co nie konczy pracy" }
    if ($p.ExitCode -ne 0) { throw "$plik $co zwrocilo kod $($p.ExitCode)" }
}
function Zrzut($nazwa) {
    try {
        Add-Type -AssemblyName System.Windows.Forms, System.Drawing
        $r = [System.Windows.Forms.SystemInformation]::VirtualScreen
        $b = New-Object System.Drawing.Bitmap $r.Width, $r.Height
        $g = [System.Drawing.Graphics]::FromImage($b); $g.CopyFromScreen($r.Location, [System.Drawing.Point]::Empty, $r.Size)
        $b.Save("$pwd\zrzuty\$nazwa.png"); Write-Host "zrzut $nazwa $($r.Width)x$($r.Height)"
    } catch { Write-Host "bez zrzutu: $_" }
}
# Pomniejszony zrzut wprost do dziennika: jedyny sposob, zeby obejrzec prawdziwy Windows bez pobierania zalacznikow.
function DoDziennika($nazwa) {
    try {
        $b = New-Object System.Drawing.Bitmap "$pwd\zrzuty\$nazwa.png"; $m = New-Object System.IO.MemoryStream
        $c = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | Where-Object MimeType -eq 'image/jpeg'
        $e = New-Object System.Drawing.Imaging.EncoderParameters 1; $e.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter ([System.Drawing.Imaging.Encoder]::Quality, [long]70)
        $b.Save($m, $c, $e); $t = [Convert]::ToBase64String($m.ToArray())
        for ($i = 0; $i -lt $t.Length; $i += 4000) { Write-Host "OBRAZ $nazwa $($t.Substring($i, [Math]::Min(4000, $t.Length - $i)))" }
    } catch { Write-Host "bez obrazu: $_" }
}
function Dziala { $p = Get-Process LMU-Overlay -ErrorAction SilentlyContinue; if (-not $p) { throw 'overlay nie dziala' }; $p }

function Zamknij {
    & taskkill /im LMU-Overlay.exe | Out-Host
    for ($i = 0; $i -lt 20 -and (Get-Process LMU-Overlay -ErrorAction SilentlyContinue); $i++) { Start-Sleep -Milliseconds 500 }
    if (Get-Process LMU-Overlay -ErrorAction SilentlyContinue) { throw 'overlay nie zamknal sie grzecznie' }
}

Uruchom .\LMU-Overlay-Setup.exe '/S /UPDATE' 90
if ((Get-ItemProperty $klucz).DisplayVersion -ne $env:WERSJA) { throw 'zla wersja na liscie programow' }
Start-Sleep 6; $null = Dziala; Zrzut 'launcher'
Add-Type -Namespace W -Name U -MemberDefinition '[DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern System.IntPtr FindWindow(string c, string t); [DllImport("user32.dll")] public static extern bool IsWindowVisible(System.IntPtr h); [DllImport("user32.dll")] public static extern bool PostMessage(System.IntPtr h, uint m, System.IntPtr w, System.IntPtr l); [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern System.IntPtr FindWindowEx(System.IntPtr p, System.IntPtr a, string c, string t); [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern System.IntPtr SendMessage(System.IntPtr h, uint m, System.IntPtr w, string l);'
function Launcher { $h = [W.U]::FindWindow('LMUOverlayLauncher', 'LMU Overlay'); $h -ne [IntPtr]::Zero -and [W.U]::IsWindowVisible($h) }
if (-not (Launcher)) { throw 'launcher sie nie otworzyl' }
$glowne = [W.U]::FindWindow('LMUOverlayMain', 'LMU Overlay')
foreach ($i in 0..6) { $null = [W.U]::PostMessage($glowne, 0x111, [IntPtr](700 + $i), [IntPtr]::Zero); Start-Sleep -Milliseconds 700; $null = Dziala; Zrzut "strona$i" }
# Profile: nowy z polska nazwa, zmiana tylko w nim, powrot do pierwszego, zmiana nazwy i usuniecie.
function Polecenie($id) { $null = [W.U]::PostMessage($glowne, 0x111, [IntPtr]$id, [IntPtr]::Zero); Start-Sleep -Milliseconds 1200; $null = Dziala }
function Nazwa($t) { $l = [W.U]::FindWindow('LMUOverlayLauncher', 'LMU Overlay'); $null = [W.U]::SendMessage([W.U]::FindWindowEx($l, [IntPtr]::Zero, 'Edit', [NullString]::Value), 0xC, [IntPtr]::Zero, $t) }
function Paliwo($plik) { $w = 0; foreach ($l in Get-Content $plik) { if ($l -match '^\[') { $w = $l -eq '[race.fuel]' } elseif ($w -and $l -match '^enabled=(\d)') { return $matches[1] } }; throw "brak panelu w $plik" }
$s = [string][char]0x15B; $domyslny = "$dir\profile\Domy${s}lny.ini"; $nocny = "$dir\profile\Nocny wy${s}cig.ini"
Polecenie 345; Nazwa "Nocny wy${s}cig"; Zrzut 'nowy-profil'; DoDziennika 'strona1'; DoDziennika 'strona2'; DoDziennika 'nowy-profil'; Polecenie 349
if (-not (Test-Path $domyslny) -or -not (Test-Path $nocny)) { Get-ChildItem "$dir\profile" | Out-Host; throw 'profil sie nie zapisal' }
Polecenie 106; Polecenie 320
if ((Paliwo $nocny) -ne 0 -or (Paliwo $domyslny) -ne 1 -or (Paliwo "$dir\LMU-Overlay.ini") -ne 1) { throw 'profile sie pomieszaly' }
Polecenie 321; if ((Paliwo "$dir\LMU-Overlay.ini") -ne 0) { throw 'profil sie nie wczytal' }
Polecenie 346; Nazwa 'Sprint'; Polecenie 349; if ((Test-Path $nocny) -or -not (Test-Path "$dir\profile\Sprint.ini")) { throw 'zmiana nazwy nie dziala' }
Polecenie 347; Polecenie 349; if ((Test-Path "$dir\profile\Sprint.ini") -or (Paliwo "$dir\LMU-Overlay.ini") -ne 1) { throw 'usuwanie profilu nie dziala' }
Write-Host 'profile OK'
$null = [W.U]::PostMessage([W.U]::FindWindow('LMUOverlayLauncher', 'LMU Overlay'), 0x112, [IntPtr]0xF060, [IntPtr]::Zero); Start-Sleep 1; $null = Dziala
if (Launcher) { throw 'launcher sie nie zamknal' }
Start-Process $exe; Start-Sleep 2
if (-not (Launcher)) { throw 'drugie uruchomienie nie pokazalo launchera' }
# Czy obie funkcje Windows tak samo mierza napis z odstepami miedzy literami? (tylko do wgladu)
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class Miara {
    [StructLayout(LayoutKind.Sequential)] public struct R { public int l, t, r, b; } [StructLayout(LayoutKind.Sequential)] public struct S { public int x, y; }
    [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr h); [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr d, IntPtr o); [DllImport("gdi32.dll")] static extern int SetTextCharacterExtra(IntPtr d, int n);
    [DllImport("gdi32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateFontW(int h, int w, int e, int o, int g, int i, int u, int s, int c, int a, int b, int q, int p, string f);
    [DllImport("gdi32.dll", CharSet = CharSet.Unicode)] static extern bool GetTextExtentPoint32W(IntPtr d, string s, int n, out S z); [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int DrawTextW(IntPtr d, string s, int n, ref R r, int f);
    public static string Test(string t, int extra) {
        IntPtr d = CreateCompatibleDC(IntPtr.Zero); SelectObject(d, CreateFontW(-16, 0, 0, 0, 600, 0, 0, 0, 1, 4, 0, 4, 0, "Segoe UI")); SetTextCharacterExtra(d, extra);
        S z; GetTextExtentPoint32W(d, t, t.Length, out z); R r = new R(); DrawTextW(d, t, -1, ref r, 0x20 | 0x400 | 0x800); return "miara odstep=" + extra + ": GetTextExtent " + z.x + ", DrawText " + r.r; } }
'@
0..2 | ForEach-Object { Write-Host ([Miara]::Test("ZMIENIAJ SAM Z SESJ" + [char]0x104, $_)) }

# Aktualizacja przy wlaczonym overlayu: instalator ma go zamknac, podmienic i uruchomic ponownie.
$stary = (Dziala).Id
Uruchom .\LMU-Overlay-Setup.exe '/S /UPDATE' 90; Start-Sleep 5
if ((Dziala).Id -eq $stary) { throw 'aktualizacja nie zamknela starego overlaya' }
Zamknij
if (-not (Test-Path "$dir\LMU-Overlay.ini")) { throw 'nie zapisal ustawien' }

# Udawana gra: 40 aut na zywo.
Set-Content "$dir\LMU-Overlay.ini" "[overlay]`r`nlayout=2`r`nhide_when_unfocused=0`r`nauto_update=0`r`n[voice]`r`nlog=1"
Start-Process $exe '/tray'; Start-Sleep 3
if (Launcher) { throw 'launcher otworzyl sie mimo /tray' }
$gra = Start-Process '.\Le Mans Ultimate.exe' '24 1' -PassThru
Start-Sleep 5; $a = (Dziala).TotalProcessorTime.TotalSeconds; Start-Sleep 12; $p = Dziala
Write-Host ("CPU overlaya: {0:n1}% jednego rdzenia, pamiec {1:n0} MB" -f (($p.TotalProcessorTime.TotalSeconds - $a) / 12 * 100), ($p.WorkingSet64 / 1MB))
Zrzut 'jazda'; DoDziennika 'jazda'; $gra.WaitForExit()
$log = Get-Content "$dir\voice.log" -Encoding UTF8; $log | Write-Host
if (-not ($log -match 'Auto po prawej')) { throw 'inzynier milczy' }
Zamknij

# Dodatki: prawdziwe pobranie, potem mowa -> plik -> rozumienie mowy.
Uruchom "$dir\ai\pobierz.bat" 'glos auto' 400
Uruchom "$dir\ai\pobierz.bat" 'sluch auto' 700
@'
import subprocess, sys, wave, array, time, os
d = sys.argv[1]; sys.stdout.reconfigure(encoding="utf-8")
os.makedirs(d + r"\out", exist_ok=True)
p = subprocess.Popen([d + r"\glos.exe"], cwd=d, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
t = time.time(); p.stdin.write("Kto jest za mną i jaką mam przewagę?\n".encode()); p.stdin.flush()
name = p.stdout.readline().decode().strip(); print("glos: %.1f s ->" % (time.time() - t), name); p.stdin.close(); p.wait(20)
w = wave.open(os.path.join(d, name)); x = array.array("h", w.readframes(-1)); print("dlugosc %.1f s" % (len(x) / 22050))
y = array.array("h", [x[min(len(x) - 1, int(i * 22050 / 16000))] for i in range(int(len(x) * 16000 / 22050))])
p = subprocess.Popen([d + r"\glos.exe", "sluch"], cwd=d, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
for k in range(2):
    t = time.time(); p.stdin.write(b"%d\n" % len(y) + y.tobytes()); p.stdin.flush(); s = p.stdout.readline().decode("utf-8").strip(); print("sluch: %.1f s ->" % (time.time() - t), s)
p.stdin.close(); p.wait(20)
sys.exit(0 if "przewag" in s and "za mną" in s else 1)
'@ | Set-Content mowa.py -Encoding UTF8
python mowa.py "$dir\ai"; if ($LASTEXITCODE -ne 0) { throw 'mowa nie dziala' }

Start-Process "$dir\Odinstaluj.exe" '/S'
for ($i = 0; $i -lt 30 -and (Test-Path $klucz); $i++) { Start-Sleep 1 }
if ((Test-Path $exe) -or (Test-Path $klucz) -or (Test-Path "$dir\ai")) { Get-ChildItem $dir -Recurse | Write-Host; throw 'cos zostalo po odinstalowaniu' }
Write-Host 'Wszystko OK'
