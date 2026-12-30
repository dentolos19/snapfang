# Uses the built app on Windows the way a person does, with real keys and a real mouse.
# It takes over the pointer, the keyboard, and the screen, so it only runs on a build machine.
$ErrorActionPreference = 'Stop'
if (-not $env:CI) { throw 'This test takes over the screen, so it only runs on a build machine.' }

Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type -Namespace Test -Name Native -MemberDefinition @'
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowW(string type, string title);
[DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr window);
[DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr window, uint message, IntPtr w, IntPtr l);
[DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
[DllImport("user32.dll")] public static extern void mouse_event(uint flags, int x, int y, uint data, UIntPtr extra);
[DllImport("user32.dll")] public static extern void keybd_event(byte key, byte scan, uint flags, UIntPtr extra);
[DllImport("user32.dll")] public static extern int GetSystemMetrics(int index);
[DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr value);
[StructLayout(LayoutKind.Sequential)] public struct Rect { public int Left, Top, Right, Bottom; }
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr window, out Rect area);
'@
[void][Test.Native]::SetProcessDpiAwarenessContext([IntPtr]::new(-4))

$root = Split-Path -Parent $PSScriptRoot
$app = Join-Path $root 'snapfang.exe'
$out = Join-Path $root '.tmp/windows'
$pictures = Join-Path $out 'Pictures/Snapfang'
Remove-Item $out -Recurse -Force -ErrorAction Ignore
New-Item $out -ItemType Directory -Force | Out-Null
# Snapfang saves below this folder.
$env:USERPROFILE = $out
$env:APPDATA = Join-Path $out 'AppData'
New-Item "$env:APPDATA/snapfang" -ItemType Directory -Force | Out-Null
Set-Content "$env:APPDATA/snapfang/settings.json" '{"has_system_keys":true}'

# Windows Server comes without Media Foundation, which records and plays the videos.
if (-not (Test-Path "$env:WINDIR/System32/mfh264enc.dll")) { Install-WindowsFeature Server-Media-Foundation | Out-Null }

$CTRL, $SHIFT, $WIN, $RIGHT = 0x11, 0x10, 0x5B, 0x27
$failed = 0

function Check([string]$name, [bool]$isOk, [string]$detail = '') {
    if (-not $isOk) { $script:failed++ }
    Write-Host "$(if ($isOk) { 'PASS' } else { 'FAIL' }) $name $detail"
}

function Wait-Until([scriptblock]$condition, [int]$seconds = 20) {
    $end = (Get-Date).AddSeconds($seconds)
    while ((Get-Date) -lt $end) {
        if (& $condition) { return $true }
        Start-Sleep -Milliseconds 100
    }
    $false
}

function Send-Keys([int[]]$keys) {
    foreach ($key in $keys) { [Test.Native]::keybd_event($key, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 30 }
    [array]::Reverse($keys)
    foreach ($key in $keys) { [Test.Native]::keybd_event($key, 0, 2, [UIntPtr]::Zero); Start-Sleep -Milliseconds 30 }
}

function Move-Pointer([int]$x, [int]$y) { [void][Test.Native]::SetCursorPos($x, $y); Start-Sleep -Milliseconds 100 }

function Set-Button([bool]$isDown) {
    [Test.Native]::mouse_event($(if ($isDown) { 2 } else { 4 }), 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 100
}

# Drags from one corner of $PART to the other, over the picker.
function Select-Part {
    Start-Sleep -Seconds 3
    Save-Screen 'picker'
    Move-Pointer $PART.X $PART.Y
    Set-Button $true
    Move-Pointer ($PART.X + 50) ($PART.Y + 50)
    Move-Pointer $PART.Right $PART.Bottom
    Set-Button $false
}

function Save-Screen([string]$name) {
    $image = [System.Drawing.Bitmap]::new($SCREEN_WIDTH, $SCREEN_HEIGHT)
    $canvas = [System.Drawing.Graphics]::FromImage($image)
    $canvas.CopyFromScreen(0, 0, 0, 0, $image.Size)
    $image.Save("$out/$name.png")
    $canvas.Dispose()
    $image.Dispose()
}

# The pixels of the dock, which has the button to play and the place in the video.
function Get-Dock($window) {
    $image = [System.Drawing.Bitmap]::new(660, 40)
    $canvas = [System.Drawing.Graphics]::FromImage($image)
    $canvas.CopyFromScreen([int](($window.Left + $window.Right) / 2 - 290), $window.Bottom - 66, 0, 0, $image.Size)
    $stream = [System.IO.MemoryStream]::new()
    $image.Save($stream, [System.Drawing.Imaging.ImageFormat]::Bmp)
    $canvas.Dispose()
    $image.Dispose()
    [Convert]::ToBase64String($stream.ToArray())
}

function Get-About([string]$path) {
    $about = (ffprobe -v error -select_streams v -show_entries 'stream=codec_name,width,height,avg_frame_rate:format=duration' -of json $path) | ConvertFrom-Json
    $video = $about.streams[0]
    @{ Codec = $video.codec_name; Width = $video.width; Height = $video.height; Rate = $video.avg_frame_rate; Seconds = [double]$about.format.duration }
}

# FFmpeg takes other colors for granted when a video does not name its own.
function Save-Frame([string]$path, [double]$at, [string]$to) {
    ffmpeg -v error -y -ss $at -i $path -frames:v 1 -vf 'scale=in_color_matrix=bt709' $to
}

function Test-Window([string]$title) {
    $window = [Test.Native]::FindWindowW([NullString]::Value, $title)
    $window -ne [IntPtr]::Zero -and [Test.Native]::IsWindowVisible($window)
}

# Opens the tray menu as a click on the icon does. The icon itself can be anywhere, or hidden behind an arrow.
function Select-TrayItem([string]$name, [bool]$isFirst) {
    Move-Pointer 200 200
    [void][Test.Native]::PostMessageW([Test.Native]::FindWindowW('SnapfangTray', [NullString]::Value), 0x8001, [IntPtr]::Zero, [IntPtr]0x0205)
    Start-Sleep -Seconds 1
    Save-Screen "tray-$name"
    # The type of every menu in Windows.
    $area = [Test.Native+Rect]::new()
    [void][Test.Native]::GetWindowRect([Test.Native]::FindWindowW('#32768', [NullString]::Value), [ref]$area)
    Move-Pointer ($area.Left + 60) $(if ($isFirst) { $area.Top + 14 } else { $area.Bottom - 14 })
    Set-Button $true
    Set-Button $false
}

function Get-Saved([string]$extension) { @(Get-ChildItem $pictures -Filter "*.$extension" -ErrorAction Ignore | Sort-Object LastWriteTime) }

# How many of a few pixels in the area are not the color of the backdrop.
function Get-Strangers([string]$path, [System.Drawing.Rectangle]$area) {
    $image = [System.Drawing.Bitmap]::new($path)
    $count = 0
    for ($y = $area.Top; $y -lt $area.Bottom; $y += 4) {
        for ($x = $area.Left; $x -lt $area.Right; $x += 4) {
            $color = $image.GetPixel($x, $y)
            # Video does not keep colors exactly.
            if ($color.R -lt 235 -or $color.G -gt 20 -or $color.B -lt 235) { $count++ }
        }
    }
    $image.Dispose()
    $count
}

# Clicks the notification after a capture, which is the only thing that shows until then.
function Open-Notification([string]$name) {
    Check "$name shows the notification" (Wait-Until { Test-Window 'Snapfang Notification' })
    Check "$name keeps the window hidden" (-not (Test-Window 'Snapfang'))
    Save-Screen "$name-notification"
    $area = [Test.Native+Rect]::new()
    [void][Test.Native]::GetWindowRect([Test.Native]::FindWindowW([NullString]::Value, 'Snapfang Notification'), [ref]$area)
    Move-Pointer (($area.Left + $area.Right) / 2) (($area.Top + $area.Bottom) / 2)
    Set-Button $true
    Set-Button $false
    Check "A click on the notification of $name opens the window" (Wait-Until { Test-Window 'Snapfang' })
}

function Save-Shot([string]$name, [int]$width, [int]$height) {
    $before = (Get-Saved 'png').Count
    Open-Notification $name
    Check "$name is copied right away" ([System.Windows.Forms.Clipboard]::ContainsData('PNG'))
    Start-Sleep -Seconds 1
    Save-Screen "$name-window"
    [System.Windows.Forms.Clipboard]::Clear()
    Send-Keys $CTRL, 0x43
    Check "$name is copied with Ctrl + C" (Wait-Until { [System.Windows.Forms.Clipboard]::ContainsData('PNG') })
    $copied = [System.Windows.Forms.Clipboard]::GetData('PNG')
    if ($copied) {
        $image = [System.Drawing.Image]::FromStream($copied)
        Check "The copy of $name has every pixel" ($image.Width -eq $width -and $image.Height -eq $height) "$($image.Size)"
        $image.Dispose()
    }
    Send-Keys $CTRL, 0x53
    $isSaved = Wait-Until { (Get-Saved 'png').Count -gt $before }
    Check "$name is saved with Ctrl + S" $isSaved
    if (-not $isSaved) { return }
    $path = (Get-Saved 'png')[-1].FullName
    $image = [System.Drawing.Bitmap]::new($path)
    $size = $image.Size
    $image.Dispose()
    Check "$name has every pixel" ($size.Width -eq $width -and $size.Height -eq $height) "$size"
    Check "$name shows the screen" ((Get-Strangers $path ([System.Drawing.Rectangle]::new(0, 0, 200, 200))) -eq 0)
}

function Test-Video([string]$name, [int]$before, [int]$width, [int]$height, [System.Drawing.Rectangle]$area) {
    $isSaved = Wait-Until { (Get-Saved 'mp4').Count -gt $before -and (Test-Window 'Snapfang Notification') }
    Check "$name is saved" $isSaved
    Open-Notification $name
    Start-Sleep -Seconds 1
    Save-Screen "$name-window"
    if (-not $isSaved) { return }
    # Play is the first button of the dock, which floats in the middle beside the filmstrip.
    $window = [Test.Native+Rect]::new()
    [void][Test.Native]::GetWindowRect([Test.Native]::FindWindowW([NullString]::Value, 'Snapfang'), [ref]$window)
    Move-Pointer (($window.Left + $window.Right) / 2 - 190) ($window.Bottom - 46)
    Set-Button $true
    Set-Button $false
    Start-Sleep -Milliseconds 500
    Save-Screen "$name-playing"
    # The place in the video only moves while it plays.
    $first = Get-Dock $window
    Start-Sleep -Milliseconds 500
    Check "$name plays in the window without FFmpeg" ((Get-Dock $window) -ne $first -and -not (Get-Process ffmpeg -ErrorAction Ignore))
    Check "$name stops at its end" (Wait-Until { $first = Get-Dock $window; Start-Sleep -Milliseconds 500; (Get-Dock $window) -eq $first })
    Save-Screen "$name-played"
    $path = (Get-Saved 'mp4')[-1].FullName
    $about = Get-About $path
    Check "$name is H.264 and has every pixel" ($about.Codec -eq 'h264' -and $about.Width -eq $width -and $about.Height -eq $height -and $about.Seconds -gt 2) ($about | ConvertTo-Json -Compress)
    Save-Frame $path 1.5 "$out/$name-frame.png"
    Check "$name shows the screen and not the controls" ((Get-Strangers "$out/$name-frame.png" $area) -eq 0)

    # Each press moves the start by a tenth of a second.
    foreach ($i in 1..10) { Send-Keys $RIGHT }
    $count = (Get-Saved 'mp4').Count
    # Trim is the last button of the dock.
    Move-Pointer (($window.Left + $window.Right) / 2 + 279) ($window.Bottom - 46)
    Set-Button $true
    Set-Button $false
    $isTrimmed = Wait-Until { (Get-Saved 'mp4').Count -gt $count } 60
    Check "$name is trimmed" $isTrimmed
    Start-Sleep -Seconds 1
    Save-Screen "$name-trimmed"
    if (-not $isTrimmed) { return }
    $cut = Get-About (Get-Saved 'mp4')[-1].FullName
    Check "The trim of $name loses a second and no pixels" ($cut.Codec -eq 'h264' -and $cut.Width -eq $width -and $cut.Height -eq $height -and [Math]::Abs($about.Seconds - 1 - $cut.Seconds) -lt 0.1) ($cut | ConvertTo-Json -Compress)
    Save-Frame (Get-Saved 'mp4')[-1].FullName 0.5 "$out/$name-trimmed-frame.png"
    Check "The trim of $name shows the screen" ((Get-Strangers "$out/$name-trimmed-frame.png" $area) -eq 0)
}

$backdrop = $null
$snapfang = $null
try {
    try { Set-DisplayResolution -Width 1920 -Height 1080 -Force | Out-Null } catch { Write-Host "The display keeps its size: $_" }
    Start-Sleep -Seconds 2
    $SCREEN_WIDTH, $SCREEN_HEIGHT = [Test.Native]::GetSystemMetrics(0), [Test.Native]::GetSystemMetrics(1)
    $PART = [System.Drawing.Rectangle]::new(100, 100, 400, 300)
    Write-Host "The display is $SCREEN_WIDTH x $SCREEN_HEIGHT."

    # The type of the app, which says whether Windows opens a terminal beside it.
    $bytes = [System.IO.File]::ReadAllBytes($app)
    Check 'The app opens without a terminal' ([BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes, 0x3C) + 0x5C) -eq 2)
    Check 'The app explains its commands' ((& $app help | Out-String) -match 'Usage: snapfang')
    $terminal = Start-Process cmd -PassThru -ArgumentList '/k', "`"$app`" help"
    Start-Sleep -Seconds 3
    Save-Screen 'terminal'
    $terminal.Kill($true)

    # One plain color behind everything, so anything else in a picture stands out.
    $script = @'
Add-Type -AssemblyName System.Windows.Forms
$form = [System.Windows.Forms.Form]@{ Text = 'Backdrop'; FormBorderStyle = 'None'; WindowState = 'Maximized'; BackColor = 'Magenta' }
[System.Windows.Forms.Application]::Run($form)
'@
    $encoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($script))
    $backdrop = Start-Process pwsh -PassThru -NoNewWindow -ArgumentList '-NoProfile', '-EncodedCommand', $encoded
    if (-not (Wait-Until { Test-Window 'Backdrop' })) { throw 'The backdrop did not open.' }

    # Only this test may use FFmpeg, so Snapfang does not get to see it.
    $paths = $env:PATH
    $env:PATH = ($paths -split ';' | Where-Object { $_ -and -not (Test-Path (Join-Path $_ 'ffmpeg.exe')) }) -join ';'
    $snapfang = Start-Process $app -PassThru -NoNewWindow -RedirectStandardError "$out/snapfang.log"
    $env:PATH = $paths
    Check 'The app opens its window' (Wait-Until { Test-Window 'Snapfang' })
    Start-Sleep -Seconds 2
    Save-Screen 'start'

    [System.Windows.Forms.Clipboard]::Clear()
    Send-Keys $WIN, 0x2C
    Save-Shot 'screen' $SCREEN_WIDTH $SCREEN_HEIGHT

    Send-Keys 0x2C
    Select-Part
    Save-Shot 'region' $PART.Width $PART.Height

    [System.Windows.Forms.Clipboard]::Clear()
    # The keys that open the Snipping Tool otherwise.
    Send-Keys $WIN, $SHIFT, 0x53
    Select-Part
    Save-Shot 'system-region' $PART.Width $PART.Height

    # The bottom middle, where the controls are.
    $spot = [System.Drawing.Rectangle]::new($SCREEN_WIDTH / 2 - 120, $SCREEN_HEIGHT - 160, 240, 120)
    $before = (Get-Saved 'mp4').Count
    Move-Pointer 20 20
    & $app record | Out-Null
    Check 'The controls open while recording' (Wait-Until { Test-Window 'Snapfang Controls' })
    Start-Sleep -Seconds 4
    # One of the user's own keys, which stays beside those of the system.
    Send-Keys $CTRL, $SHIFT, 0x33
    Test-Video 'record' $before $SCREEN_WIDTH $SCREEN_HEIGHT $spot
    Check 'The controls close again' (-not (Test-Window 'Snapfang Controls'))

    $before = (Get-Saved 'mp4').Count
    Send-Keys $WIN, $SHIFT, 0x52
    Select-Part
    Move-Pointer 20 20
    [void](Wait-Until { Test-Window 'Snapfang Controls' })
    Start-Sleep -Seconds 4
    # Stop Recording is the first item.
    Select-TrayItem 'stop' $true
    Test-Video 'record-region' $before $PART.Width $PART.Height ([System.Drawing.Rectangle]::new(0, 0, 60, 60))

    # Quit is the last item.
    Select-TrayItem 'quit' $false
    Check 'Quit in the tray ends the app' $snapfang.WaitForExit(10000)
} finally {
    foreach ($process in $snapfang, $backdrop) { if ($process -and -not $process.HasExited) { $process.Kill($true) } }
    Get-Content "$out/snapfang.log" -ErrorAction Ignore
}
if ($failed) { throw "$failed checks failed." }
