# Pokrece stress test i typeperf-om na 1 s belezi brojace u CSV.
# Primer (posle Release x64 builda): .\brojaci.ps1 -Test stres_ -Csv stres2.csv -Uzoraka 55
# typeperf ovde uzima uzorak na ~2 s; racunaju se samo uzorci dok Server postoji.
param([string]$Test = 'stres_', [string]$Csv = 'stres2.csv', [int]$Uzoraka = 28)
$exe = Join-Path $PSScriptRoot '..\..\x64\Release\UnitTests.exe'
$out = Join-Path $PSScriptRoot $Csv
$counters = '\Processor(_Total)\% Processor Time',
    '\Process(Server)\% Processor Time',
    '\Process(Server)\Private Bytes',
    '\Process(Server)\Thread Count',
    '\Process(Server)\Handle Count',
    '\Thread(Server/*)\Context Switches/sec',
    '\System\Context Switches/sec',
    '\Network Interface(*)\Bytes Total/sec'
$run = Start-Process $exe $Test -PassThru -NoNewWindow
Start-Sleep 2   # typeperf razresava Server instance tek kad proces postoji
typeperf $counters -si 1 -sc $Uzoraka -o $out -y | Out-Null
$run.WaitForExit()

$rows = Import-Csv $out
$memory = $rows[0].PSObject.Properties.Name | Where-Object { $_ -like '*private bytes' }
$rows = @($rows | Where-Object { "$($_.$memory)".Trim() -ne '' })
$names = $rows[0].PSObject.Properties.Name
$groups = [ordered]@{
    'CPU ukupno %'        = '*processor(_total)*'
    'CPU Server %'        = '*process(server)\% processor*'
    'Private Bytes'       = '*private bytes'
    'Niti'                = '*thread count'
    'Handle'              = '*handle count'
    'Context sw/s Server' = '*thread(server*'
    'Context sw/s sistem' = '*system\context*'
    'Mreza B/s'           = '*network interface*'
}
$groups.GetEnumerator() | ForEach-Object {
    $pattern = $_.Value
    $columns = @($names | Where-Object { $_ -like $pattern -and $_ -notlike '*thread(server/_total*' })
    $values = foreach ($row in $rows) {
        $sum = 0.0; $any = $false
        foreach ($c in $columns) {
            $v = 0.0
            if ([double]::TryParse($row.$c, [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$v)) { $sum += $v; $any = $true }
        }
        if ($any) { $sum }
    }
    $m = $values | Measure-Object -Minimum -Average -Maximum
    [pscustomobject]@{ Brojac = $_.Key; Min = [math]::Round($m.Minimum, 1); Prosek = [math]::Round($m.Average, 1); Max = [math]::Round($m.Maximum, 1); Uzoraka = $m.Count }
} | Format-Table -AutoSize
