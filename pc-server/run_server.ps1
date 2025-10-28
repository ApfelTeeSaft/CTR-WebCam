# Run the 3DS Webcam Bridge PC server (Windows)
param(
    [string]$Listen = "0.0.0.0",
    [int]$Port = 9000,
    [string]$StereoMode = "off",
    [string]$Device = $null,
    [string]$DualDevices = $null,
    [int]$Width = 640,
    [int]$Height = 480,
    [int]$Fps = 15,
    [string]$PreferBackend = "pyvirtualcam",
    [switch]$Verbose
)

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$VenvDir = Join-Path (Split-Path -Parent $ScriptDir) ".venv"
$VenvActivate = Join-Path $VenvDir "Scripts\Activate.ps1"

# Activate virtual environment if it exists
if (Test-Path $VenvActivate) {
    Write-Host "Activating virtual environment..."
    & $VenvActivate
} else {
    Write-Warning "Virtual environment not found at $VenvDir"
    Write-Warning "Run ..\scripts\windows\pc-install.ps1 first to set up dependencies"
}

# Build command line arguments
$Args = @(
    "--listen", $Listen,
    "--port", $Port,
    "--stereo-mode", $StereoMode,
    "--width", $Width,
    "--height", $Height,
    "--fps", $Fps,
    "--prefer-backend", $PreferBackend
)

if ($Device) {
    $Args += "--device"
    $Args += $Device
}

if ($DualDevices) {
    $Args += "--dual-devices"
    $Args += $DualDevices
}

if ($Verbose) {
    $Args += "--verbose"
}

# Run server
$ServerScript = Join-Path $ScriptDir "server.py"
python $ServerScript @Args
