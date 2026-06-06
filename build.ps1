# Build the synth GDExtension. Stable entry point so it can be auto-allowed.
#   & C:\Users\furbe\Documents\dsp\build.ps1                       # windows debug
#   & C:\Users\furbe\Documents\dsp\build.ps1 -Target template_release
#   & C:\Users\furbe\Documents\dsp\build.ps1 -Web                  # web/wasm debug
#   & C:\Users\furbe\Documents\dsp\build.ps1 -Web -Target template_release
param(
	[string]$Target = "template_debug",
	[switch]$Web
)

$ErrorActionPreference = "Stop"
$proj = "C:\Users\furbe\Documents\dsp"
$scons = "$env:APPDATA\Python\Python39\Scripts\scons.exe"
$jobs = [Environment]::ProcessorCount
Set-Location $proj

if ($Web) {
	. "C:\Users\furbe\emsdk\emsdk_env.ps1" *> $null
	$pyDir = (Get-ChildItem "C:\Users\furbe\emsdk\python" -Directory | Select-Object -First 1).FullName
	$env:EMSDK_PYTHON = Join-Path $pyDir "python.exe"
	$env:PATH = $pyDir + ";" + $env:PATH
	& $scons platform=web target=$Target arch=wasm32 "-j$jobs"
} else {
	& $scons platform=windows target=$Target arch=x86_64 "-j$jobs"
}
