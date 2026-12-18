$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true

$stage = Join-Path $env:RUNNER_TEMP 'mesa-install'
meson setup build "--prefix=$stage" --libdir=lib --buildtype=release `
    -Dplatforms=windows '-Dgallium-drivers=zink,d3d12,softpipe' `
    '-Dvulkan-drivers=[]' -Degl=enabled -Dgles1=enabled -Dgles2=enabled `
    -Dopengl=true -Dglx=disabled -Dgbm=disabled -Dllvm=disabled `
    -Dbuild-tests=false '-Dvideo-codecs=[]' -Dgallium-d3d12-video=disabled `
    -Dgallium-wgl-dll-name=libgallium_wgl `
    --force-fallback-for=zlib -Dzlib:default_library=static
meson compile -C build -j $env:NUMBER_OF_PROCESSORS
meson install -C build --no-rebuild

foreach ($library in @('libEGL.dll', 'libgallium_wgl.dll', 'opengl32.dll')) {
    if (!(Test-Path (Join-Path $stage "bin/$library"))) {
        throw "Missing library: $library"
    }
}
$crt = Get-ChildItem "$env:VCToolsRedistDir/x64" -Directory -Filter 'Microsoft.VC*.CRT' |
    Select-Object -First 1
if (!$crt) { throw 'MSVC runtime directory not found' }
Copy-Item "$($crt.FullName)/*.dll" "$stage/bin/"

$dxcHash = '9ad895a6b039e3a8f8c22a1009f866800b840a74b50db9218d13319e215ea8a4'
$dxcArchive = Join-Path $env:RUNNER_TEMP 'dxc.zip'
$dxcDir = Join-Path $env:RUNNER_TEMP 'dxc'
Invoke-WebRequest https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.8.2505.1/dxc_2025_07_14.zip -OutFile $dxcArchive
if ((Get-FileHash $dxcArchive -Algorithm SHA256).Hash.ToLowerInvariant() -ne $dxcHash) {
    throw 'DXC checksum mismatch'
}
Expand-Archive $dxcArchive -DestinationPath $dxcDir
Copy-Item "$dxcDir/bin/x64/dxil.dll" "$stage/bin/"

$licenseDir = New-Item -ItemType Directory -Force "$stage/share/licenses/mesa"
Copy-Item docs/license.rst $licenseDir
Copy-Item licenses "$licenseDir/Mesa" -Recurse
Copy-Item subprojects/DirectX-Headers-1.0/LICENSE "$licenseDir/DirectX-Headers-LICENSE"
Copy-Item subprojects/zlib-1.3.1/README "$licenseDir/zlib-README"
Copy-Item "$dxcDir/LICENSE*" $licenseDir
New-Item -ItemType Directory -Force dist | Out-Null
$version = (Get-Content VERSION -Raw).Trim()
Compress-Archive -Path "$stage/*" -DestinationPath "dist/mesa-$version-windows-x64.zip"
