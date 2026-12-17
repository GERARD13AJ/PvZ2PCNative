[CmdletBinding()]
param(
    [ValidateSet('WRITE','IMPORT','STATUS')]
    [string]$Action = 'WRITE',
    [string]$Message = '',
    [string]$Component = 'General',
    [string]$Event = 'NOTE',
    [ValidateSet('TRACE','DEBUG','INFO','WARN','ERROR','FATAL')]
    [string]$Level = 'INFO',
    [string]$InputFile = '',
    [long]$MaxBytes = 5242880
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$logRoot = Join-Path $projectRoot 'REGISTRO_GLOBAL'
$activeLog = Join-Path $logRoot 'PROYECTO_ACTUAL.log'
$utf8 = [System.Text.UTF8Encoding]::new($false)
$sessionId = [guid]::NewGuid().ToString('N')
$maxChunkChars = 7000

if ($MaxBytes -lt 262144) {
    throw 'MaxBytes debe ser al menos 262144 bytes (256 KiB).'
}
New-Item -ItemType Directory -Force -Path $logRoot | Out-Null

$mutex = [System.Threading.Mutex]::new($false, 'Local\PVZ2PCNative_ProjectLog')
$locked = $false
try {
    try {
        $locked = $mutex.WaitOne([TimeSpan]::FromSeconds(20))
    }
    catch [System.Threading.AbandonedMutexException] {
        $locked = $true
    }
    if (-not $locked) {
        throw 'No se pudo obtener el bloqueo del registro global tras 20 segundos.'
    }

    if ($Action -eq 'STATUS') {
        $files = @(Get-ChildItem -LiteralPath $logRoot -File -Filter '*.log' -ErrorAction SilentlyContinue)
        $total = ($files | Measure-Object -Property Length -Sum).Sum
        if ($null -eq $total) { $total = 0 }
        [pscustomobject]@{
            Directory = $logRoot
            ActiveFile = $activeLog
            ActiveBytes = if (Test-Path -LiteralPath $activeLog) { (Get-Item -LiteralPath $activeLog).Length } else { 0 }
            ArchiveCount = @($files | Where-Object { $_.Name -match '^PROYECTO_\d{6}\.log$' }).Count
            LogFileCount = $files.Count
            TotalBytes = [long]$total
            RotationLimitBytes = $MaxBytes
        } | Format-List
        return
    }

    function Write-LogMessage {
        param(
            [Parameter(Mandatory=$true)][AllowEmptyString()][string]$Text,
            [Parameter(Mandatory=$true)][string]$RecordEvent,
            [Parameter(Mandatory=$true)][string]$RecordLevel,
            [Parameter(Mandatory=$true)][string]$RecordComponent
        )

        $chunks = [System.Collections.Generic.List[string]]::new()
        if ($Text.Length -eq 0) {
            $chunks.Add('')
        }
        else {
            for ($offset = 0; $offset -lt $Text.Length; $offset += $maxChunkChars) {
                $count = [Math]::Min($maxChunkChars, $Text.Length - $offset)
                $chunks.Add($Text.Substring($offset, $count))
            }
        }

        for ($part = 0; $part -lt $chunks.Count; $part++) {
            $record = [ordered]@{
                utc = [DateTime]::UtcNow.ToString('o')
                local = [DateTimeOffset]::Now.ToString('o')
                session = $sessionId
                level = $RecordLevel
                component = $RecordComponent
                event = $RecordEvent
                part = $part + 1
                parts = $chunks.Count
                message = $chunks[$part]
            }
            $json = $record | ConvertTo-Json -Depth 5 -Compress
            $bytes = $utf8.GetBytes($json + [Environment]::NewLine)
            if ($bytes.LongLength -ge $MaxBytes) {
                throw 'Una línea de registro supera el límite de tamaño del archivo.'
            }

            if ((Test-Path -LiteralPath $activeLog) -and
                ((Get-Item -LiteralPath $activeLog).Length + $bytes.LongLength -gt $MaxBytes)) {
                $nextNumber = 1
                Get-ChildItem -LiteralPath $logRoot -File -Filter 'PROYECTO_*.log' -ErrorAction SilentlyContinue |
                    ForEach-Object {
                        if ($_.Name -match '^PROYECTO_(\d{6})\.log$') {
                            $number = [int]$Matches[1]
                            if ($number -ge $nextNumber) { $nextNumber = $number + 1 }
                        }
                    }
                $archive = Join-Path $logRoot ('PROYECTO_{0:D6}.log' -f $nextNumber)
                Move-Item -LiteralPath $activeLog -Destination $archive
            }

            $stream = [System.IO.FileStream]::new(
                $activeLog,
                [System.IO.FileMode]::Append,
                [System.IO.FileAccess]::Write,
                [System.IO.FileShare]::Read
            )
            try {
                $stream.Write($bytes, 0, $bytes.Length)
                $stream.Flush($true)
            }
            finally {
                $stream.Dispose()
            }
        }
    }

    if ($Action -eq 'WRITE') {
        Write-LogMessage -Text $Message -RecordEvent $Event -RecordLevel $Level -RecordComponent $Component
    }
    elseif ($Action -eq 'IMPORT') {
        if ([string]::IsNullOrWhiteSpace($InputFile) -or -not (Test-Path -LiteralPath $InputFile -PathType Leaf)) {
            throw "No se encuentra el archivo de entrada indicado: $InputFile"
        }
        $reader = [System.IO.StreamReader]::new($InputFile, $true)
        $lineNumber = 0
        $batchNumber = 0
        $batchLineCount = 0
        $pending = [System.Text.StringBuilder]::new()
        try {
            while (($line = $reader.ReadLine()) -ne $null) {
                $lineNumber++
                if ($pending.Length -gt 0 -and ($pending.Length + $line.Length + 1) -gt $maxChunkChars) {
                    $batchNumber++
                    Write-LogMessage -Text $pending.ToString() -RecordEvent ('OUTPUT_BATCH_{0}' -f $batchNumber) -RecordLevel $Level -RecordComponent $Component
                    [void]$pending.Clear()
                    $batchLineCount = 0
                }
                [void]$pending.AppendLine($line)
                $batchLineCount++
                if ($pending.Length -ge $maxChunkChars) {
                    $batchNumber++
                    Write-LogMessage -Text $pending.ToString() -RecordEvent ('OUTPUT_BATCH_{0}' -f $batchNumber) -RecordLevel $Level -RecordComponent $Component
                    [void]$pending.Clear()
                    $batchLineCount = 0
                }
            }
            if ($pending.Length -gt 0) {
                $batchNumber++
                Write-LogMessage -Text $pending.ToString() -RecordEvent ('OUTPUT_BATCH_{0}' -f $batchNumber) -RecordLevel $Level -RecordComponent $Component
            }
        }
        finally {
            $reader.Dispose()
        }
        Write-LogMessage -Text "Importación completada: $InputFile ($lineNumber líneas, $batchNumber bloques)." -RecordEvent 'OUTPUT_IMPORT_COMPLETE' -RecordLevel 'INFO' -RecordComponent $Component
    }
}
finally {
    if ($locked) { $mutex.ReleaseMutex() }
    $mutex.Dispose()
}
