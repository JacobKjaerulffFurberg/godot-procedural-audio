# Build the synth GDExtension. Stable entry point so it can be auto-allowed.
#   & C:\Users\furbe\Documents\dsp\build.ps1                       # windows debug
#   & C:\Users\furbe\Documents\dsp\build.ps1 -Target template_release
#   & C:\Users\furbe\Documents\dsp\build.ps1 -Web                  # web/wasm debug
#   & C:\Users\furbe\Documents\dsp\build.ps1 -Web -Target template_release
param(
	[string]$Target = "template_debug",
	[switch]$Web
)

$proj = "C:\Users\furbe\Documents\dsp"
$scons = "$env:APPDATA\Python\Python39\Scripts\scons.exe"
$jobs = [Environment]::ProcessorCount
Set-Location $proj

if ($Web) {
	# emsdk_env.ps1 writes setup text to stderr, which PowerShell 5.1 wraps as a
	# terminating error under "Stop". Keep it non-fatal and trust scons' exit code.
	$ErrorActionPreference = "Continue"
	. "C:\Users\furbe\emsdk\emsdk_env.ps1" *> $null
	$pyDir = (Get-ChildItem "C:\Users\furbe\emsdk\python" -Directory | Select-Object -First 1).FullName
	$env:EMSDK_PYTHON = Join-Path $pyDir "python.exe"
	$env:PATH = $pyDir + ";" + $env:PATH
	& $scons platform=web target=$Target arch=wasm32 "-j$jobs"
	exit $LASTEXITCODE
} else {
	$ErrorActionPreference = "Stop"
	& $scons platform=windows target=$Target arch=x86_64 "-j$jobs"
}
