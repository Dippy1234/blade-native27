# Surface hardware survey for Blade Native 27: READ ONLY. It changes nothing, installs nothing and sends nothing anywhere.
# It writes one text file, surface-survey.txt, on the Desktop. Serial numbers, user and network names are left out.
# Run in Windows PowerShell opened "as administrator" (some answers, such as BitLocker and Secure Boot, need it):
#   powershell -ExecutionPolicy Bypass -File surface_survey.ps1
$ErrorActionPreference = 'SilentlyContinue'
$out = Join-Path ([Environment]::GetFolderPath('Desktop')) 'surface-survey.txt'
$lines = New-Object System.Collections.Generic.List[string]
function Say($text) { $lines.Add([string]$text) }
function Part($name) { Say ''; Say "== $name" }

Part 'Machine'
$cs = Get-CimInstance Win32_ComputerSystem
Say "Maker: $($cs.Manufacturer)  Model: $($cs.Model)  Memory: $([math]::Round($cs.TotalPhysicalMemory/1GB,1)) GB"
$bios = Get-CimInstance Win32_BIOS
Say "Firmware: $($bios.SMBIOSBIOSVersion)  Released: $($bios.ReleaseDate)"
$os = Get-CimInstance Win32_OperatingSystem
Say "Windows: $($os.Caption) $($os.Version)"

Part 'Processor'
Get-CimInstance Win32_Processor | ForEach-Object { Say "$($_.Name)  cores $($_.NumberOfCores) threads $($_.NumberOfLogicalProcessors)  id $($_.ProcessorId)" }

Part 'Start-up'
try { Say "Secure Boot on: $(Confirm-SecureBootUEFI)" } catch { Say "Secure Boot: no answer (not run as administrator, or not UEFI)" }
Say "Firmware type: $env:firmware_type"
$bcd = (bcdedit /enum '{current}' 2>$null) -join ' '
if ($bcd -match 'winload\.efi') { Say 'Windows starts through UEFI' }

Part 'Disks and partitions'
Get-Disk | ForEach-Object {
    Say "Disk $($_.Number): $($_.FriendlyName)  $([math]::Round($_.Size/1GB,1)) GB  bus $($_.BusType)  style $($_.PartitionStyle)"
}
Get-Partition | ForEach-Object {
    $free = ''
    if ($_.DriveLetter) {
        $v = Get-Volume -DriveLetter $_.DriveLetter
        if ($v) { $free = "  free $([math]::Round($v.SizeRemaining/1GB,1)) GB  $($v.FileSystem)" }
    }
    Say "  disk $($_.DiskNumber) part $($_.PartitionNumber): $([math]::Round($_.Size/1GB,2)) GB  type $($_.Type)  letter $($_.DriveLetter)$free"
}
Part 'BitLocker / device encryption'
try {
    Get-BitLockerVolume | ForEach-Object { Say "$($_.MountPoint) encryption $($_.VolumeStatus) protection $($_.ProtectionStatus)" }
} catch { Say 'no answer (run as administrator)' }

Part 'Devices (PCI and ACPI hardware ids)'
Get-PnpDevice -PresentOnly | Where-Object { $_.InstanceId -match '^(PCI|ACPI|HID|USB)\\' } | Sort-Object Class, FriendlyName | ForEach-Object {
    $id = ($_.InstanceId -split '\\')[0..1] -join '\'
    Say "$($_.Class) | $($_.FriendlyName) | $id | $($_.Status)"
}

Part 'Graphics'
Get-CimInstance Win32_VideoController | ForEach-Object { Say "$($_.Name)  $($_.PNPDeviceID -replace '\\[^\\]*$','')  driver $($_.DriverVersion)  $($_.CurrentHorizontalResolution)x$($_.CurrentVerticalResolution) $($_.CurrentRefreshRate) Hz" }

Part 'Network adapters (names only, no addresses)'
Get-NetAdapter -IncludeHidden | Where-Object { $_.HardwareInterface } | ForEach-Object { Say "$($_.InterfaceDescription)  $($_.PnPDeviceID -replace '\\[^\\]*$','')" }

$lines | Set-Content -Path $out -Encoding UTF8
Write-Host "Done. Saved: $out"
