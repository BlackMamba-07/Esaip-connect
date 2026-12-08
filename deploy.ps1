# Produit le dossier dist/ : exécutables Release + DLL Qt + DLL MinGW,
# prêt à copier sur un PC Windows sans Qt.
# Usage (PowerShell, à la racine du projet) :  .\deploy.ps1
# Si Qt n'est pas dans C:\Qt :                .\deploy.ps1 -QtRoot D:\Qt
param(
    [string]$QtRoot = "C:\Qt",
    [string]$QtVersion = "6.8.3"
)
$ErrorActionPreference = "Stop"

$qt = Join-Path $QtRoot "$QtVersion\mingw_64"
$env:PATH = "$QtRoot\Tools\mingw1310_64\bin;$QtRoot\Tools\CMake_64\bin;$QtRoot\Tools\Ninja;$qt\bin;$env:PATH"
$root = $PSScriptRoot
$build = Join-Path $root "build-release"
$dist = Join-Path $root "dist"

Write-Host "1/4 Compilation Release..."
cmake -S $root -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt" | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Échec de la configuration CMake" }
cmake --build $build --target esaip-server esaip-client
if ($LASTEXITCODE -ne 0) { throw "Échec de la compilation" }

Write-Host "2/4 Préparation de dist/..."
if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory $dist | Out-Null
Copy-Item "$build\esaip-server.exe", "$build\esaip-client.exe" $dist

Write-Host "3/4 windeployqt (DLL Qt, plugins, DLL MinGW)..."
# Seul le pilote SQLite est utile : les autres pilotes SQL sont exclus.
# Pas de traductions Qt ni de rendu OpenGL logiciel (inutiles pour Qt Widgets).
windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw `
    --exclude-plugins qsqlodbc,qsqlpsql,qsqlmimer,qsqlibase,qsqloci `
    "$dist\esaip-server.exe" "$dist\esaip-client.exe"
if ($LASTEXITCODE -ne 0) { throw "Échec de windeployqt" }

Write-Host "4/4 Documentation..."
Copy-Item "$root\docs\guide_installation.md" $dist
Copy-Item "$root\docs\fiche_demonstration.md" $dist

Write-Host "Terminé : $dist"
