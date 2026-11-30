<#
  PC Remote Power - serial agent (Windows)

  Listens on a COM port for commands from the ESP32
  and runs them on this PC.
  Works with the ESP32's own USB port (ESP32-C3 Super Mini) or an RS232 module.

  Protocol (one line each, 9600 8N1):
     ESP32 -> PC : CMD:PING | CMD:SHUTDOWN | CMD:RESTART | CMD:SLEEP | CMD:HIBERNATE | CMD:LOCK
     PC -> ESP32 : PONG     | OK:<command>

  Usage:
     powershell -ExecutionPolicy Bypass -File pc-serial-agent.ps1 -Port COM1
  See README.md for running it automatically at startup.
#>
param(
    [string]$Port = "COM1",
    [int]$Baud = 9600
)

Add-Type -AssemblyName System.Windows.Forms

function Write-Log($msg) {
    $line = "{0:yyyy-MM-dd HH:mm:ss}  {1}" -f (Get-Date), $msg
    Write-Host $line
    Add-Content -Path (Join-Path $PSScriptRoot "pc-serial-agent.log") -Value $line
}

function Invoke-PcCommand([string]$cmd) {
    switch ($cmd) {
        "SHUTDOWN"  { Start-Process shutdown.exe -ArgumentList "/s /t 5 /c `"Remote shutdown from phone`"" }
        "RESTART"   { Start-Process shutdown.exe -ArgumentList "/r /t 5 /c `"Remote restart from phone`"" }
        "SLEEP"     { [System.Windows.Forms.Application]::SetSuspendState([System.Windows.Forms.PowerState]::Suspend, $false, $false) | Out-Null }
        "HIBERNATE" { [System.Windows.Forms.Application]::SetSuspendState([System.Windows.Forms.PowerState]::Hibernate, $false, $false) | Out-Null }
        "LOCK"      { Start-Process rundll32.exe -ArgumentList "user32.dll,LockWorkStation" }
    }
}

$known = @("SHUTDOWN", "RESTART", "SLEEP", "HIBERNATE", "LOCK")

while ($true) {
    $sp = $null
    try {
        $sp = New-Object System.IO.Ports.SerialPort $Port, $Baud, "None", 8, "One"
        $sp.NewLine = "`n"
        $sp.ReadTimeout = 2000
        # Keep DTR/RTS low: on ESP32 native USB these lines can reset the chip.
        $sp.DtrEnable = $false
        $sp.RtsEnable = $false
        $sp.Open()
        Write-Log "Listening on $Port @ $Baud"

        while ($true) {
            try { $line = $sp.ReadLine().Trim() } catch [System.TimeoutException] { continue }
            if (-not $line.StartsWith("CMD:")) { continue }
            $cmd = $line.Substring(4).ToUpper()

            if ($cmd -eq "PING") { $sp.WriteLine("PONG"); continue }

            if ($known -contains $cmd) {
                Write-Log "Command: $cmd"
                $sp.WriteLine("OK:$cmd")   # answer first, then act
                Start-Sleep -Milliseconds 300
                Invoke-PcCommand $cmd
            } else {
                Write-Log "Unknown command: $cmd"
                $sp.WriteLine("ERR:$cmd")
            }
        }
    } catch {
        Write-Log "Serial error: $($_.Exception.Message). Retrying in 5 s..."
        if ($sp -and $sp.IsOpen) { $sp.Close() }
        Start-Sleep -Seconds 5
    }
}
