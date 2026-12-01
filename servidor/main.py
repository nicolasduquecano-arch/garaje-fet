"""
Servidor del Garaje FET.

Hace de puente entre el Arduino (USB serial) y el celular del dueño (WiFi):
  - Un hilo lee sin parar las líneas que manda el Arduino y guarda el último
    estado y un historial de eventos.
  - FastAPI expone la página web y la API que usa la página.

IMPORTANTE: el servidor NO toma decisiones de seguridad. Solo reenvía al
Arduino las órdenes que el dueño da desde la página; el Arduino decide si
las acepta ("OK ...") o las rechaza ("ERR ...").

Arranque:  iniciar.bat   (o:  .venv\\Scripts\\python.exe main.py)
"""

import json
import queue
import socket
import threading
import time
from collections import deque
from contextlib import asynccontextmanager
from datetime import datetime
from pathlib import Path
from typing import Literal

import serial
import serial.tools.list_ports
import uvicorn
from fastapi import FastAPI, HTTPException
from fastapi.responses import FileResponse
from pydantic import BaseModel

CARPETA = Path(__file__).resolve().parent
ARCHIVO_CONFIG = CARPETA / "config.json"
ARCHIVO_HISTORIAL = CARPETA / "historial.json"
PAGINA = CARPETA / "static" / "index.html"

# Valores por defecto; config.json puede cambiar cualquiera de ellos.
CONFIG = {
    "puerto_serial": "auto",   # "auto" o, por ejemplo, "COM3"
    "baudios": 9600,
    "host": "0.0.0.0",         # 0.0.0.0 = aceptar conexiones desde la red WiFi
    "puerto_web": 8000,
    "guardar_historial": True, # también guardar el historial en historial.json
    "max_historial": 300,
}
if ARCHIVO_CONFIG.exists():
    CONFIG.update(json.loads(ARCHIVO_CONFIG.read_text(encoding="utf-8")))

# Fabricantes de placas Arduino y de los chips USB-serial más comunes.
VID_ARDUINO = {0x2341, 0x2A03, 0x1A86, 0x0403, 0x10C4}

SEGUNDOS_SIN_DATOS = 3  # sin JSON durante este tiempo = "sin datos"


def ahora_texto():
    return datetime.now().strftime("%Y-%m-%d %H:%M:%S")


class ConexionArduino:
    """Maneja el puerto serial: conexión, reconexión, lectura y comandos."""

    def __init__(self):
        self.ser = None
        self.puerto = None
        self.estado = None              # último JSON recibido (dict)
        self.t_estado = 0.0             # cuándo llegó
        self.respuestas = queue.Queue() # líneas "OK ..." / "ERR ..."
        self.candado_comandos = threading.Lock()  # un comando a la vez
        self.candado_datos = threading.Lock()
        self.historial = deque(maxlen=CONFIG["max_historial"])
        self.siguiente_id = 1
        self.ultimo_evento = None
        self.modo_deseado = None        # último modo elegido por el dueño
        self.t_reenvio_modo = 0.0
        self._cargar_historial()

    # ---------------- historial ----------------
    def _cargar_historial(self):
        if not (CONFIG["guardar_historial"] and ARCHIVO_HISTORIAL.exists()):
            return
        try:
            datos = json.loads(ARCHIVO_HISTORIAL.read_text(encoding="utf-8"))
            for item in datos[-CONFIG["max_historial"]:]:
                self.historial.append(item)
            if self.historial:
                self.siguiente_id = max(i["id"] for i in self.historial) + 1
        except (ValueError, KeyError, TypeError):
            print("Aviso: historial.json dañado; se empieza un historial nuevo.")

    def _guardar_historial(self):
        if not CONFIG["guardar_historial"]:
            return
        try:
            ARCHIVO_HISTORIAL.write_text(
                json.dumps(list(self.historial), ensure_ascii=False, indent=1),
                encoding="utf-8",
            )
        except OSError as e:
            print(f"Aviso: no se pudo guardar historial.json ({e})")

    def agregar_historial(self, tipo, detalle, **extra):
        with self.candado_datos:
            item = {"id": self.siguiente_id, "hora": ahora_texto(), "tipo": tipo,
                    "detalle": detalle, **extra}
            self.siguiente_id += 1
            self.historial.append(item)
            if tipo == "evento":
                self.ultimo_evento = item
            self._guardar_historial()
        return item

    # ---------------- conexión ----------------
    def buscar_puerto(self):
        if CONFIG["puerto_serial"] != "auto":
            return CONFIG["puerto_serial"]
        for p in serial.tools.list_ports.comports():
            if p.vid in VID_ARDUINO or "arduino" in (p.description or "").lower():
                return p.device
        return None

    def conectar(self):
        puerto = self.buscar_puerto()
        if puerto is None:
            return False
        s = serial.Serial()
        s.port = puerto
        s.baudrate = CONFIG["baudios"]
        s.timeout = 1
        # DTR y RTS apagados: así abrir el puerto NO reinicia el Arduino
        # (no pierde el modo ni vuelve a calentar el MQ-2).
        s.dtr = False
        s.rts = False
        s.open()
        self.ser = s
        self.puerto = puerto
        print(f"[serial] Conectado al Arduino en {puerto}")
        self.agregar_historial("sistema", f"Arduino conectado en {puerto}")
        return True

    def desconectar(self, motivo):
        if self.ser is not None:
            try:
                self.ser.close()
            except serial.SerialException:
                pass
            print(f"[serial] Desconectado: {motivo}")
            self.agregar_historial("sistema", "Arduino desconectado")
        self.ser = None
        self.puerto = None

    @property
    def conectado(self):
        return self.ser is not None

    # ---------------- hilo de lectura ----------------
    def hilo_lectura(self):
        """Corre para siempre: conecta, lee líneas y reconecta si se cae."""
        avisado = False
        while True:
            if not self.conectado:
                try:
                    if self.conectar():
                        avisado = False
                    else:
                        if not avisado:
                            print("[serial] Buscando el Arduino... (conecta el cable USB)")
                            avisado = True
                        time.sleep(2)
                        continue
                except serial.SerialException as e:
                    if not avisado:
                        print(f"[serial] No se pudo abrir el puerto: {e}")
                        avisado = True
                    time.sleep(2)
                    continue
            try:
                crudo = self.ser.readline()
            except (serial.SerialException, OSError) as e:
                self.desconectar(e)
                time.sleep(1)
                continue
            if crudo:
                self.procesar_linea(crudo.decode("utf-8", errors="replace").strip())

    def procesar_linea(self, linea):
        if linea.startswith("{"):
            try:
                datos = json.loads(linea)
            except ValueError:
                return  # línea cortada (por ejemplo, al conectar): se ignora
            anterior = self.estado
            with self.candado_datos:
                self.estado = datos
                self.t_estado = time.time()
            if anterior is None or anterior.get("estado") != datos.get("estado"):
                self.agregar_historial("estado", datos.get("estado"),
                                       modo=datos.get("modo"))
            if "evento" in datos:
                self.agregar_historial("evento", datos["evento"],
                                       estado=datos.get("estado"),
                                       promedio=datos.get("promedio"),
                                       umbral=datos.get("umbral"))
                print(f"[evento] {datos['evento']}  (estado {datos.get('estado')})")
            self._revisar_modo(datos)
        elif linea.startswith("OK ") or linea.startswith("ERR "):
            self.respuestas.put(linea)

    def _revisar_modo(self, datos):
        """Si el Arduino se reinició y perdió el modo, se lo vuelve a enviar."""
        if (self.modo_deseado and datos.get("modo") != self.modo_deseado
                and time.time() - self.t_reenvio_modo > 3
                and not self.candado_comandos.locked()):
            self.t_reenvio_modo = time.time()
            try:
                self.ser.write(f"MODO {self.modo_deseado}\n".encode())
                print(f"[serial] Reenviando el modo {self.modo_deseado}")
            except (serial.SerialException, OSError):
                pass

    # ---------------- comandos ----------------
    def enviar(self, comando, espera=2.0):
        """Envía un comando y espera "OK <comando>" o "ERR <comando>".
        Devuelve True (aceptado) o False (rechazado por el Arduino)."""
        if not self.conectado:
            raise HTTPException(503, "El Arduino no está conectado al PC.")
        with self.candado_comandos:
            while not self.respuestas.empty():   # descartar respuestas viejas
                self.respuestas.get_nowait()
            try:
                self.ser.write((comando + "\n").encode())
            except (serial.SerialException, OSError):
                raise HTTPException(503, "Se perdió la conexión con el Arduino.")
            limite = time.time() + espera
            while time.time() < limite:
                try:
                    r = self.respuestas.get(timeout=max(0.05, limite - time.time()))
                except queue.Empty:
                    break
                if r == f"OK {comando}":
                    return True
                if r == f"ERR {comando}":
                    return False
        raise HTTPException(504, "El Arduino no respondió al comando.")

    def resumen(self):
        with self.candado_datos:
            hace = round(time.time() - self.t_estado, 1) if self.estado else None
            return {
                "conectado": self.conectado,
                "puerto": self.puerto,
                "sin_datos": hace is None or hace > SEGUNDOS_SIN_DATOS,
                "hace_s": hace,
                "arduino": self.estado,
                "ultimo_evento": self.ultimo_evento,
            }


arduino = ConexionArduino()


def ejecutar(comando, descripcion):
    """Envía una orden del dueño, la anota en el historial y responde a la página."""
    aceptado = arduino.enviar(comando)
    arduino.agregar_historial("orden", descripcion,
                              resultado="aceptada" if aceptado else "rechazada")
    if not aceptado:
        estado = (arduino.estado or {}).get("estado", "?")
        raise HTTPException(409, f"El Arduino rechazó la orden en el estado {estado}.")
    return {"ok": True, "comando": comando}


# =====================================================================
# API WEB
# =====================================================================
@asynccontextmanager
async def ciclo_de_vida(app):
    threading.Thread(target=arduino.hilo_lectura, daemon=True).start()
    yield


app = FastAPI(title="Garaje FET", lifespan=ciclo_de_vida)


class CuerpoModo(BaseModel):
    modo: Literal["AUTOMATICO", "SUPERVISADO", "BLOQUEO"]


@app.get("/")
def pagina():
    return FileResponse(PAGINA)


@app.get("/api/estado")
def api_estado():
    return arduino.resumen()


@app.get("/api/historial")
def api_historial():
    with arduino.candado_datos:
        return list(reversed(arduino.historial))   # lo más reciente primero


@app.post("/api/modo")
def api_modo(cuerpo: CuerpoModo):
    respuesta = ejecutar(f"MODO {cuerpo.modo}", f"Cambiar a modo {cuerpo.modo}")
    arduino.modo_deseado = cuerpo.modo
    return respuesta


@app.post("/api/permitir")
def api_permitir():
    return ejecutar("PERMITIR", "Permitir la salida")


@app.post("/api/bloquear")
def api_bloquear():
    return ejecutar("BLOQUEAR", "Bloquear la salida")


@app.post("/api/abrir-entrada")
def api_abrir_entrada():
    return ejecutar("ABRIR_ENTRADA", "Abrir la entrada")


@app.post("/api/reiniciar")
def api_reiniciar():
    return ejecutar("REINICIAR", "Reiniciar")


# =====================================================================
# ARRANQUE
# =====================================================================
def ips_locales():
    """IPs del PC en la red local (para abrir la página desde el celular)."""
    ips = set()
    try:
        # Truco: "conectar" un socket UDP no envía nada, pero dice qué
        # interfaz de red usaría el PC.
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.connect(("10.255.255.255", 1))
            ips.add(s.getsockname()[0])
    except OSError:
        pass
    try:
        for ip in socket.gethostbyname_ex(socket.gethostname())[2]:
            if not ip.startswith("127."):
                ips.add(ip)
    except OSError:
        pass
    return sorted(ips)


if __name__ == "__main__":
    puerto = CONFIG["puerto_web"]
    print("=" * 60)
    print(" GARAJE FET - servidor")
    print("=" * 60)
    print(f" En este PC:   http://localhost:{puerto}")
    for ip in ips_locales():
        print(f" En el celular (misma red WiFi):   http://{ip}:{puerto}")
    print(" Para detener el servidor: Ctrl + C")
    print("=" * 60)
    uvicorn.run(app, host=CONFIG["host"], port=puerto, log_level="warning")
