#!/usr/bin/env python3
"""
Ponte USB de bancada: conecta Arduino Uno (/dev/ttyACM0 @ 38400)
ao ESP32 (/dev/ttyACM1 @ 115200) sem precisar de fios entre as placas,
e opcionalmente serve o Dashboard Web em http://localhost:8080.

Exemplos:
  python3 camara-termica-iot/tools/usb_bridge.py --wifi "MinhaRede" "MinhaSenha"
  python3 camara-termica-iot/tools/usb_bridge.py
"""

import argparse
import functools
import http.server
import pathlib
import sys
import threading
import time
import serial


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, format, *args):  # noqa: A002
        return


def start_web_server(web_dir: pathlib.Path, port: int) -> http.server.ThreadingHTTPServer:
    handler = functools.partial(QuietHandler, directory=str(web_dir))
    server = http.server.ThreadingHTTPServer(("127.0.0.1", port), handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def checksum_ok(line: str) -> bool:
    if "*" not in line:
        return True
    payload, _, hex_cs = line.rpartition("*")
    if len(hex_cs) != 2:
        return False
    try:
        expected = int(hex_cs, 16)
    except ValueError:
        return False
    cs = 0
    for b in payload.encode("ascii", errors="ignore"):
        cs ^= b
    return cs == expected


def atmega_to_esp(
    ser_avr: serial.Serial,
    ser_esp: serial.Serial,
    stop_evt: threading.Event,
    verbose: bool,
) -> None:
    last_print = 0.0
    bad_streak = 0
    warned_8u2 = False
    while not stop_evt.is_set():
        try:
            raw = ser_avr.readline()
            if not raw:
                continue
            line = raw.decode("ascii", errors="ignore").strip()
            if not line:
                continue
            if line.startswith(("T,", "ACK,", "ERR,")) and checksum_ok(line):
                bad_streak = 0
                warned_8u2 = False
                ser_esp.write((line + "\n").encode("ascii"))
                now = time.monotonic()
                if line.startswith("T,"):
                    if verbose or (now - last_print) >= 2.0:
                        last_print = now
                        f = line.split("*")[0].split(",")
                        if len(f) >= 18:
                            warn = int(f[16]) if f[16].isdigit() else 0
                            avisos = [a for b, a in ((1, "LM35_1_FALHOU"), (2, "LM35_2_FALHOU"),
                                                     (4, "LM35_DIVERG"), (8, "COOLER_PARADO"))
                                      if warn & b]
                            print(
                                f"[AVR->ESP] T={f[1]}C (LM35 1={f[14]} 2={f[15]}) SP={f[2]}C E={f[3]} "
                                f"P={f[4]} I={f[5]} D={f[6]} "
                                f"Cooler={f[7]}% ({f[17]} rpm) Door={f[8]} "
                                f"(Kp={f[9]} Ki={f[10]} Kd={f[11]} Sim={f[12]})"
                                + (f" FAULT={f[13]}" if f[13] != "0" else "")
                                + (" AVISO=" + ",".join(avisos) if avisos else ""),
                                flush=True,
                            )
                else:
                    print(f"[AVR->ESP] {line}", flush=True)
            else:
                bad_streak += 1
                if bad_streak >= 3 and not warned_8u2:
                    warned_8u2 = True
                    print(
                        "[AVISO] Frames corrompidos vindos do Uno (bug do ATmega8U2 rev 0.01 apos tempo ocioso). "
                        "Desplugue e replugue o cabo USB do Arduino Uno.",
                        file=sys.stderr,
                        flush=True,
                    )
        except Exception as exc:
            if not stop_evt.is_set():
                print(f"[ERRO AVR] {exc}", file=sys.stderr, flush=True)
                time.sleep(0.5)


def esp_to_atmega(ser_esp: serial.Serial, ser_avr: serial.Serial, stop_evt: threading.Event) -> None:
    while not stop_evt.is_set():
        try:
            raw = ser_esp.readline()
            if not raw:
                continue
            line = raw.decode("utf-8", errors="ignore").strip()
            if not line:
                continue
            if line.startswith("ATMEGA_TX:"):
                frame = line[len("ATMEGA_TX:"):]
                ser_avr.write((frame + "\n").encode("ascii"))
                print(f"[ESP->AVR] {frame}", flush=True)
            else:
                print(f"[ESP32]    {line}", flush=True)
        except Exception as exc:
            if not stop_evt.is_set():
                print(f"[ERRO ESP] {exc}", file=sys.stderr, flush=True)
                time.sleep(0.5)


def main() -> int:
    parser = argparse.ArgumentParser(description="Ponte USB ATmega328P <-> ESP32 + Dashboard Web")
    parser.add_argument("--avr", default="/dev/ttyACM0", help="Porta serial do Arduino Uno")
    parser.add_argument("--esp", default="/dev/ttyACM1", help="Porta serial do ESP32")
    parser.add_argument("--avr-baud", type=int, default=38400)
    parser.add_argument("--esp-baud", type=int, default=115200)
    parser.add_argument("--wifi", nargs=2, metavar=("SSID", "SENHA"), help="Configura Wi-Fi no ESP32 ao iniciar")
    parser.add_argument("--http-port", type=int, default=8080, help="Porta HTTP do Dashboard Web (0 desativa)")
    parser.add_argument("--verbose", action="store_true", help="Mostra todos os frames de telemetria (2 Hz)")
    args = parser.parse_args()

    web_server = None
    web_dir = pathlib.Path(__file__).resolve().parent.parent / "docs"
    if args.http_port > 0 and web_dir.is_dir():
        try:
            web_server = start_web_server(web_dir, args.http_port)
            print(f"Dashboard Web: http://localhost:{args.http_port}")
        except OSError as exc:
            print(f"[AVISO] Não foi possível abrir HTTP na porta {args.http_port}: {exc}")

    print(f"Abrindo ATmega ({args.avr} @ {args.avr_baud}) e ESP32 ({args.esp} @ {args.esp_baud})...")
    ser_avr = serial.Serial(args.avr, args.avr_baud, timeout=0.5)
    ser_esp = serial.Serial(args.esp, args.esp_baud, timeout=0.5)
    time.sleep(2.0)
    ser_avr.reset_input_buffer()
    ser_esp.reset_input_buffer()

    stop_evt = threading.Event()
    t1 = threading.Thread(target=atmega_to_esp, args=(ser_avr, ser_esp, stop_evt, args.verbose), daemon=True)
    t2 = threading.Thread(target=esp_to_atmega, args=(ser_esp, ser_avr, stop_evt), daemon=True)
    t1.start()
    t2.start()

    if args.wifi:
        ssid, pwd = args.wifi
        print(f"[CFG] Enviando credenciais Wi-Fi para o ESP32 (SSID: {ssid})...", flush=True)
        ser_esp.write(f"WIFI,{ssid},{pwd}\n".encode("utf-8"))
        time.sleep(0.3)
    else:
        ser_esp.write(b"STATUS\n")

    print("Ponte ativa! Ctrl+C para sair.", flush=True)
    try:
        for line in sys.stdin:
            cmd = line.strip()
            if cmd:
                ser_esp.write((cmd + "\n").encode("utf-8"))
    except KeyboardInterrupt:
        pass
    finally:
        stop_evt.set()
        if web_server:
            web_server.shutdown()
        ser_avr.close()
        ser_esp.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
