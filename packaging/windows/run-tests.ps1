# Runs in Windows from the shared folder: the tests of the Windows release with the programs and libraries of the zip,
# then the window itself. Writes PASS or FAIL for each into results\summary.txt and 0 or 1 into results\exit-code.txt.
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
$database = Join-Path $work 'game.sqlite3'
$script:failed = 0

function Write-Result([string]$name, [string]$problem) {
    $line = "PASS $name"
    if ($problem) {
        $line = "FAIL $name ($problem)"
        $script:failed = 1
    }
    [IO.File]::AppendAllText($summary, "$line`n")
}

# starts a program with its output in results\<name>.txt and results\<name>-errors.txt
function Start-Logged([string]$name, [string]$program, [string[]]$arguments) {
    $options = @{
        FilePath = $program
        WorkingDirectory = $work
        RedirectStandardOutput = Join-Path $results "$name.txt"
        RedirectStandardError = Join-Path $results "$name-errors.txt"
        PassThru = $true
    }
    if ($arguments) {
        $options.ArgumentList = $arguments | ForEach-Object { '"' + $_ + '"' }
    }
    $process = Start-Process @options
    # without the handle, the exit code is lost when the process ends
    $null = $process.Handle
    return $process
}

# a test passes with exit code 0, and only when it was not skipped
function Invoke-Test([string]$name, [string]$program, [string[]]$arguments) {
    $process = Start-Logged $name $program $arguments
    $problem = ''
    if (-not $process.WaitForExit(20 * 60 * 1000)) {
        $process.Kill()
        $problem = 'still running after 20 minutes'
    } elseif ($process.ExitCode -eq 77) {
        $problem = 'skipped'
    } elseif ($process.ExitCode -ne 0) {
        $problem = 'exit code {0} (0x{0:X8})' -f $process.ExitCode
    } elseif (Select-String -Quiet -CaseSensitive -Pattern 'SKIPPED' -LiteralPath (Join-Path $results "$name.txt"), (Join-Path $results "$name-errors.txt")) {
        $problem = 'skipped'
    }
    Write-Result $name $problem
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
    $log = Join-Path $results 'window-errors.txt'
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
    $null = New-Item -ItemType Directory -Path $work
    $path = $env:PATH
    Set-ScreenSize 1920 1080

    # the test programs take the libraries and plugins of the zip, only Qt6Test.dll is theirs, and show their windows
    $env:PATH = "$release;$tests;$path"
    $env:QT_PLUGIN_PATH = $release
    $env:SETSMITH_ISO = $iso
    $cmake = Join-Path $tests 'cmake\bin\cmake.exe'
    Invoke-Test 'mhfu_tests' (Join-Path $tests 'mhfu_tests.exe') @()
    Invoke-Test 'mhfu_app_tests' (Join-Path $tests 'mhfu_app_tests.exe') @()
    Invoke-Test 'setsmith_gui_tests' (Join-Path $tests 'setsmith_gui_tests.exe') @()
    Invoke-Test 'game_data' $cmake @("-DPROGRAM=$release\setsmith-import.exe", "-DOUT=$database", '-P', "$tests\import_game_data.cmake")
    # the command line programs with a path that the code page of Windows does not hold
    $env:SETSMITH_DB = Join-Path $work 'čšž\game.sqlite3'
    $null = New-Item -ItemType Directory -Path (Split-Path $env:SETSMITH_DB)
    Invoke-Test 'import_other_letters' $cmake @("-DPROGRAM=$release\setsmith-import.exe", "-DOUT=$env:SETSMITH_DB", '-P', "$tests\import_game_data.cmake")
    Invoke-Test 'search_other_letters' $cmake @("-DPROGRAM=$release\setsmith-search.exe", '-P', "$tests\both_signs.cmake")
    $env:SETSMITH_DB = $database
    Invoke-Test 'mhfu_known_sets' (Join-Path $tests 'mhfu_known_sets.exe') @()
    Invoke-Test 'setsmith_search_both_signs' $cmake @("-DPROGRAM=$release\setsmith-search.exe", '-P', "$tests\both_signs.cmake")
    Invoke-Test 'mhfu_app_game_tests' (Join-Path $tests 'mhfu_app_tests.exe') @('--game')
    Invoke-Test 'setsmith_gui_game_tests' (Join-Path $tests 'setsmith_gui_game_tests.exe') @()

    $env:PATH = $path
    Remove-Item Env:QT_PLUGIN_PATH, Env:SETSMITH_ISO, Env:SETSMITH_DB
    Write-Result 'libraries' (Test-Libraries)
    Write-Result 'window' (Test-Window)
} catch {
    Write-Result 'run-tests.ps1' "$_ $($_.InvocationInfo.PositionMessage)"
}
[IO.File]::WriteAllText((Join-Path $results 'exit-code.txt'), "$script:failed`n")
