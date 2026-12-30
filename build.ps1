$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) {throw 'Visual Studio C++ is required'}
& "$vs\MSBuild\Current\Bin\MSBuild.exe" GroundEffects.sln /p:Configuration=Release /p:Platform=x64 /verbosity:minimal
if ($LASTEXITCODE) {throw 'Build failed'}
$src='Plugins\GroundEffects'
$dest='x64\Release\Plugins\poe_groundEffects'
$dev="$vs\Common7\Tools\VsDevCmd.bat"
& cmd.exe /d /c "call `"$dev`" -arch=x64 -no_logo && cl /nologo /std:c++20 /utf-8 /EHsc /I$src\lib /IPOEFixer /bigobj /DNOMINMAX /Fo:x64\ /Fe:x64\Test.exe Test.cpp $src\src\Settings.cpp $src\src\FreezeRecorder.cpp $src\src\Scanner.cpp"
if ($LASTEXITCODE) {throw 'Test compilation failed'}
& .\x64\Test.exe
if ($LASTEXITCODE) {throw 'Test failed'}
$package='x64\package\Plugins\poe_groundEffects'
New-Item -ItemType Directory -Force "$package\lang" | Out-Null
Copy-Item "$dest\poe_groundEffects.dll" $package -Force
Copy-Item "$src\lang\*.json" "$package\lang" -Force
$zip='poe_groundEffects.zip'
Compress-Archive -Path 'x64\package\Plugins' -DestinationPath $zip -Force
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=[IO.Compression.ZipFile]::OpenRead((Resolve-Path $zip).Path)
try {
    $names=$archive.Entries.FullName.Replace('\','/')
    if ($names -cnotcontains 'Plugins/poe_groundEffects/poe_groundEffects.dll' -or
        $names -cnotcontains 'Plugins/poe_groundEffects/lang/en.json' -or
        ($names | Where-Object {$_ -cnotmatch '^Plugins/poe_groundEffects/(poe_groundEffects\.dll|lang/[A-Za-z_]+\.json)$'})) {throw 'Unexpected ZIP contents'}
} finally {$archive.Dispose()}
Get-FileHash $zip
