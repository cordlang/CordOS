# Arranca CordOS en VirtualBox (app de escritorio).
# Rutas canónicas (una sola):
#   dist\cordos.iso   — ISO de producto (make copia aquí)
#   out\persist.vdi   — disco AHCI persistente del guest
# Requisitos: ISO compilada (`make` en WSL) y VirtualBox en Windows.

$ErrorActionPreference = "Stop"

$VmName = "CordOS"
$DistDir = Join-Path $PSScriptRoot "dist"
$OutDir = Join-Path $PSScriptRoot "out"
$IsoPath = Join-Path $DistDir "cordos.iso"
$PersistImg = Join-Path $OutDir "persist.img"
$PersistVdi = Join-Path $OutDir "persist.vdi"

function Find-VBoxManage {
    $candidates = @()
    if ($env:VBOX_MSI_INSTALL_PATH) {
        $candidates += (Join-Path $env:VBOX_MSI_INSTALL_PATH "VBoxManage.exe")
    }
    if ($env:VBOX_INSTALL_PATH) {
        $candidates += (Join-Path $env:VBOX_INSTALL_PATH "VBoxManage.exe")
    }
    $candidates += @(
        (Join-Path $env:ProgramFiles "Oracle\VirtualBox\VBoxManage.exe"),
        (Join-Path ${env:ProgramFiles(x86)} "Oracle\VirtualBox\VBoxManage.exe")
    )
    foreach ($path in $candidates) {
        if ($path -and (Test-Path -LiteralPath $path)) {
            return $path
        }
    }
    $cmd = Get-Command "VBoxManage.exe" -ErrorAction SilentlyContinue
    if ($cmd) {
        return $cmd.Source
    }
    return $null
}

function Invoke-VBox {
    param([string[]]$VArgs)
    & $script:VBoxManage @VArgs
    if ($LASTEXITCODE -ne 0) {
        throw "VBoxManage failed: $($VArgs -join ' ')"
    }
}

function Invoke-VBoxSoft {
    param([string[]]$VArgs)
    # Best-effort: these calls are expected to fail on some hosts/VM states.
    # With the script-wide "Stop" preference, anything VBoxManage writes to
    # stderr would otherwise abort the whole run, so drop the preference for
    # the duration of the call and swallow both streams.
    $prev = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try {
        & $script:VBoxManage @VArgs 2>&1 | Out-Null
    } catch {
    } finally {
        $ErrorActionPreference = $prev
    }
}

function Normalize-VBoxPath {
    param([string]$Raw)
    if (-not $Raw -or $Raw -eq "none") { return $null }
    return ($Raw.Trim('"') -replace '\\\\', '\')
}

function Get-SataControllerName {
    param([string[]]$Info)
    $names = @{}
    $types = @{}
    foreach ($line in $Info) {
        if ($line -match '^storagecontrollername(\d+)="(.*)"$') {
            $names[$Matches[1]] = $Matches[2]
        } elseif ($line -match '^storagecontrollertype(\d+)="(.*)"$') {
            $types[$Matches[1]] = $Matches[2]
        }
    }
    foreach ($k in @($names.Keys)) {
        if ($types.ContainsKey($k) -and $types[$k] -eq "IntelAhci") {
            return $names[$k]
        }
    }
    return $null
}

function Get-StorageSlot {
    param([string[]]$Info, [string]$Ctl, [int]$Port, [int]$Device)
    $want = "$Ctl-$Port-$Device"
    foreach ($line in $Info) {
        if ($line -match ('^"' + [regex]::Escape($want) + '"="(.*)"$')) {
            return $Matches[1]
        }
    }
    return "none"
}

function Get-StorageSlotUuid {
    param([string[]]$Info, [string]$Ctl, [int]$Port, [int]$Device)
    $want = "$Ctl-ImageUUID-$Port-$Device"
    foreach ($line in $Info) {
        if ($line -match ('^"' + [regex]::Escape($want) + '"="(.*)"$')) {
            return $Matches[1].Trim('"')
        }
    }
    return $null
}

function Ensure-PersistVdiFile {
    if (-not (Test-Path -LiteralPath $OutDir)) {
        New-Item -ItemType Directory -Path $OutDir | Out-Null
    }
    if (Test-Path -LiteralPath $PersistVdi) {
        return
    }
    if (-not (Test-Path -LiteralPath $PersistImg)) {
        $fs = [System.IO.File]::Open($PersistImg, [System.IO.FileMode]::Create,
                                     [System.IO.FileAccess]::Write)
        $fs.SetLength(16MB)
        $fs.Close()
        Write-Host "Creado out\persist.img (16 MiB)"
    }
    Invoke-VBox -VArgs @("convertfromraw", $PersistImg, $PersistVdi, "--format", "VDI")
    Write-Host "Creado out\persist.vdi"
}

function Detach-SataDisk {
    param([string]$Sata, [string]$PathOrUuid)
    Invoke-VBoxSoft -VArgs @(
        "storageattach", $VmName,
        "--storagectl", $Sata,
        "--port", "0",
        "--device", "0",
        "--medium", "none"
    )
    # Nunca --delete: borra el .vdi del disco y luego storageattach falla.
    if ($PathOrUuid) {
        Invoke-VBoxSoft -VArgs @("closemedium", "disk", $PathOrUuid)
    }
}

function Ensure-PersistHdd {
    # VirtualBox SATA = AHCI HDD interno. Siempre out\persist.vdi.
    # Cada arranque: desengancha, limpia UUID del registro (sin borrar el
    # fichero), asegura que el VDI exista, y vuelve a montar.
    $info = @(& $script:VBoxManage showvminfo $VmName --machinereadable)
    $sata = Get-SataControllerName $info
    if (-not $sata) {
        Write-Host "Anadiendo SATA AHCI (disco interno del PC)..."
        Invoke-VBox -VArgs @(
            "storagectl", $VmName,
            "--name", "SATA",
            "--add", "sata",
            "--controller", "IntelAhci",
            "--portcount", "2",
            "--bootable", "off"
        )
        $sata = "SATA"
        $info = @(& $script:VBoxManage showvminfo $VmName --machinereadable)
    }

    $slot = Normalize-VBoxPath (Get-StorageSlot $info $sata 0 0)
    $slotUuid = Get-StorageSlotUuid $info $sata 0 0
    if ($slot -or $slotUuid) {
        Write-Host "Limpiando SATA 0 (slot=$slot uuid=$slotUuid)..."
        Detach-SataDisk -Sata $sata -PathOrUuid $(if ($slotUuid) { $slotUuid } else { $slot })
    }
    Invoke-VBoxSoft -VArgs @("closemedium", "disk", $PersistVdi)

    # Quitar HDD fantasma en IDE 1:0 si quedó de migraciones viejas.
    $info = @(& $script:VBoxManage showvminfo $VmName --machinereadable)
    $ide10 = Normalize-VBoxPath (Get-StorageSlot $info "IDE" 1 0)
    if ($ide10) {
        Write-Host "Quitando HDD extra de IDE 1:0"
        Invoke-VBoxSoft -VArgs @(
            "storageattach", $VmName,
            "--storagectl", "IDE",
            "--port", "1",
            "--device", "0",
            "--medium", "none"
        )
    }

    # Tras closemedium el fichero debe seguir; si falta (p.ej. clean), créalo.
    Ensure-PersistVdiFile

    Invoke-VBox -VArgs @(
        "storageattach", $VmName,
        "--storagectl", $sata,
        "--port", "0",
        "--device", "0",
        "--type", "hdd",
        "--medium", $PersistVdi
    )
    Write-Host "Montando disco del sistema: $PersistVdi (SATA 0 / AHCI)"
}

function Ensure-ProductIso {
    # Una sola ruta de producto: dist\cordos.iso.
    # Si make dejó solo out\cordos.iso, cópiala a dist.
    if (-not (Test-Path -LiteralPath $DistDir)) {
        New-Item -ItemType Directory -Path $DistDir | Out-Null
    }
    $built = Join-Path $OutDir "cordos.iso"
    if (-not (Test-Path -LiteralPath $IsoPath)) {
        if (Test-Path -LiteralPath $built) {
            Copy-Item -Force -LiteralPath $built -Destination $IsoPath
        }
    }
    if (-not (Test-Path -LiteralPath $IsoPath)) {
        Write-Host "No esta la ISO: $IsoPath"
        Write-Host "Compilala primero en WSL:"
        Write-Host "  wsl -d Ubuntu -- bash -lc 'cd /mnt/d/os && make ARCH=x86_64'"
        exit 1
    }
}

$script:VBoxManage = Find-VBoxManage
if (-not $script:VBoxManage) {
    Write-Host "No encuentro VirtualBox (VBoxManage.exe)."
    Write-Host "Instala VirtualBox: https://www.virtualbox.org/wiki/Downloads"
    exit 1
}

Ensure-ProductIso
Write-Host "ISO: $IsoPath"
Write-Host "Disco: $PersistVdi"

$vmList = @(& $script:VBoxManage list vms)
$exists = $false
# VBoxManage is case-sensitive. The machine on this host is often
# registered as "cord", not "CordOS" — then startvm 404s and the user
# keeps booting the old VMSVGA VM with out\cordos.iso (the 1px line).
$vmAliases = @($VmName, "cordos", "cord")
foreach ($want in $vmAliases) {
    foreach ($line in $vmList) {
        if ($line -cmatch ('^"([^"]+)"') -and ($Matches[1] -ieq $want)) {
            $VmName = $Matches[1]
            $exists = $true
            break
        }
    }
    if ($exists) { break }
}

# Orphan on disk: .vbox left behind after unregister / crashed create.
# createvm then fails with VBOX_E_FILE_ERROR ("settings file already exists").
function Find-OrphanCordosVbox {
    $roots = @(
        (Join-Path $env:USERPROFILE "VirtualBox VMs"),
        (Join-Path $env:USERPROFILE "VirtualBox VMs\CordOS"),
        (Join-Path $env:USERPROFILE "VirtualBox VMs\cordos")
    )
    foreach ($root in $roots) {
        if (-not (Test-Path -LiteralPath $root)) { continue }
        $hits = @(Get-ChildItem -LiteralPath $root -Filter "*.vbox" -Recurse -ErrorAction SilentlyContinue |
            Where-Object { $_.BaseName -ieq "CordOS" -or $_.BaseName -ieq "cordos" -or $_.Directory.Name -ieq "CordOS" })
        if ($hits.Count -gt 0) {
            return $hits[0].FullName
        }
    }
    $legacy = Join-Path $env:USERPROFILE "VirtualBox VMs\CordOS\CordOS.vbox"
    if (Test-Path -LiteralPath $legacy) {
        return $legacy
    }
    return $null
}

if (-not $exists) {
    $orphan = Find-OrphanCordosVbox
    if ($orphan) {
        Write-Host "VM CordOS en disco sin registrar. Registrando: $orphan"
        Invoke-VBox -VArgs @("registervm", $orphan)
        $VmName = ([System.IO.Path]::GetFileNameWithoutExtension($orphan))
        $exists = $true
    }
}

if (-not $exists) {
    Write-Host "Creando maquina virtual '$VmName' (64-bit, BIOS, raton PS/2)..."
    try {
        Invoke-VBox -VArgs @("createvm", "--name", $VmName, "--ostype", "Other_64", "--register")
    } catch {
        $orphan = Find-OrphanCordosVbox
        if ($orphan) {
            Write-Host "createvm choco con archivo existente; registro $orphan"
            Invoke-VBox -VArgs @("registervm", $orphan)
            $VmName = ([System.IO.Path]::GetFileNameWithoutExtension($orphan))
            $exists = $true
        } else {
            throw
        }
    }
}

if (-not $exists) {
    Invoke-VBox -VArgs @(
        "modifyvm", $VmName,
        "--memory", "512",
        "--cpus", "1",
        "--acpi", "on",
        "--ioapic", "on",
        "--pae", "on",
        "--hwvirtex", "on",
        "--nestedpaging", "on",
        "--boot1", "dvd",
        "--boot2", "none",
        "--boot3", "none",
        "--boot4", "none",
        "--vram", "128",
        "--mouse", "ps2",
        "--keyboard", "ps2",
        "--rtcuseutc", "on",
        "--nic1", "nat",
        "--nictype1", "82540EM",
        "--cableconnected1", "on"
    )
    Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--firmware", "bios")
    Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--graphicscontroller", "VBoxVGA")
    Invoke-VBox -VArgs @("storagectl", $VmName, "--name", "IDE", "--add", "ide", "--controller", "PIIX4")
    Invoke-VBox -VArgs @("storagectl", $VmName, "--name", "SATA", "--add", "sata", "--controller", "IntelAhci", "--portcount", "2", "--bootable", "off")
    Write-Host "VM creada."
}

$running = & $script:VBoxManage list runningvms
$isRunning = $false
foreach ($line in $running) {
    if ($line -match ('^"' + [regex]::Escape($VmName) + '"')) {
        $isRunning = $true
        break
    }
}
if ($isRunning) {
    Write-Host "La VM '$VmName' ya esta en marcha. Cierra esa ventana o:"
    Write-Host "  `"$($script:VBoxManage)`" controlvm $VmName poweroff"
    exit 0
}

# Stale lock after a failed startvm (e.g. missing persist.vdi dialog).
Invoke-VBoxSoft -VArgs @("controlvm", $VmName, "poweroff")
Start-Sleep -Milliseconds 400

Add-Type -AssemblyName System.Windows.Forms | Out-Null
$bounds = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$gw = [int]$bounds.Width
$gh = [int]$bounds.Height
if ($gw -lt 640) { $gw = 640 }
if ($gh -lt 400) { $gh = 400 }
# Guest = host native pixels (ultrawide, 1440p, 4K, 1366x768...).
if ($gw -gt 7680) { $gw = 7680 }
if ($gh -gt 4320) { $gh = 4320 }

Write-Host "Pantalla host: $($bounds.Width)x$($bounds.Height) -> invitado 1:1 ${gw}x${gh}"

$grubAuto = Join-Path $PSScriptRoot "kbuild\grub-auto.cfg"
$grubDir = Join-Path $PSScriptRoot "kbuild"
if (-not (Test-Path -LiteralPath $grubDir)) {
    New-Item -ItemType Directory -Path $grubDir | Out-Null
}
@(
    "set timeout=0"
    "set default=0"
    "insmod multiboot2"
    "insmod iso9660"
    "insmod vbe"
    "insmod vga"
    "insmod video_bochs"
    "insmod all_video"
    "insmod png"
    "set gfxpayload=${gw}x${gh}x32"
    "set color_normal=white/black"
    "background_image -m center /boot/splash.png"
    "menuentry `"CordOS`" {"
    "    insmod multiboot2"
    "    set gfxpayload=${gw}x${gh}x32"
    "    multiboot2 /boot/cordos.bin gfx=${gw}x${gh}"
    "    boot"
    "}"
) | Set-Content -LiteralPath $grubAuto -Encoding ascii

# The Windows and WSL clocks drift by a second or so, so a file just written
# from here looks like it comes from the future to make, which warns on stderr
# and aborts this script. Backdate it so the build stays quiet.
(Get-Item -LiteralPath $grubAuto).LastWriteTime = (Get-Date).AddMinutes(-5)

Write-Host "Reconstruyendo ISO con gfx=${gw}x${gh}..."
& wsl -d Ubuntu -- bash -lc "cd /mnt/d/os && make ARCH=x86_64 GRUBCFG=kbuild/grub-auto.cfg"
if ($LASTEXITCODE -ne 0) {
    Write-Host "Aviso: no pude reconstruir la ISO; uso la existente."
} else {
    $builtIso = Join-Path $OutDir "cordos.iso"
    if (Test-Path -LiteralPath $builtIso) {
        if (-not (Test-Path -LiteralPath $DistDir)) {
            New-Item -ItemType Directory -Path $DistDir | Out-Null
        }
        Copy-Item -Force -LiteralPath $builtIso -Destination $IsoPath
        Write-Host "ISO actualizada: $IsoPath"
    }
}

Write-Host "Ajustando VirtualBox a ${gw}x${gh} 1:1 (VBoxVGA / Bochs VBE, sin zoom)..."
$vram = 128
if (($gw * $gh) -gt (1920 * 1080)) { $vram = 256 }
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--vram", "$vram")
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--memory", "512")
# VBoxSVGA is VMware SVGA; our kernel talks Bochs VBE DISPI. VBoxVGA honors
# virt-width / pitch. SVGA ignored that and packed rows so x=-1 wrapped to
# the other side of the wallpaper (1px L/R hairlines at the bottom).
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--graphicscontroller", "VBoxVGA")
Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "GUI/ScaleFactor", "1")
# Scaled Mode (View -> Scaled) is independent of ScaleFactor. It MUST be
# off: with it on, the 1920x1080 guest is bilinear-filtered down into the
# window, and that downscale invents content-dependent 1px hairlines (the
# "line" that seemed to depend on the onboarding language). The guest
# framebuffer itself is pixel-perfect; the artifact is 100% host scaling.
# Unset the key AND force it false so a prior Host+C toggle cannot linger.
Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "GUI/Scale")
Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "GUI/Scale", "false")
Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "GUI/MaxGuestResolution", "any")
Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "GUI/AutoresizeGuest", "false")
Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "CustomVideoMode1", "${gw}x${gh}x32")
Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "GUI/LastGuestSizeHint", "$gw,$gh")
$full = ($gw -eq [int]$bounds.Width) -and ($gh -eq [int]$bounds.Height)
if ($full) {
    Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "GUI/Fullscreen", "on")
} else {
    Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "GUI/Fullscreen", "off")
    # Width = guest; extra height is title/status only. gw+24 on a 1920
    # host does not fit and VBox scales (same hairline).
    Invoke-VBoxSoft -VArgs @("setextradata", $VmName, "GUI/LastNormalWindowPosition", "40,40,$gw,$($gh + 80)")
}

# Wi-Fi is the primary connection. VirtualBox has no 802.11 NIC, so the
# guest driver talks to a host helper over COM2 (named pipe) and uses
# NAT as the data plane. USB 2.0 is on for a real RTL8187 dongle.
#
# VirtualBox MUST own the pipe (server). If VBox is the client and the
# helper is not running, startvm dies with:
#   NamedPipe#0 ... \\.\pipe\cordos-wlan  (VERR_FILE_NOT_FOUND)
Write-Host "Red: NAT Intel 82540EM (ping) + Wi-Fi host"
Invoke-VBox -VArgs @(
    "modifyvm", $VmName,
    "--nic1", "nat",
    "--nictype1", "82540EM",
    "--cableconnected1", "on"
)
$nicInfo = & $script:VBoxManage showvminfo $VmName --machinereadable
$nic1 = ($nicInfo | Select-String -Pattern '^nic1=').Line
$nicType = ($nicInfo | Select-String -Pattern '^nictype1=').Line
Write-Host "  $nic1  $nicType"
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--usb", "on")
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--usbehci", "on")
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--usb-ohci", "on")
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--usb-ehci", "on")
# ICH AC97 so Ajustes → Probar uses the guest codec, not only the PC speaker.
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--audiocontroller", "ac97")
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--audio-controller", "ac97")
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--audio", "dsound")
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--audio-driver", "dsound")
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--audio-enabled", "on")
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--uart2", "0x2F8", "3")

$wlanHelper = Join-Path $PSScriptRoot "tools\wlan_host.ps1"
$wlanPidFile = Join-Path $PSScriptRoot "out\wlan_host.pid"
if (Test-Path -LiteralPath $wlanPidFile) {
    $oldPid = Get-Content -LiteralPath $wlanPidFile -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($oldPid) {
        Stop-Process -Id $oldPid -Force -ErrorAction SilentlyContinue
    }
    Remove-Item -LiteralPath $wlanPidFile -Force -ErrorAction SilentlyContinue
}
# Release a leftover host-side pipe before VBox creates it as server.
Start-Sleep -Milliseconds 250
Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--uartmode2", "server", "\\.\pipe\cordos-wlan")

Write-Host "Montando ISO: $IsoPath"
Invoke-VBoxSoft -VArgs @("storageattach", $VmName, "--storagectl", "IDE", "--port", "0", "--device", "0", "--type", "dvddrive", "--medium", "emptydrive", "--forceunmount")
Invoke-VBoxSoft -VArgs @("closemedium", "dvd", $IsoPath, "--force")
Invoke-VBox -VArgs @(
    "storageattach", $VmName,
    "--storagectl", "IDE",
    "--port", "0",
    "--device", "0",
    "--type", "dvddrive",
    "--medium", $IsoPath,
    "--forceunmount"
)

Ensure-PersistHdd

Write-Host "Arrancando VirtualBox..."
try {
    Invoke-VBox -VArgs @("startvm", $VmName, "--type", "gui")
} catch {
    Write-Host "Arranque falló. Poweroff + reintento sin UART2..."
    Invoke-VBoxSoft -VArgs @("controlvm", $VmName, "poweroff")
    Start-Sleep -Milliseconds 800
    Invoke-VBoxSoft -VArgs @("modifyvm", $VmName, "--uartmode2", "disconnected")
    Invoke-VBox -VArgs @("startvm", $VmName, "--type", "gui")
}

# Helper connects as client to the pipe VBox just created. Wi-Fi scan
# still works; if the helper is missing the guest just sees no SSIDs.
if (Test-Path -LiteralPath $wlanHelper) {
    $outDir = Join-Path $PSScriptRoot "out"
    if (-not (Test-Path -LiteralPath $outDir)) {
        New-Item -ItemType Directory -Path $outDir | Out-Null
    }
    $proc = Start-Process -FilePath "powershell.exe" -ArgumentList @(
        "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $wlanHelper
    ) -WindowStyle Hidden -PassThru
    if ($proc) {
        $proc.Id | Set-Content -LiteralPath $wlanPidFile -Encoding ASCII
        Write-Host "Radio Wi-Fi del host: pipe cordos-wlan (pid $($proc.Id))"
    }
}
if ($full) {
    Start-Sleep -Milliseconds 800
    Invoke-VBoxSoft -VArgs @("controlvm", $VmName, "setvideomodehint", "$gw", "$gh", "32")
}
Write-Host "Listo. Login: admin / admin"
Write-Host "Invitado ${gw}x${gh} a 1:1 (sin escalar el contenido)."
Write-Host "Captura el raton con clic; Host (Right Ctrl) lo suelta."
Write-Host "Si ves una linea de 1px en los bordes: Host+F (pantalla completa) y View > Scaled Mode apagado."
