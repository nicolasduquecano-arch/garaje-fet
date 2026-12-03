# Monitor serie simple (texto) con hora y registro en archivo.
# Sirve para sketches que no envian JSON (por ejemplo 13_codigo_nuevo).
#
# Uso: powershell -ExecutionPolicy Bypass -File pruebas\monitor_serie.ps1 [-Puerto COM3]
#        [-Log informe\resultados_crudos.txt] [-Disparo "Escriba P"] [-Respuesta "P"] [-Espera 10]
# Si llega una linea que contiene -Disparo, a los -Espera segundos envia -Respuesta
# (simula el pulsador) una sola vez; se cancela si se escribe un comando a mano o si la
# prueba ya empezo. Tambien se puede escribir un comando y Enter. Ctrl+C para salir.
# No hacer clic dentro de la ventana (se pausa); si pasa, presionar Esc.
param(
  [string]$Puerto = "COM3",
  [string]$Log = "",
  [string]$Disparo = "",
  [string]$Respuesta = "",
  [double]$Espera = 10
)
function Hora { Get-Date -Format "HH:mm:ss.f" }
function Escribir($texto, $color) {
  Write-Host $texto -ForegroundColor $color
  if ($Log) { Add-Content -Path $Log -Value $texto -Encoding utf8 }
}
$p = New-Object System.IO.Ports.SerialPort $Puerto, 9600
$p.DtrEnable = $true    # como el Monitor serie del IDE: abrir el puerto reinicia la placa
$p.RtsEnable = $false
$p.ReadTimeout = 100
$p.NewLine = "`n"
try { $p.Open() } catch { Write-Host "No se pudo abrir $Puerto (esta abierto el Monitor serie del IDE?)" -ForegroundColor Red; exit 1 }
$host.UI.RawUI.WindowTitle = "Monitor serie $Puerto"
Escribir "`n=== Monitor serie iniciado $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') ===" White
$tDisparo = $null; $teclado = ""
try {
  while ($true) {
    while ([Console]::KeyAvailable) {
      $k = [Console]::ReadKey($true)
      if ($k.Key -eq "Enter") { if ($teclado.Trim()) { Write-Host ""; $p.WriteLine($teclado.Trim()); Escribir "$(Hora)  >> $($teclado.Trim())" Cyan; $tDisparo = $null }; $teclado = "" }
      elseif ($k.Key -eq "Backspace") { if ($teclado.Length) { $teclado = $teclado.Substring(0, $teclado.Length - 1); Write-Host "`b `b" -NoNewline } }
      else { $teclado += $k.KeyChar; Write-Host $k.KeyChar -NoNewline -ForegroundColor Cyan }
    }
    if ($tDisparo -and ((Get-Date) - $tDisparo).TotalSeconds -ge $Espera) {
      $p.WriteLine($Respuesta); Escribir "$(Hora)  >> $Respuesta   (pulsador simulado)" Cyan; $tDisparo = $null
    }
    try { $l = $p.ReadLine().Trim() } catch [System.TimeoutException] { $l = "" }
    if (-not $l) { continue }
    $color = "Gray"
    if ($l -match "NO APROBADA|POSITIV|ALCOHOL") { $color = "Red" }
    elseif ($l -match "APROBADA|NEGATIV|SALIO|DENTRO") { $color = "Green" }
    elseif ($l -match "PUERTA|DETECTADO|prueba|PROMEDIO|MAXIMA") { $color = "Yellow" }
    elseif ($l -match "^Lectura") { $color = "Magenta" }
    elseif ($l -match "^Distancia") { $color = "DarkGray" }
    Escribir "$(Hora)  $l" $color
    # Simular el pulsador UNA vez por cada pedido; nunca repetir tras un rechazo
    if ($Disparo -and $l -like "*$Disparo*") { $tDisparo = Get-Date }
    if ($l -match "Realizando prueba|INICIANDO PRUEBA") { $tDisparo = $null }
  }
} finally { $p.Close() }
