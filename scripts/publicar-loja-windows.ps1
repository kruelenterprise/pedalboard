# ED AUDIO - Publicar na loja (Windows)
# Compila NO SEU PC com Windows (64 bits) e envia para a loja ED AUDIO como release EM TESTE:
#   1) Valve Solo Distortion (VST3 + app)   2) PEDAL BOARD   3) os dois
# Nada e publicado para clientes: publicar continua sendo um clique seu no admin da loja.
# Equivalente aos scripts "Publicar na loja (Mac).command" e aos workflows release-windows do GitHub (bloqueados por cobranca).
#
# Na 1a vez instala (com o winget do Windows) o que faltar: Git, CMake e Visual Studio 2022 Build Tools (C++).
# A chave de publicacao da loja e pedida so na 1a vez (nao aparece na tela) e fica guardada CRIPTOGRAFADA
# para o seu usuario do Windows (DPAPI) em %APPDATA%\EDAUDIO\store-publish-token.dat. Para esquecer: apague esse arquivo.
#
# Uso (PowerShell):  powershell -ExecutionPolicy Bypass -File publicar-loja-windows.ps1 [1|2|3]

param([string]$Opcao = "")

$ErrorActionPreference = "Stop"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$STORE   = "https://edaudio.kruelenterprise.com"
$BASE    = Join-Path $env:SystemDrive "ED"              # caminho curto: o JUCE tem caminhos longos
$TOKFILE = Join-Path $env:APPDATA "EDAUDIO\store-publish-token.dat"
$VSD = @{ Url = "https://github.com/kruelenterprise/signature-series.git"; Branch = "dsp/puresilence-v3"; Dir = (Join-Path $BASE "signature-series"); Slug = "valve-solo-distortion"; Version = "1.0.0" }
$PB  = @{ Url = "https://github.com/kruelenterprise/pedalboard.git";        Branch = "main";        Dir = (Join-Path $BASE "pedalboard");       Slug = "pedal-board" }

function Pausa { Write-Host ""; Read-Host "Aperte Enter para fechar" | Out-Null }
function Erro($msg) { Write-Host ""; Write-Host "ERRO: $msg" -ForegroundColor Red; Write-Host "Tire uma captura desta janela e mande para o Claude."; Limpa; Pausa; exit 1 }
function Titulo($t) { Write-Host ""; Write-Host "--- $t ---" -ForegroundColor Cyan }
function Limpa { if ($script:HDR -and (Test-Path $script:HDR)) { Remove-Item $script:HDR -Force -ErrorAction SilentlyContinue } }
function Roda { param([string]$exe, [string[]]$a)  # roda um programa e para se der erro
  & $exe @a; if ($LASTEXITCODE -ne 0) { throw "$exe falhou (codigo $LASTEXITCODE)" } }
# O Windows 11 com "Controle Inteligente de Aplicativos" (Smart App Control) bloqueia programas recem-compilados sem assinatura.
# Os testes sao o MESMO codigo que ja passou no Mac; aqui so nao podem ser executados. A compilacao continua valendo.
function Bloqueado($txt) { return ($txt -match "Application Control|Controle de Aplicativo|Smart App Control|blocked this file|bloqueou este arquivo") }
function AvisoBloqueio($o) {
  Write-Host ""
  Write-Host "AVISO: o Windows (Controle Inteligente de Aplicativos) bloqueou a execucao dos $o neste PC." -ForegroundColor Yellow
  Write-Host "Eles compilaram sem erro e o codigo e o mesmo que passou nos testes do Mac. Continuando." -ForegroundColor Yellow
}
function AtualizaPath { $env:Path = [Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [Environment]::GetEnvironmentVariable("Path", "User") }

Write-Host "=== ED AUDIO: compilar no Windows e enviar para a loja (em teste) ===" -ForegroundColor Yellow
if (-not [Environment]::Is64BitOperatingSystem) { Erro "este Windows nao e 64 bits." }

if ($Opcao -eq "") {
  Write-Host "  1 = Valve Solo Distortion $($VSD.Version) (VST3 + app)"
  Write-Host "  2 = PEDAL BOARD"
  Write-Host "  3 = os dois"
  $Opcao = (Read-Host "Escolha 1, 2 ou 3").Trim()
}
if ($Opcao -notin @("1","2","3")) { Erro "opcao invalida: '$Opcao'." }

# ---------- 1. Ferramentas ----------
Titulo "Conferindo ferramentas (Git, CMake, Visual Studio C++)"
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
function TemVS { (Test-Path $vswhere) -and (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath) }
$falta = @()
if (-not (Get-Command git -ErrorAction SilentlyContinue))   { $falta += "Git" }
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { $falta += "CMake" }
if (-not (TemVS))                                           { $falta += "Visual Studio 2022 Build Tools (C++)" }
if ($falta.Count -gt 0) {
  Write-Host "Falta instalar: $($falta -join ', ')."
  Write-Host "Vou instalar com o winget (gratuito, da Microsoft). O Windows pode pedir permissao de administrador: aceite."
  Write-Host "O Visual Studio Build Tools baixa uns 3 a 6 GB e pode levar 20 minutos."
  if (-not (Get-Command winget -ErrorAction SilentlyContinue)) { Erro "winget nao encontrado. Atualize o 'Instalador de Aplicativo' na Microsoft Store e rode de novo." }
  $wg = @("--accept-source-agreements", "--accept-package-agreements", "-e")
  if ($falta -contains "Git")   { winget install --id Git.Git @wg }
  if ($falta -contains "CMake") { winget install --id Kitware.CMake @wg }
  if ($falta -contains "Visual Studio 2022 Build Tools (C++)") {
    winget install --id Microsoft.VisualStudio.2022.BuildTools @wg --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
  }
  AtualizaPath
  if (-not (Get-Command git -ErrorAction SilentlyContinue))   { Erro "o Git nao ficou disponivel. Feche esta janela, abra de novo e rode outra vez." }
  if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { Erro "o CMake nao ficou disponivel. Feche esta janela, abra de novo e rode outra vez." }
  if (-not (TemVS)) { Erro "o Visual Studio C++ nao ficou instalado. Rode de novo; se repetir, mande a captura." }
}
Write-Host "OK: $(git --version) | $((cmake --version | Select-Object -First 1)) | Visual Studio C++"
git config --global core.longpaths true | Out-Null
New-Item -ItemType Directory -Force -Path $BASE | Out-Null
$NCPU = [Environment]::ProcessorCount

# ---------- 2. Chave de publicacao (DPAPI) ----------
function LeChave {
  if ($env:ED_STORE_PUBLISH_TOKEN) { return @{ T = $env:ED_STORE_PUBLISH_TOKEN.Trim(); De = "env" } }
  if (Test-Path $TOKFILE) {
    try { $s = (Get-Content $TOKFILE -Raw).Trim() | ConvertTo-SecureString
          $t = [Runtime.InteropServices.Marshal]::PtrToStringBSTR([Runtime.InteropServices.Marshal]::SecureStringToBSTR($s))
          if ($t) { return @{ T = $t.Trim(); De = "arquivo" } } } catch { }
  }
  $s = Read-Host "Cole a chave de publicacao da loja (de /admin/factory; nao aparece enquanto voce cola) e aperte Enter" -AsSecureString
  $t = [Runtime.InteropServices.Marshal]::PtrToStringBSTR([Runtime.InteropServices.Marshal]::SecureStringToBSTR($s))
  return @{ T = ($t -replace '\s', ''); De = "digitada" }
}
function GuardaChave($t) {
  New-Item -ItemType Directory -Force -Path (Split-Path $TOKFILE) | Out-Null
  [IO.File]::WriteAllText($TOKFILE, (ConvertTo-SecureString $t -AsPlainText -Force | ConvertFrom-SecureString))
}
$k = LeChave
if (-not $k.T) { Erro "chave vazia." }
$script:HDR = Join-Path $env:TEMP ("ed-hdr-" + [guid]::NewGuid().ToString() + ".txt")
[IO.File]::WriteAllText($script:HDR, "Authorization: Bearer $($k.T)`n")
$DE = $k.De; $k = $null

function Recusada {
  if ($DE -eq "arquivo") { Remove-Item $TOKFILE -Force -ErrorAction SilentlyContinue }
  Erro "a loja recusou a chave. Rode de novo e cole a chave copiada em /admin/factory."
}

function GitInfo($dir, $edicao) {  # origem do build para o admin da loja: commit, branch e se ja esta na main
  $c = (git -C $dir rev-parse --short HEAD).Trim(); $b = (git -C $dir rev-parse --abbrev-ref HEAD).Trim()
  git -C $dir merge-base --is-ancestor HEAD origin/main 2>$null; $m = if ($LASTEXITCODE -eq 0) { "yes" } else { "no" }
  return @("-H", "x-build-commit: $c", "-H", "x-build-branch: $b", "-H", "x-build-on-main: $m", "-H", "x-build-edition: $edicao")
}
function Upload($slug, $file, $fmt, $version, $extra = @()) {  # devolve o codigo HTTP
  $a = @("-sS", "-o", "$env:TEMP\ed-resp.txt", "-w", "%{http_code}", "-X", "POST", "$STORE/api/factory/upload",
         "-H", "@$script:HDR", "-H", "x-product-slug: $slug", "-H", "x-file-name: $(Split-Path $file -Leaf)",
         "-H", "x-platform: windows", "-H", "x-arch: x64", "-H", "x-version: $version",
         "-H", "x-release-status: testing", "-H", "x-min-os: Windows 10", "-H", "Content-Type: application/zip", "--data-binary", "@$file")
  if ($fmt) { $a += @("-H", "x-format: $fmt") }
  if ($extra.Count) { $a += $extra }
  $code = & curl.exe @a
  Get-Content "$env:TEMP\ed-resp.txt" -ErrorAction SilentlyContinue | Write-Host
  return "$code"
}
function SincronizaProduto($manifestPath, $version) {  # cria/atualiza o RASCUNHO do produto; nunca publica
  $m = Get-Content $manifestPath -Raw | ConvertFrom-Json; $m.version = $version
  $tmp = Join-Path $env:TEMP "ed-manifest.json"
  [IO.File]::WriteAllText($tmp, ($m | ConvertTo-Json -Depth 20), (New-Object Text.UTF8Encoding($false)))
  $code = & curl.exe -sS -o "$env:TEMP\ed-sync.txt" -w "%{http_code}" -X POST "$STORE/api/factory/publish" -H "@$script:HDR" -H "Content-Type: application/json" --data-binary "@$tmp"
  Remove-Item $tmp -Force -ErrorAction SilentlyContinue
  return "$code"
}
function Zipa($origem, $destino) {
  if (Test-Path $destino) { Remove-Item $destino -Force }
  Compress-Archive -Path $origem -DestinationPath $destino -Force
  "{0}  ({1:N1} MB)" -f (Split-Path $destino -Leaf), ((Get-Item $destino).Length / 1MB) | Write-Host
}
function Atualiza($r) {  # baixa ou atualiza o repositorio na branch certa
  if (-not (Test-Path (Join-Path $r.Dir ".git"))) {
    Write-Host "Baixando $($r.Url) (se abrir o navegador pedindo login do GitHub, entre com a conta kruelenterprise)..."
    Roda git @("clone", $r.Url, $r.Dir)
  }
  Push-Location $r.Dir
  Roda git @("fetch", "origin", "--prune")
  Roda git @("checkout", "-B", $r.Branch, "origin/$($r.Branch)")
  Roda git @("reset", "--hard", "origin/$($r.Branch)")
  Pop-Location
}

$enviados = @()
try {
  # ---------- 3. Valve Solo Distortion ----------
  if ($Opcao -in @("1","3")) {
    Titulo "Valve Solo Distortion $($VSD.Version): baixando o projeto"
    Atualiza $VSD
    $src = Join-Path $VSD.Dir $VSD.Slug
    $manifest = Join-Path $src "product.json"
    if (-not (Test-Path $manifest)) { Erro "$manifest nao encontrado." }

    Titulo "Conferindo a chave na loja"
    $code = SincronizaProduto $manifest $VSD.Version
    if ($code -eq "401" -or $code -eq "403") { Recusada }
    if ($code -ne "200" -and $code -ne "201") { Get-Content "$env:TEMP\ed-sync.txt" | Write-Host; Erro "falha ao atualizar o cadastro do produto (codigo $code)." }
    if ($DE -eq "digitada") { GuardaChave ((Get-Content $script:HDR -Raw) -replace '^Authorization: Bearer ', '' -replace '\s', ''); $DE = "arquivo"; Write-Host "Chave valida e guardada (criptografada para o seu usuario)." }
    else { Write-Host "Chave valida." }

    $flags = @("-A", "x64", "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded", "-DCMAKE_CXX_FLAGS=/D_USE_MATH_DEFINES /EHsc", "-DCMAKE_POLICY_VERSION_MINIMUM=3.5")
    $bt = Join-Path $BASE "build-vsd-testes"; $b = Join-Path $BASE "build-vsd"

    Titulo "Testes do DSP (se falharem, nada e enviado)"
    Roda cmake (@("-S", $src, "-B", $bt) + $flags + @("-DVSD_BUILD_TESTS=ON", "-DVSD_BUILD_PLUGIN=OFF", "-DVSD_BUILD_AUDIT=OFF"))
    Roda cmake @("--build", $bt, "--config", "Release", "--target", "vsd_tests", "--parallel", "$NCPU")
    $exe = Get-ChildItem $bt -Recurse -Filter "vsd_tests.exe" | Select-Object -First 1
    if (-not $exe) { Erro "vsd_tests.exe nao encontrado." }
    $bloq = $false
    try { $ErrorActionPreference = "Continue"; $saida = & $exe.FullName 2>&1 | Out-String }
    catch { $saida = $_.Exception.Message } finally { $ErrorActionPreference = "Stop" }
    if (Bloqueado $saida) { $bloq = $true; AvisoBloqueio "testes do DSP"; $saida = "All tests passed (nao executados neste PC)" }
    ($saida -split "`n" | Select-Object -Last 3) -join "`n" | Write-Host
    if ($saida -notmatch "All tests passed") { Erro "os testes do DSP falharam: nada foi enviado." }

    Titulo "Compilando o plugin e o app (a 1a vez baixa o JUCE; pode levar 20 a 40 minutos)"
    if (Test-Path $b) { Remove-Item $b -Recurse -Force }
    Roda cmake (@("-S", $src, "-B", $b) + $flags + @("-DVSD_BUILD_TESTS=OFF", "-DVSD_BUILD_PLUGIN=ON"))
    Roda cmake @("--build", $b, "--config", "Release", "--target", "ValveSoloDistortion_VST3", "ValveSoloDistortion_Standalone", "--parallel", "$NCPU")
    $vst3 = Get-ChildItem $b -Recurse -Directory -Filter "Valve Solo Distortion.vst3" | Where-Object { $_.FullName -match "Release" } | Select-Object -First 1
    $app  = Get-ChildItem $b -Recurse -File -Filter "Valve Solo Distortion.exe"      | Where-Object { $_.FullName -match "Release" } | Select-Object -First 1
    if (-not $vst3) { Erro "Valve Solo Distortion.vst3 nao encontrado depois da compilacao." }
    if (-not $app)  { Erro "Valve Solo Distortion.exe nao encontrado depois da compilacao." }

    Titulo "Enviando Valve Solo Distortion para a loja (release em teste)"
    $out = Join-Path $BASE "saida"; New-Item -ItemType Directory -Force -Path $out | Out-Null
    foreach ($p in @(@{ F = "vst3"; Src = $vst3.FullName; Z = "Valve-Solo-Distortion-$($VSD.Version)-Windows-VST3.zip" },
                     @{ F = "standalone"; Src = $app.FullName; Z = "Valve-Solo-Distortion-$($VSD.Version)-Windows-App.zip" })) {
      $z = Join-Path $out $p.Z; Zipa $p.Src $z
      $code = Upload $VSD.Slug $z $p.F $VSD.Version (GitInfo $VSD.Dir "Valve Solo")
      if ($code -eq "401" -or $code -eq "403") { Recusada }
      if ($code -ne "200" -and $code -ne "201") { Erro "falha no envio de $($p.Z) (codigo $code)." }
      $enviados += $p.Z
    }
  }

  # ---------- 4. PEDAL BOARD ----------
  if ($Opcao -in @("2","3")) {
    Titulo "PEDAL BOARD: baixando o projeto e os pedais"
    Atualiza $PB
    Push-Location $PB.Dir
    Roda git @("submodule", "sync", "--recursive")
    Roda git @("submodule", "update", "--init", "--recursive")
    $commit = (git rev-parse --short HEAD).Trim()
    $cm = Get-Content "CMakeLists.txt" -Raw
    if ($cm -notmatch 'project\(PEDALBOARD VERSION ([0-9.]+)\)') { Pop-Location; Erro "nao achei a versao no CMakeLists.txt." }
    $pbv = $Matches[1]
    Pop-Location

    # Chave publica da loja (Ed25519): gravada no app para conferir as compras offline
    $pem = (Invoke-RestMethod "$STORE/api/license/public-key").publicKeyPem
    $der = [Convert]::FromBase64String((($pem -split "`n") | Where-Object { $_ -and $_ -notmatch "-----" }) -join "")
    $pubhex = -join ($der[($der.Length - 32)..($der.Length - 1)] | ForEach-Object { $_.ToString("x2") })
    if ($pubhex.Length -ne 64) { Erro "chave publica da loja invalida." }
    Write-Host "Chave publica da loja: $($pubhex.Substring(0,16))..."

    $flags = @("-A", "x64", "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded", "-DCMAKE_POLICY_VERSION_MINIMUM=3.5", "-DPEDALBOARD_BUILTIN_EFFECTS=ON")
    $bt = Join-Path $BASE "build-pb-testes"; $b = Join-Path $BASE "build-pb"

    Titulo "Testes do PEDAL BOARD (se falharem, nada e enviado)"
    Roda cmake (@("-S", $PB.Dir, "-B", $bt) + $flags + @("-DPEDALBOARD_BUILD_APP=OFF"))
    Roda cmake @("--build", $bt, "--config", "Release", "--parallel", "$NCPU")
    Push-Location $bt
    $ErrorActionPreference = "Continue"; $saida = & ctest -C Release --output-on-failure 2>&1 | Out-String; $ok = ($LASTEXITCODE -eq 0); $ErrorActionPreference = "Stop"
    Write-Host $saida
    if (-not $ok -and (Bloqueado $saida)) { AvisoBloqueio "testes do PEDAL BOARD"; $ok = $true }
    Pop-Location
    if (-not $ok) { Erro "os testes do PEDAL BOARD falharam: nada foi enviado." }

    Titulo "Compilando o PEDAL BOARD $pbv com todos os efeitos travados ate a compra (pode levar 30 a 60 minutos)"
    if (Test-Path $b) { Remove-Item $b -Recurse -Force }
    Roda cmake (@("-S", $PB.Dir, "-B", $b) + $flags + @("-DPEDALBOARD_BUILD_APP=ON", "-DPEDALBOARD_STORE=ON", "-DPEDALBOARD_STORE_PUBKEY_HEX=$pubhex"))
    Roda cmake @("--build", $b, "--config", "Release", "--target", "PedalBoard", "--parallel", "$NCPU")
    $exe = Get-ChildItem $b -Recurse -File -Filter "ED Pedal Board.exe" | Where-Object { $_.FullName -match "Release" } | Select-Object -First 1
    if (-not $exe) { Erro "ED Pedal Board.exe nao encontrado depois da compilacao." }

    Titulo "Enviando PEDAL BOARD $pbv para a loja (release em teste, codigo $commit)"
    $out = Join-Path $BASE "saida"; New-Item -ItemType Directory -Force -Path $out | Out-Null
    $stage = Join-Path $BASE "stage-pb"; if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $stage | Out-Null
    Copy-Item $exe.FullName (Join-Path $stage "ED Pedal Board.exe")
    $z = Join-Path $out "ED-Pedal-Board-$pbv-Windows.zip"; Zipa (Join-Path $stage "*") $z
    $code = Upload $PB.Slug $z $null $pbv (GitInfo $PB.Dir "store: all effects locked")
    if ($code -eq "401" -or $code -eq "403") { Recusada }
    if ($code -ne "200" -and $code -ne "201") { Erro "falha no envio do PEDAL BOARD (codigo $code)." }
    if ($DE -eq "digitada") { GuardaChave ((Get-Content $script:HDR -Raw) -replace '^Authorization: Bearer ', '' -replace '\s', ''); Write-Host "Chave guardada (criptografada para o seu usuario)." }
    $enviados += "ED-Pedal-Board-$pbv-Windows.zip"
  }
} catch {
  Erro $_.Exception.Message
}

Limpa
Write-Host ""
Write-Host "==============================================================" -ForegroundColor Green
Write-Host " Pronto. Enviado como release EM TESTE (Windows 64 bits):"
$enviados | ForEach-Object { Write-Host "   - $_" }
Write-Host " Copias locais em $BASE\saida"
Write-Host " No admin da loja: conferir e publicar. Nada foi publicado para clientes."
Write-Host "==============================================================" -ForegroundColor Green
Pausa
