# Monitor serie legible del Garaje FET (reemplaza al Monitor serie del IDE).
#
# Muestra el estado del garaje en palabras y, mientras el pulsador fisico no
# funcione, SIMULA el pulsador: cuando el carro lleva -EsperaPrueba segundos
# ESTACIONADO, envia "SIM BOTON LARGO" (= mantener el boton 3 s).
#
# Uso (PowerShell, con el Monitor serie del IDE y el servidor CERRADOS):
#   powershell -ExecutionPolicy Bypass -File pruebas\monitor_garaje.ps1
#   ... -Puerto COM3 -EsperaPrueba 5 -SinAutoPrueba -Log informe\resultados_crudos.txt
#
# En la ventana se puede escribir un comando y Enter (REINICIAR, MODO BLOQUEO,
# SIM BOTON LARGO, ...). Ctrl+C para salir.
param(
  [string]$Puerto = "COM3",
  [double]$EsperaPrueba = 5,
  [switch]$SinAutoPrueba,
  [string]$Log = ""
)

$NOMBRES = @{
  CALENTANDO   = "CALENTANDO EL SENSOR"
  VACIO        = "GARAJE VACIO (puerta cerrada)"
  ENTRANDO     = "ENTRANDO (puerta abierta)"
  ESTACIONADO  = "ESTACIONADO (esperando la prueba)"
  MIDIENDO     = "MIDIENDO ALCOHOL (soplar)"
  CUENTA       = "PRUEBA NEGATIVA - cuenta para abrir"
  ESPERA_DUENO = "PRUEBA NEGATIVA - esperando al dueno"
  RETENIDO     = "RETENIDO"
  EMERGENCIA   = "EMERGENCIA"
  DENEGADO     = "ALCOHOL DETECTADO - salida denegada"
  SALIENDO     = "SALIENDO (puerta abierta)"
  CERRANDO     = "CERRANDO LA PUERTA"
}
$COLORES = @{
  VACIO = "Gray"; ESTACIONADO = "Cyan"; ENTRANDO = "Green"; SALIENDO = "Green"
  MIDIENDO = "Magenta"; CUENTA = "Yellow"; ESPERA_DUENO = "Yellow"; CERRANDO = "DarkCyan"
  DENEGADO = "Red"; EMERGENCIA = "Red"; RETENIDO = "DarkYellow"; CALENTANDO = "DarkGray"
}

function Escribir-Log($texto) {
  if ($Log) { Add-Content -Path $Log -Value $texto -Encoding utf8 }
}
function Hora { Get-Date -Format "HH:mm:ss.f" }

$p = New-Object System.IO.Ports.SerialPort $Puerto, 9600
$p.DtrEnable = $false   # abrir el puerto NO reinicia el Arduino
$p.RtsEnable = $false
$p.ReadTimeout = 100
$p.NewLine = "`n"
try { $p.Open() } catch {
  Write-Host "No se pudo abrir $Puerto. Cierra el Monitor serie del IDE o el servidor." -ForegroundColor Red
  exit 1
}

$host.UI.RawUI.WindowTitle = "Monitor Garaje FET - $Puerto"
Write-Host "Monitor del Garaje FET en $Puerto. Escribe un comando y Enter para enviarlo; Ctrl+C para salir." -ForegroundColor White
if (-not $SinAutoPrueba) { Write-Host "Pulsador simulado: SIM BOTON LARGO a los $EsperaPrueba s de quedar ESTACIONADO." -ForegroundColor White }
Escribir-Log "`n=== Monitor iniciado $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') ==="

function Enviar($cmd) {
  $p.WriteLine($cmd)
  $l = "$(Hora)  >> $cmd"
  Write-Host $l -ForegroundColor White
  Escribir-Log $l
}

$etiquetaAnterior = ""
$tEstacionado = $null
$pruebaEnviada = $false
$teclado = ""
$ciclo = 0

try {
  while ($true) {
    # --- comandos escritos a mano ---
    while ([Console]::KeyAvailable) {
      $k = [Console]::ReadKey($true)
      if ($k.Key -eq "Enter") {
        if ($teclado.Trim()) { Write-Host ""; Enviar $teclado.Trim().ToUpper() }
        $teclado = ""
      } elseif ($k.Key -eq "Backspace") {
        if ($teclado.Length) { $teclado = $teclado.Substring(0, $teclado.Length - 1); Write-Host "`b `b" -NoNewline }
      } else { $teclado += $k.KeyChar; Write-Host $k.KeyChar -NoNewline -ForegroundColor White }
    }

    try { $linea = $p.ReadLine().Trim() } catch [System.TimeoutException] { $linea = "" }

    # --- pulsador simulado ---
    if (-not $SinAutoPrueba -and $tEstacionado -and -not $pruebaEnviada -and
        ((Get-Date) - $tEstacionado).TotalSeconds -ge $EsperaPrueba) {
      $ciclo++
      Write-Host "$(Hora)  ** Ciclo $ciclo : pulsador simulado, prueba con el MQ-2 REAL **" -ForegroundColor White
      Enviar "SIM BOTON LARGO"
      $pruebaEnviada = $true
    }


    if (-not $linea) { continue }
    Escribir-Log "$(Hora)  $linea"

    if ($linea -like "OK *" -or $linea -like "ERR *") {
      Write-Host "$(Hora)  $linea" -ForegroundColor $(if ($linea -like "OK *") { "DarkGreen" } else { "Red" })
      continue
    }
    if ($linea.StartsWith("RESULTADO")) {
      Write-Host ""
      Write-Host "$(Hora)  ##### $linea #####" -ForegroundColor $(if ($linea -like "*POSITIVO*") { "Red" } else { "Green" })
      continue
    }
    if (-not $linea.StartsWith("{")) { continue }
    try { $d = $linea | ConvertFrom-Json } catch { continue }   # linea cortada

    $e = $d.estado
    $etiqueta = $NOMBRES[$e]
    if (-not $etiqueta) { $etiqueta = $e }
    if ($e -eq "SALIENDO" -and $d.salio -eq 1) { $etiqueta = "GARAJE VACIO (puerta abierta, se cierra sola)" }

    # Cambio de estado: titulo grande
    if ($etiqueta -ne $etiquetaAnterior) {
      $color = $COLORES[$e]; if (-not $color) { $color = "White" }
      if ($e -eq "SALIENDO" -and $d.salio -eq 1) { $color = "Gray" }
      Write-Host ""
      Write-Host ("$(Hora)  ===== {0} =====" -f $etiqueta) -ForegroundColor $color
      $etiquetaAnterior = $etiqueta
      if ($e -eq "ESTACIONADO") { $tEstacionado = Get-Date; $pruebaEnviada = $false } else { $tEstacionado = $null }
    }
    if ($d.evento) {
      Write-Host "$(Hora)  >>> EVENTO: $($d.evento)" -ForegroundColor $(if ($d.evento -eq "PRUEBA_POSITIVA" -or $d.evento -eq "EMERGENCIA") { "Red" } else { "Yellow" })
    }

    # Linea de datos
    $dist = if ($d.distancia -gt 0) { "{0,6:N1} cm" -f $d.distancia } else { "sin eco  " }
    $prom = if ($d.promedio -ge 0) { "+$($d.promedio)" } else { "-" }
    $med = if ($e -eq "MIDIENDO") { "  ref $($d.referencia)  max $($d.maximo)" } else { "" }
    $rest = if ($d.restante -gt 0) { "  quedan $($d.restante) s" } else { "" }
    $sim = if ($d.sim) { "  [SIM]" } else { "" }
    Write-Host ("$(Hora)    puerta {0,-8} distancia {1}  MQ-2 {2,4}{7}  ultima subida {3} (delta {4}){5}{6}" -f `
      $d.puerta, $dist, $d.alcohol, $prom, $d.umbral, $rest, $sim, $med) -ForegroundColor DarkGray
  }
} finally {
  $p.Close()
  Write-Host "Puerto $Puerto cerrado." -ForegroundColor White
}
