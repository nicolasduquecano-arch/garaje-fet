@echo off
rem Monitor serie del Garaje FET (sketch 13_codigo_nuevo).
rem - Muestra cada linea del Arduino con la hora y la guarda en informe\resultados_crudos.txt
rem - Simula el pulsador: cuando el Arduino pide "Escriba P", envia P a los 10 s
rem   (una sola vez; si escribes P tu mismo antes, no la repite).
rem - Tambien puedes escribir P y Enter en esta ventana.
rem Antes: cierra el Monitor serie del Arduino IDE (ocupa el puerto COM3).
rem No hagas clic dentro de la ventana (se pausa); si pasa, presiona Esc.
cd /d "%~dp0.."
powershell -NoExit -ExecutionPolicy Bypass -File "pruebas\monitor_serie.ps1" -Puerto COM3 -Log "informe\resultados_crudos.txt" -Disparo "Escriba P" -Respuesta "P" -Espera 10
