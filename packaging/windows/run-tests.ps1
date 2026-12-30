# Runs in Windows from the shared folder: the tests of the Windows release with the programs and libraries of the zip,
# then the window itself. Writes PASS or FAIL for each and how long it took into results\summary.txt and 0 or 1 into results\exit-code.txt.
# packaging/test-windows.sh prepares the folder and reads the results.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2

$share = '\\host.lan\Data'
$iso = '\\host.lan\Data2\game.iso'
$tests = Join-Path $share 'windows-tests'
$results = Join-Path $share 'results'
$summary = Join-Path $results 'summary.txt'
$release = (Get-ChildItem -LiteralPath $share -Directory -Filter 'setsmith *' | Select-Object -First 1).FullName
$work = Join-Path $env:TEMP 'setsmith-tests'
$logs = Join-Path $work 'logs'
$database = Join-Path $work 'game.sqlite3'
$script:failed = 0

function Write-Result([string]$name, [string]$problem, [TimeSpan]$took) {
    $line = "PASS $name"
    if ($problem) {
        $line = "FAIL $name ($problem)"
        $script:failed = 1
    }
    [IO.File]::AppendAllText($summary, ("{0}, {1:0} s`n" -f $line, $took.TotalSeconds))
}

Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
public static class Launcher {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct StartupInfo {
        public int Size;
        public string Reserved;
        public string Desktop;
        public string Title;
        public int X, Y, Width, Height, Columns, Rows, Fill, Flags;
        public short Show, Reserved2;
        public IntPtr Reserved3, Input, Output, Error;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct ProcessInfo {
        public IntPtr Process, Thread;
        public int ProcessId, ThreadId;
    }
    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern IntPtr CreateDesktopW(string name, IntPtr device, IntPtr mode, int flags, uint access, IntPtr security);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool CreateProcessW(string program, StringBuilder line, IntPtr process, IntPtr thread, bool inherit, uint flags, IntPtr environment, string folder,
        ref StartupInfo startup, out ProcessInfo started);
    [DllImport("kernel32.dll")]
    static extern bool CloseHandle(IntPtr handle);

    static FileStream Log(string file) {
        return new FileStream(file, FileMode.Create, FileAccess.Write, FileShare.ReadWrite | FileShare.Inheritable);
    }

    // an empty desktop is the one on the screen, any other name is made and stays until this script ends
    public static Process Start(string line, string folder, string output, string errors, string desktop) {
        if (desktop != "" && CreateDesktopW(desktop, IntPtr.Zero, IntPtr.Zero, 0, 0x10000000, IntPtr.Zero) == IntPtr.Zero) {
            throw new Win32Exception();
        }
        using (FileStream first = Log(output), second = Log(errors)) {
            // STARTF_USESTDHANDLES; the console of this script is theirs too, without one Qt sends the lines of a test to the debugger
            StartupInfo startup = new StartupInfo { Flags = 0x100, Output = first.SafeFileHandle.DangerousGetHandle(), Error = second.SafeFileHandle.DangerousGetHandle() };
            startup.Size = Marshal.SizeOf(startup);
            startup.Desktop = desktop == "" ? null : @"WinSta0\" + desktop;
            ProcessInfo started;
            if (!CreateProcessW(null, new StringBuilder(line), IntPtr.Zero, IntPtr.Zero, true, 0, IntPtr.Zero, folder, ref startup, out started)) {
                throw new Win32Exception();
            }
            Process process = Process.GetProcessById(started.ProcessId);
            // without the handle, the exit code is lost when the process ends
            IntPtr kept = process.Handle;
            CloseHandle(started.Thread);
            CloseHandle(started.Process);
            return process;
        }
    }
}
'@

# starts a program with its output in <name>.txt and <name>-errors.txt of the logs, on the disk of Windows:
# in the shared folder every line written costs a trip over the network
function Start-Logged([string]$name, [string]$program, [string[]]$arguments, [string]$desktop = '') {
    $line = (@($program) + @($arguments | Where-Object { $_ }) | ForEach-Object { '"' + $_ + '"' }) -join ' '
    return [Launcher]::Start($line, $work, (Join-Path $logs "$name.txt"), (Join-Path $logs "$name-errors.txt"), $desktop)
}

function Copy-Logs([string]$name) {
    foreach ($log in "$name.txt", "$name-errors.txt") {
        Copy-Item -LiteralPath (Join-Path $logs $log) -Destination $results
    }
}

# a test started with the environment of now, for Complete-Tests
function Start-Test([string]$name, [string]$program, [string[]]$arguments, [string]$desktop = '') {
    return [PSCustomObject]@{ Name = $name; Process = (Start-Logged $name $program $arguments $desktop); Watch = [Diagnostics.Stopwatch]::StartNew() }
}

# the parts of a test program, side by side
function Start-Parts([string]$name, [string]$program, [int]$count, [string[]]$arguments, [switch]$ownDesktops) {
    foreach ($part in 1..$count) {
        # windows on one desktop take the focus from each other
        $desktop = if ($ownDesktops) { "${name}_$part" } else { '' }
        Start-Test "${name}_$part" $program ($arguments + @('--part', "$part/$count")) $desktop
    }
}

# waits for the tests that run side by side; one passes with exit code 0, and only when it was not skipped
function Complete-Tests([object[]]$running) {
    foreach ($test in $running) {
        $process = $test.Process
        $problem = ''
        $left = [Math]::Max(0, 20 * 60 * 1000 - $test.Watch.ElapsedMilliseconds)
        if (-not $process.WaitForExit([int]$left)) {
            $process.Kill()
            $process.WaitForExit()
            $problem = 'still running after 20 minutes'
        } elseif ($process.ExitCode -eq 77) {
            $problem = 'skipped'
        } elseif ($process.ExitCode -ne 0) {
            $problem = 'exit code {0} (0x{0:X8})' -f $process.ExitCode
        } elseif (Select-String -Quiet -CaseSensitive -Pattern 'SKIPPED' -LiteralPath (Join-Path $logs "$($test.Name).txt"), (Join-Path $logs "$($test.Name)-errors.txt")) {
            $problem = 'skipped'
        }
        Copy-Logs $test.Name
        Write-Result $test.Name $problem ($process.ExitTime - $process.StartTime)
    }
}

# the window tests need more room than the screen Windows starts with
function Set-ScreenSize([int]$width, [int]$height) {
    Add-Type -TypeDefinition @'
using System.Runtime.InteropServices;
public static class ScreenSize {
    // DEVMODEW
    [StructLayout(LayoutKind.Explicit, Size = 220)]
    struct Mode {
        [FieldOffset(68)] public ushort Size;
        [FieldOffset(72)] public uint Fields;
        [FieldOffset(172)] public int Width;
        [FieldOffset(176)] public int Height;
    }
    [DllImport("user32.dll")]
    static extern int ChangeDisplaySettingsW(ref Mode mode, uint flags);
    public static int Set(int width, int height) {
        // DM_PELSWIDTH and DM_PELSHEIGHT
        Mode mode = new Mode { Size = 220, Fields = 0x180000, Width = width, Height = height };
        return ChangeDisplaySettingsW(ref mode, 0);
    }
}
'@
    $code = [ScreenSize]::Set($width, $height)
    if ($code -ne 0) {
        throw "the screen does not take ${width}x${height} (code $code)"
    }
}

function Save-Screen([string]$file) {
    Add-Type -AssemblyName System.Windows.Forms, System.Drawing
    $bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $picture = New-Object System.Drawing.Bitmap $bounds.Width, $bounds.Height
    $graphics = [System.Drawing.Graphics]::FromImage($picture)
    $graphics.CopyFromScreen($bounds.Location, [System.Drawing.Point]::Empty, $bounds.Size)
    $picture.Save($file, [System.Drawing.Imaging.ImageFormat]::Png)
    $graphics.Dispose()
    $picture.Dispose()
}

# every library and plugin of the zip loads with the libraries beside setsmith.exe, also those the window needs later
function Test-Libraries {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Library {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern bool SetDllDirectoryW(string folder);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern IntPtr LoadLibraryW(string file);
    public static int Load(string file) {
        return LoadLibraryW(file) == IntPtr.Zero ? Marshal.GetLastWin32Error() : 0;
    }
}
'@
    $null = [Library]::SetDllDirectoryW($release)
    $files = @(Get-ChildItem -LiteralPath $release -Recurse -Filter '*.dll')
    foreach ($file in $files) {
        $code = [Library]::Load($file.FullName)
        if ($code -ne 0) {
            return "$($file.Name) does not load, error $code"
        }
    }
    if ($files.Count -eq 0) {
        return 'no libraries'
    }
    return ''
}

# the window as a player starts it: setsmith.exe of the zip, with nothing in the environment that helps it
function Test-Window {
    $env:QT_DEBUG_PLUGINS = '1'
    $env:QT_FORCE_STDERR_LOGGING = '1'
    $process = Start-Logged 'window' (Join-Path $release 'setsmith.exe') @()
    $title = ''
    for ($i = 0; $i -lt 120 -and $title -ne 'MH Setsmith' -and -not $process.HasExited; $i++) {
        Start-Sleep -Milliseconds 500
        $process.Refresh()
        if (-not $process.HasExited) {
            $title = $process.MainWindowTitle
        }
    }
    if ($process.HasExited) {
        return 'ended by itself with exit code 0x{0:X8}' -f $process.ExitCode
    }
    if ($title -ne 'MH Setsmith') {
        Save-Screen (Join-Path $results 'window.png')
        $process.Kill()
        return "no window 'MH Setsmith' in a minute"
    }
    $null = (New-Object -ComObject WScript.Shell).AppActivate($process.Id)
    Start-Sleep -Seconds 3
    Save-Screen (Join-Path $results 'window.png')
    $null = $process.CloseMainWindow()
    if (-not $process.WaitForExit(30000)) {
        $process.Kill()
        return 'does not close'
    }
    if (-not (Test-Path -LiteralPath (Join-Path $release 'data') -PathType Container)) {
        return 'no data folder beside setsmith.exe'
    }
    $log = Join-Path $logs 'window-errors.txt'
    if (Select-String -Quiet -Pattern 'loadPlugin failed', 'Cannot load library', 'could not be loaded' -LiteralPath $log) {
        return 'a Qt plugin does not load, see window-errors.txt'
    }
    if (-not (Select-String -Quiet -Pattern 'qwindows\.dll' -LiteralPath $log)) {
        return 'no log of the Qt plugins'
    }
    return ''
}

try {
    # of a run that Windows ended before its time
    Get-ChildItem -LiteralPath $results | Remove-Item -Force
    if (Test-Path -LiteralPath $work) {
        Remove-Item -LiteralPath $work -Recurse -Force
    }
    $null = New-Item -ItemType Directory -Path $work, $logs
    $path = $env:PATH
    Set-ScreenSize 1920 1080
    # Windows starts with the clock hours off and corrects it minutes later. The steady_clock of MinGW follows it, so the time limits of the tests that run then are hours away.
    $now = Join-Path $results 'clock.txt'
    [IO.File]::WriteAllText($now, '')
    $null = Set-Date (Get-Item -LiteralPath $now).LastWriteTime
    Remove-Item -LiteralPath $now

    # the test programs take the libraries and plugins of the zip, only Qt6Test.dll is theirs, and show their windows
    $env:PATH = "$release;$tests;$path"
    $env:QT_PLUGIN_PATH = $release
    $env:SETSMITH_ISO = $iso
    $cmake = Join-Path $tests 'cmake\bin\cmake.exe'
    # the command line programs also with a path that the code page of Windows does not hold
    $other = Join-Path $work 'čšž\game.sqlite3'
    $null = New-Item -ItemType Directory -Path (Split-Path $other)
    # the only whole import, it takes minutes
    Complete-Tests @(Start-Test 'game_data' $cmake @("-DPROGRAM=$release\setsmith-import.exe", "-DOUT=$other", '-P', "$tests\import_game_data.cmake"))
    Copy-Item -LiteralPath $other -Destination $database
    # to compare it with the one from Linux
    Copy-Item -LiteralPath $other -Destination $results
    # the databases are there; first the tests with a time limit, then those that take every core
    $env:SETSMITH_DB = $other
    $running = @(Start-Test 'search_other_letters' $cmake @("-DPROGRAM=$release\setsmith-search.exe", '-P', "$tests\both_signs.cmake"))
    $env:SETSMITH_DB = $database
    $running += Start-Parts 'setsmith_gui_game_tests' (Join-Path $tests 'setsmith_gui_game_tests.exe') 16 @() -ownDesktops
    $running += Start-Test 'setsmith_gui_tests' (Join-Path $tests 'setsmith_gui_tests.exe') @()
    Complete-Tests $running
    $running = @(Start-Parts 'mhfu_app_game_tests' (Join-Path $tests 'mhfu_app_tests.exe') 4 @('--game'))
    $running += Start-Parts 'mhfu_damage_game_tests' (Join-Path $tests 'mhfu_damage_tests.exe') 8 @('--game')
    $running += Start-Test 'mhfu_tests' (Join-Path $tests 'mhfu_tests.exe') @()
    $running += Start-Test 'mhfu_known_sets' (Join-Path $tests 'mhfu_known_sets.exe') @()
    $running += Start-Test 'mhfu_app_tests' (Join-Path $tests 'mhfu_app_tests.exe') @()
    $running += Start-Test 'mhfu_damage_tests' (Join-Path $tests 'mhfu_damage_tests.exe') @()
    $running += Start-Test 'mhfu_fight_data' (Join-Path $tests 'mhfu_fight_data.exe') @()
    $running += Start-Test 'setsmith_search_both_signs' $cmake @("-DPROGRAM=$release\setsmith-search.exe", '-P', "$tests\both_signs.cmake")
    Complete-Tests $running

    $env:PATH = $path
    Remove-Item Env:QT_PLUGIN_PATH, Env:SETSMITH_ISO, Env:SETSMITH_DB
    foreach ($check in 'libraries', 'window') {
        $watch = [Diagnostics.Stopwatch]::StartNew()
        $problem = if ($check -eq 'libraries') { Test-Libraries } else { Test-Window }
        Write-Result $check $problem $watch.Elapsed
    }
    Copy-Logs 'window'
} catch {
    Write-Result 'run-tests.ps1' "$_ $($_.InvocationInfo.PositionMessage)" ([TimeSpan]::Zero)
    # what the tests wrote until then
    if (Test-Path -LiteralPath $logs) {
        Copy-Item -Path (Join-Path $logs '*') -Destination $results -ErrorAction SilentlyContinue
    }
}
[IO.File]::WriteAllText((Join-Path $results 'exit-code.txt'), "$script:failed`n")
