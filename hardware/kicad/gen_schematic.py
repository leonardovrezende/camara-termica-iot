#!/usr/bin/env python3
"""Gera o esquemático oficial KiCad 10 (camara-termica.kicad_sch) usando os
símbolos oficiais instalados em /usr/share/kicad/symbols/.

Uso:
    python3 hardware/kicad/gen_schematic.py
    kicad-cli sch erc --exit-code-violations hardware/kicad/camara-termica.kicad_sch
    kicad-cli sch export pdf -o hardware/kicad/esquematico.pdf hardware/kicad/camara-termica.kicad_sch
    kicad-cli sch export svg -o hardware/kicad/ hardware/kicad/camara-termica.kicad_sch
    kicad-cli sch export bom -o hardware/kicad/bom.csv hardware/kicad/camara-termica.kicad_sch
"""

import math
import pathlib
import re
import uuid

SYM_DIR = pathlib.Path("/usr/share/kicad/symbols")
ROOT_UUID = "a1000000-0000-4000-8000-000000000001"
PROJ_NAME = "camara-termica"

_uid_seq = 0


def uid() -> str:
    global _uid_seq
    _uid_seq += 1
    return str(uuid.uuid5(uuid.NAMESPACE_DNS, f"camara-termica-kicad-{_uid_seq}"))


def snap(v: float) -> float:
    return round(v, 2)


def extract_symbol_block(lib: str, name: str) -> str:
    txt = (SYM_DIR / f"{lib}.kicad_sym").read_text(encoding="utf-8")
    marker = f'\t(symbol "{name}"'
    idx = txt.find(marker)
    if idx < 0:
        raise ValueError(f"Symbol {lib}:{name} not found")
    depth = 0
    i = idx + 1
    while i < len(txt):
        if txt[i] == "(":
            depth += 1
        elif txt[i] == ")":
            depth -= 1
            if depth == 0:
                return txt[idx + 1 : i + 1]
        i += 1
    raise RuntimeError(f"Unclosed symbol {lib}:{name}")


def flatten_symbol(lib: str, name: str) -> str:
    """Extrai o símbolo da biblioteca oficial e resolve (extends ...) se houver."""
    block = extract_symbol_block(lib, name)
    m = re.search(r'\(extends "([^"]+)"\)', block)
    if m:
        parent_name = m.group(1)
        parent = extract_symbol_block(lib, parent_name)
        # Reaproveita geometria/pinos do pai renomeando para lib:name
        parent = parent.replace(f'(symbol "{parent_name}"', f'(symbol "{lib}:{name}"', 1)
        parent = re.sub(
            rf'\(symbol "{re.escape(parent_name)}_(\d+_\d+)"',
            rf'(symbol "{name}_\1"',
            parent,
        )
        return parent
    return block.replace(f'(symbol "{name}"', f'(symbol "{lib}:{name}"', 1)


def parse_pins(sym_block: str) -> dict[str, tuple[float, float, float]]:
    """Retorna {pin_num: (x, y, angle)} no sistema local do símbolo."""
    pins = {}
    for m in re.finditer(
        r'\(pin\s+\S+\s+\S+\s*\n?\s*\(at\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)\).*?\(number\s+"([^"]*)"',
        sym_block,
        re.S,
    ):
        px, py, ang, num = float(m.group(1)), float(m.group(2)), float(m.group(3)), m.group(4)
        pins[num] = (px, py, ang)
    return pins


def pin_world(sx: float, sy: float, rot: int, px: float, py: float, mirror: str = "") -> tuple[float, float]:
    """Converte coordenada local do pino no símbolo para coordenada da folha KiCad (Y cresce para baixo)."""
    if mirror == "x":
        py = -py
    elif mirror == "y":
        px = -px
    rad = math.radians(rot)
    c = round(math.cos(rad))
    s = round(math.sin(rad))
    rx = px * c - py * s
    ry = px * s + py * c
    return (snap(sx + rx), snap(sy - ry))


# Símbolo local limpo e padronizado para a placa NodeMCU ESP-32S (38 pinos, usando pinos ativos)
NODEMCU_SYMBOL = """(symbol "Camara:NodeMCU_ESP-32S"
	(pin_names (offset 1.016))
	(exclude_from_sim no)
	(in_bom yes)
	(on_board yes)
	(property "Reference" "U" (at 0 11.43 0) (effects (font (size 1.27 1.27))))
	(property "Value" "NodeMCU_ESP-32S" (at 0 -11.43 0) (effects (font (size 1.27 1.27))))
	(property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))
	(property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))
	(property "Description" "NodeMCU ESP-32S 38-pin Wi-Fi/MQTT Gateway (UART2 P16/P17)" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))
	(symbol "NodeMCU_ESP-32S_0_1"
		(rectangle (start -10.16 10.16) (end 10.16 -10.16)
			(stroke (width 0.254) (type default))
			(fill (type background))
		)
	)
	(symbol "NodeMCU_ESP-32S_1_1"
		(pin power_in line (at 0 12.7 270) (length 2.54)
			(name "5V" (effects (font (size 1.27 1.27))))
			(number "1" (effects (font (size 1.27 1.27))))
		)
		(pin power_in line (at 0 -12.7 90) (length 2.54)
			(name "GND" (effects (font (size 1.27 1.27))))
			(number "2" (effects (font (size 1.27 1.27))))
		)
		(pin input line (at -12.7 2.54 0) (length 2.54)
			(name "P16/RX2" (effects (font (size 1.27 1.27))))
			(number "3" (effects (font (size 1.27 1.27))))
		)
		(pin output line (at -12.7 -2.54 0) (length 2.54)
			(name "P17/TX2" (effects (font (size 1.27 1.27))))
			(number "4" (effects (font (size 1.27 1.27))))
		)
	)
)"""


LCD_I2C_SYMBOL = """(symbol "Camara:LCD1602_I2C"
	(pin_names (offset 1.016))
	(exclude_from_sim no)
	(in_bom yes)
	(on_board yes)
	(property "Reference" "DS" (at 0 11.43 0) (effects (font (size 1.27 1.27))))
	(property "Value" "LCD1602_I2C" (at 0 -11.43 0) (effects (font (size 1.27 1.27))))
	(property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))
	(property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))
	(property "Description" "LCD 16x2 QAPASS 1602A + mochila I2C PCF8574 (0x27/0x3F, contraste interno)" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))
	(symbol "LCD1602_I2C_0_1"
		(rectangle (start -12.7 10.16) (end 12.7 -10.16)
			(stroke (width 0.254) (type default))
			(fill (type background))
		)
	)
	(symbol "LCD1602_I2C_1_1"
		(pin power_in line (at 0 -12.7 90) (length 2.54)
			(name "GND" (effects (font (size 1.27 1.27))))
			(number "1" (effects (font (size 1.27 1.27))))
		)
		(pin power_in line (at 0 12.7 270) (length 2.54)
			(name "VCC" (effects (font (size 1.27 1.27))))
			(number "2" (effects (font (size 1.27 1.27))))
		)
		(pin bidirectional line (at -15.24 2.54 0) (length 2.54)
			(name "SDA" (effects (font (size 1.27 1.27))))
			(number "3" (effects (font (size 1.27 1.27))))
		)
		(pin input line (at -15.24 -2.54 0) (length 2.54)
			(name "SCL" (effects (font (size 1.27 1.27))))
			(number "4" (effects (font (size 1.27 1.27))))
		)
	)
)"""


OFFICIAL_SYMBOLS = [
    ("MCU_Module", "Arduino_UNO_R3"),
    ("Sensor_Temperature", "LM35-LP"),
    ("Motor", "Fan_Tacho_PWM"),
    ("Motor", "Motor_Servo"),
    ("Device", "RotaryEncoder_Switch"),
    ("Device", "R"),
    ("Device", "C"),
    ("Device", "C_Polarized"),
    ("Device", "Lamp"),
    ("Switch", "SW_SPDT"),
    ("Connector_Generic", "Conn_01x02"),
    ("power", "+5V"),
    ("power", "+6V"),
    ("power", "+12V"),
    ("power", "GND"),
    ("power", "PWR_FLAG"),
]

sym_blocks: dict[str, str] = {}
sym_pins: dict[str, dict[str, tuple[float, float, float]]] = {}

for lib, name in OFFICIAL_SYMBOLS:
    fq = f"{lib}:{name}"
    blk = flatten_symbol(lib, name)
    sym_blocks[fq] = blk
    sym_pins[fq] = parse_pins(blk)

sym_blocks["Camara:NodeMCU_ESP-32S"] = NODEMCU_SYMBOL
sym_pins["Camara:NodeMCU_ESP-32S"] = parse_pins(NODEMCU_SYMBOL)
sym_blocks["Camara:LCD1602_I2C"] = LCD_I2C_SYMBOL
sym_pins["Camara:LCD1602_I2C"] = parse_pins(LCD_I2C_SYMBOL)


elements: list[str] = []
pwr_idx = 0


def add_symbol(
    lib_id: str,
    ref: str,
    val: str,
    x: float,
    y: float,
    rot: int = 0,
    mirror: str = "",
    ref_off: tuple[float, float] = (0, -3.81),
    val_off: tuple[float, float] = (0, 3.81),
    hide_ref: bool = False,
    hide_val: bool = False,
    desc: str = "",
    in_bom: bool = True,
) -> dict[str, tuple[float, float]]:
    x, y = snap(x), snap(y)
    u = uid()
    mir = f"\n\t\t(mirror {mirror})" if mirror else ""
    rx, ry = snap(x + ref_off[0]), snap(y + ref_off[1])
    vx, vy = snap(x + val_off[0]), snap(y + val_off[1])
    hr = " (hide yes)" if hide_ref else ""
    hv = " (hide yes)" if hide_val else ""
    pins_world = {}
    pin_lines = []
    for num, (px, py, _ang) in sym_pins[lib_id].items():
        pins_world[num] = pin_world(x, y, rot, px, py, mirror)
        pin_lines.append(f'\t\t(pin "{num}" (uuid "{uid()}"))')
    pins_str = "\n".join(pin_lines)
    bom_flag = "yes" if in_bom else "no"
    elements.append(
        f"""\t(symbol
		(lib_id "{lib_id}")
		(at {x} {y} {rot}){mir}
		(unit 1)
		(exclude_from_sim no)
		(in_bom {bom_flag})
		(on_board {bom_flag})
		(dnp no)
		(uuid "{u}")
		(property "Reference" "{ref}" (at {rx} {ry} 0) (effects (font (size 1.27 1.27)){hr}))
		(property "Value" "{val}" (at {vx} {vy} 0) (effects (font (size 1.27 1.27)){hv}))
		(property "Footprint" "" (at {x} {y} 0) (effects (font (size 1.27 1.27)) (hide yes)))
		(property "Datasheet" "" (at {x} {y} 0) (effects (font (size 1.27 1.27)) (hide yes)))
		(property "Description" "{desc}" (at {x} {y} 0) (effects (font (size 1.27 1.27)) (hide yes)))
{pins_str}
		(instances
			(project "{PROJ_NAME}"
				(path "/{ROOT_UUID}" (reference "{ref}") (unit 1))
			)
		)
	)"""
    )
    return pins_world


def add_power(kind: str, x: float, y: float, rot: int = 0) -> tuple[float, float]:
    global pwr_idx
    pwr_idx += 1
    ref = f"#PWR{pwr_idx:03d}" if kind != "PWR_FLAG" else f"#FLG{pwr_idx:03d}"
    val_off = (0, -3.81) if kind in ("+5V", "+6V", "+12V") else (0, 3.81)
    add_symbol(
        f"power:{kind}",
        ref,
        kind,
        x,
        y,
        rot=rot,
        hide_ref=True,
        val_off=val_off,
        in_bom=False,
    )
    return (snap(x), snap(y))


def wire(p1: tuple[float, float], p2: tuple[float, float]) -> None:
    x1, y1 = snap(p1[0]), snap(p1[1])
    x2, y2 = snap(p2[0]), snap(p2[1])
    if x1 == x2 and y1 == y2:
        return
    elements.append(
        f"""\t(wire (pts (xy {x1} {y1}) (xy {x2} {y2}))
		(stroke (width 0) (type default))
		(uuid "{uid()}")
	)"""
    )


def polywire(pts: list[tuple[float, float]]) -> None:
    for a, b in zip(pts, pts[1:]):
        wire(a, b)


def junction(p: tuple[float, float]) -> None:
    x, y = snap(p[0]), snap(p[1])
    elements.append(f'\t(junction (at {x} {y}) (diameter 0) (color 0 0 0 0) (uuid "{uid()}"))')


def no_connect(p: tuple[float, float]) -> None:
    x, y = snap(p[0]), snap(p[1])
    elements.append(f'\t(no_connect (at {x} {y}) (uuid "{uid()}"))')


def label(name: str, p: tuple[float, float], rot: int = 0, justify: str = "left") -> None:
    x, y = snap(p[0]), snap(p[1])
    elements.append(
        f"""\t(label "{name}" (at {x} {y} {rot})
		(effects (font (size 1.27 1.27)) (justify {justify} bottom))
		(uuid "{uid()}")
	)"""
    )


def box(x1: float, y1: float, x2: float, y2: float, title: str) -> None:
    elements.append(
        f"""\t(rectangle (start {snap(x1)} {snap(y1)}) (end {snap(x2)} {snap(y2)})
		(stroke (width 0.254) (type dash) (color 80 100 130 1))
		(fill (type none))
		(uuid "{uid()}")
	)"""
    )
    elements.append(
        f"""\t(text "{title}" (at {snap(x1 + 2.54)} {snap(y1 + 4.5)} 0)
		(effects (font (size 2.0 2.0) bold) (justify left))
		(uuid "{uid()}")
	)"""
    )


def note(txt: str, x: float, y: float, size: float = 1.35) -> None:
    elements.append(
        f"""\t(text "{txt}" (at {snap(x)} {snap(y)} 0)
		(effects (font (size {size} {size})) (justify left))
		(uuid "{uid()}")
	)"""
    )


def stub_label(p: tuple[float, float], dx: float, name: str) -> None:
    p2 = (snap(p[0] + dx), snap(p[1]))
    wire(p, p2)
    just = "left" if dx >= 0 else "right"
    rot = 0 if dx >= 0 else 180
    label(name, p2, rot=rot, justify=just)


# ============================================================================
# LAYOUT EM PÁGINA A3 PAISAGEM (420 x 297 mm, grade 2.54 mm)
# ============================================================================

# -------------------- BLOCO 1: ALIMENTAÇÃO (Keithley 1, 2, 3) --------------------
box(15.24, 15.24, 134.62, 104.14, "1. ALIMENTACAO — KEITHLEY 2231A-30-3")

# Keithley 1 CH3 (5.00 V / 1.20 A) -> +5V e GND
j1 = add_symbol("Connector_Generic:Conn_01x02", "J1", "K1_CH3_5V", 38.10, 38.10,
                ref_off=(3.81, -5.08), val_off=(5.08, 6.35), desc="Keithley 1 CH3: 5.00V / 1.20A (Output OFF p/ USB)")
p_5v_in = (j1["1"][0] - 5.08, j1["1"][1])
wire(j1["1"], p_5v_in)
add_power("+5V", p_5v_in[0], p_5v_in[1] - 2.54)
wire(p_5v_in, (p_5v_in[0], p_5v_in[1] - 2.54))

p_gnd1 = (j1["2"][0] - 5.08, j1["2"][1])
wire(j1["2"], p_gnd1)
add_power("GND", p_gnd1[0], p_gnd1[1] + 5.08)
wire(p_gnd1, (p_gnd1[0], p_gnd1[1] + 5.08))
# PWR_FLAG no GND (único no esquemático, bem afastado do rótulo GND)
add_power("PWR_FLAG", p_gnd1[0] - 10.16, p_gnd1[1] + 2.54)
polywire([p_gnd1, (p_gnd1[0] - 10.16, p_gnd1[1]), (p_gnd1[0] - 10.16, p_gnd1[1] + 2.54)])
junction(p_gnd1)

# Keithley 1 CH1 / Fonte PET MASTER (12.00 V / 0.80 A) -> +12V e GND (comum em estrela)
j2 = add_symbol("Connector_Generic:Conn_01x02", "J2", "K1_CH1_12V", 78.74, 38.10,
                ref_off=(3.81, -5.08), val_off=(5.08, 6.35), desc="Fonte 12V (K1 CH1 / PET MASTER): 12.00V / 0.80A (Delta 80mm)")
p_12v_in = (j2["1"][0] - 5.08, j2["1"][1])
wire(j2["1"], p_12v_in)
add_power("+12V", p_12v_in[0], p_12v_in[1] - 2.54)
wire(p_12v_in, (p_12v_in[0], p_12v_in[1] - 2.54))
add_power("PWR_FLAG", p_12v_in[0] - 10.16, p_12v_in[1] - 2.54)
polywire([p_12v_in, (p_12v_in[0] - 10.16, p_12v_in[1]), (p_12v_in[0] - 10.16, p_12v_in[1] - 2.54)])
junction(p_12v_in)

p_gnd2 = (j2["2"][0] - 5.08, j2["2"][1])
wire(j2["2"], p_gnd2)
add_power("GND", p_gnd2[0], p_gnd2[1] + 5.08)
wire(p_gnd2, (p_gnd2[0], p_gnd2[1] + 5.08))

# Keithley 1 CH2 (6.00 V / 2.50 A) -> +6V e GND exclusivo do servo MG996R (comum em estrela)
j4 = add_symbol("Connector_Generic:Conn_01x02", "J4", "K1_CH2_6V", 119.38, 38.10,
                ref_off=(3.81, -5.08), val_off=(2.54, 6.35), desc="Keithley 1 CH2: 6.00V / 2.50A (Servo MG996R dedicado)")
p_6v_in = (j4["1"][0] - 5.08, j4["1"][1])
wire(j4["1"], p_6v_in)
add_power("+6V", p_6v_in[0], p_6v_in[1] - 2.54)
wire(p_6v_in, (p_6v_in[0], p_6v_in[1] - 2.54))
add_power("PWR_FLAG", p_6v_in[0] - 10.16, p_6v_in[1] - 2.54)
polywire([p_6v_in, (p_6v_in[0] - 10.16, p_6v_in[1]), (p_6v_in[0] - 10.16, p_6v_in[1] - 2.54)])
junction(p_6v_in)

p_gnd4 = (j4["2"][0] - 5.08, j4["2"][1])
wire(j4["2"], p_gnd4)
add_power("GND", p_gnd4[0], p_gnd4[1] + 5.08)
wire(p_gnd4, (p_gnd4[0], p_gnd4[1] + 5.08))

# Circuito isolado da lâmpada: Keithley 2 + Keithley 3 (4x 30 V em série, até 120 V DC / 0.60 A)
j3 = add_symbol("Connector_Generic:Conn_01x02", "J3", "K2_K3_SERIE_120V", 40.64, 78.74,
                ref_off=(3.81, -5.08), val_off=(10.16, 6.35), desc="Keithley 2 + 3: 4x 0-30V serie (ate 120V / 0.60A) ISOLADA")
la1 = add_symbol("Device:Lamp", "LA1", "Halogena_60W", 99.06, 78.74,
                 ref_off=(7.62, -2.54), val_off=(10.16, 2.54), desc="Lampada halogena 60W 127V (fora da malha, isolada)")
polywire([j3["1"], (j3["1"][0] - 5.08, j3["1"][1]), (j3["1"][0] - 5.08, 66.04), (la1["2"][0], 66.04), la1["2"]])
polywire([j3["2"], (j3["2"][0] - 5.08, j3["2"][1]), (j3["2"][0] - 5.08, 91.44), (la1["1"][0], 91.44), la1["1"]])
label("LAMP_POS", (66.04, 66.04))
label("LAMP_NEG", (66.04, 91.44))
note("ISOLADA: sem GND comum com as placas", 22.86, 99.06, 1.27)
note("Estrela de GND: 12V (J2) e 6V (J4) direto nos atuadores; GND do LM35 no 2o pino GND do Uno.", 17.78, 55.88, 1.10)


# -------------------- BLOCO 2: SENSOR ANALOGICO LM35 --------------------
box(15.24, 111.76, 134.62, 193.04, "2. SENSOR DE TEMPERATURA — LM35 (A0)")

sx, sy = 71.12, 142.24
u = add_symbol("Sensor_Temperature:LM35-LP", "U1", "LM35", sx, sy,
               ref_off=(-6.35, -7.62), val_off=(6.35, -7.62), desc="Sensor analogico de temperatura 10 mV/C (TO-92)")
p_v = (u["1"][0], u["1"][1] - 5.08)
wire(u["1"], p_v)
add_power("+5V", p_v[0], p_v[1])
c = add_symbol("Device:C", "C1", "100nF", sx - 12.70, sy,
               ref_off=(-5.08, -1.27), val_off=(-5.08, 1.27), desc="Desacoplamento HF do LM35")
polywire([(sx, sy - 10.16), (sx - 12.70, sy - 10.16), c["1"]])
junction((sx, sy - 10.16))
p_g = (u["3"][0], u["3"][1] + 5.08)
wire(u["3"], p_g)
polywire([c["2"], (sx - 12.70, p_g[1]), p_g])
junction(p_g)
add_power("GND", p_g[0], p_g[1] + 5.08)
wire(p_g, (p_g[0], p_g[1] + 5.08))
r = add_symbol("Device:R", "R1", "100k", sx + 12.70, sy + 7.62,
               ref_off=(3.81, -1.27), val_off=(3.81, 1.27), desc="Pull-down deteccao de sensor aberto")
polywire([u["2"], (sx + 12.70, sy), r["1"]])
polywire([r["2"], (sx + 12.70, p_g[1]), p_g])
junction((sx + 12.70, sy))
stub_label((sx + 12.70, sy), 5.08, "LM35_A0")

note("ADC0 com Vref interno de 1,1 V (0..110 C). Falha (<5C ou >105C) forca cooler 100% (servo so manual).", 17.78, 187.96, 1.10)


# -------------------- BLOCO 3: CONTROLADOR ARDUINO UNO (ATmega328P) --------------------
box(142.24, 15.24, 261.62, 193.04, "3. CONTROLADOR — ARDUINO UNO (ATmega328P, 12/20 PINOS)")

uno = add_symbol("MCU_Module:Arduino_UNO_R3", "A1", "Arduino_UNO_R3", 203.20, 106.68,
                 ref_off=(-15.24, -27.94), val_off=(17.78, 30.48), desc="ATmega328P 16 MHz bare metal C11")

# Alimentação do Uno (+5V pelo pino 5 e 3x GND pelos pinos 6, 7, 29)
p_u5 = (uno["5"][0], uno["5"][1] - 5.08)
wire(uno["5"], p_u5)
add_power("+5V", p_u5[0], p_u5[1])

g_y = uno["6"][1] + 5.08
for gp in ("29", "6", "7"):
    wire(uno[gp], (uno[gp][0], g_y))
wire((uno["29"][0], g_y), (uno["7"][0], g_y))
junction((uno["6"][0], g_y))
add_power("GND", uno["6"][0], g_y + 5.08)
wire((uno["6"][0], g_y), (uno["6"][0], g_y + 5.08))

# Pinos livres do Uno (D5-D8, D12, D13, A2, A3 + auxiliares) -> no_connect (ERC = 0!)
for ncp in ("1", "2", "3", "4", "8", "11", "12", "20", "21", "22", "23", "27", "28", "30", "31", "32"):
    no_connect(uno[ncp])

# Lado esquerdo: D0..D4, D9..D11 (8 sinais)
LEFT_NETS = [
    ("15", "UART_RX_D0"),
    ("16", "UART_TX_D1"),
    ("17", "ENC_CLK_D2"),
    ("18", "ENC_DT_D3"),
    ("19", "ENC_SW_D4"),
    ("24", "FAN_TACH_D9"),
    ("25", "FAN_PWM_D10"),
    ("26", "SERVO_PWM_D11"),
]
for pnum, net in LEFT_NETS:
    stub_label(uno[pnum], -17.78, net)

# Lado direito: A0, A1, A4(SDA), A5(SCL) (4 sinais)
RIGHT_NETS = [
    ("9", "LM35_A0"),
    ("10", "DOOR_SW_A1"),
    ("13", "I2C_SDA_A4"),
    ("14", "I2C_SCL_A5"),
]
for pnum, net in RIGHT_NETS:
    stub_label(uno[pnum], 17.78, net)

note("Timer0: 1ms | Timer1: Fan 25kHz (D10) | Timer2: Servo 50Hz (D11) | I2C: A4/A5 | Livres: D5-D8, D12, D13, A2, A3", 144.78, 187.96, 1.02)


# -------------------- BLOCO 4: GATEWAY ESP32 + DIVISOR UART 1k/2.2k --------------------
box(269.24, 15.24, 403.86, 86.36, "4. GATEWAY IOT — ESP32 + DIVISOR UART (5V -> 3,3V)")

esp = add_symbol("Camara:NodeMCU_ESP-32S", "U3", "NodeMCU_ESP-32S", 363.22, 48.26,
                 ref_off=(15.24, -5.08), val_off=(20.32, 2.54), desc="ESP32 NodeMCU 38 pinos (Wi-Fi WPA2-PSK/PEAP + MQTT)")
p_e5 = (esp["1"][0], esp["1"][1] - 2.54)
wire(esp["1"], p_e5)
add_power("+5V", p_e5[0], p_e5[1])
p_eg = (esp["2"][0], esp["2"][1] + 5.08)
wire(esp["2"], p_eg)
add_power("GND", p_eg[0], p_eg[1])

# Divisor 1k (R3) / 2.2k (R4): UART_TX_D1 -> R3 -> nó 3,3V -> P16/RX2, e nó -> R4 -> GND
r3 = add_symbol("Device:R", "R3", "1k", 312.42, esp["3"][1], rot=90,
                ref_off=(0, -3.81), val_off=(0, 3.81), desc="Divisor UART 5V -> 3.3V (serie)")
r4 = add_symbol("Device:R", "R4", "2.2k", 332.74, esp["3"][1] + 12.70, rot=0,
                ref_off=(3.81, -1.27), val_off=(3.81, 1.27), desc="Divisor UART 5V -> 3.3V (para GND)")

p_r3_left = r3["1"] if r3["1"][0] < r3["2"][0] else r3["2"]
p_r3_right = r3["2"] if r3["1"][0] < r3["2"][0] else r3["1"]
stub_label(p_r3_left, -15.24, "UART_TX_D1")
wire(p_r3_right, esp["3"])
node_3v3 = (332.74, esp["3"][1])
wire(node_3v3, r4["1"])
junction(node_3v3)
add_power("GND", r4["2"][0], r4["2"][1] + 5.08)
wire(r4["2"], (r4["2"][0], r4["2"][1] + 5.08))

# P17/TX2 (3,3 V) -> UART_RX_D0 (direto)
stub_label(esp["4"], -25.40, "UART_RX_D0")
note("UART2 @ 38400 bps (NMEA *CS). Desconectar D0 ao gravar o Uno.", 274.32, 81.28, 1.15)


# -------------------- BLOCO 5: COOLER DELTA QUR0812SH (80mm, DELL 5 PINOS) --------------------
box(269.24, 91.44, 403.86, 154.94, "5. ATUADOR — COOLER DELTA QUR0812SH (80mm, 4 FIOS)")

fan = add_symbol("Motor:Fan_Tacho_PWM", "M1", "Delta_QUR0812SH", 365.76, 121.92,
                 ref_off=(12.70, -5.08), val_off=(17.78, 2.54), desc="12V 0.50A 80mm Dell 5-pin (1:Amar Tac 2:Verm +12V 3:Preto GND 4:Azul PWM)")
# Pino 2 (+12V, vermelho no Delta)
p_f12 = (fan["2"][0], fan["2"][1] - 5.08)
wire(fan["2"], p_f12)
add_power("+12V", p_f12[0], p_f12[1])
# Pino 1 (GND no simbolo -> pino 3 preto no conector Dell)
p_fg = (fan["1"][0], fan["1"][1] + 7.62)
wire(fan["1"], p_fg)
add_power("GND", p_fg[0], p_fg[1])

# Pino 3 (Tacho no simbolo -> pino 1 amarelo no conector Dell) -> R7 (1k) -> FAN_TACH_D9
r7 = add_symbol("Device:R", "R7", "1k", 330.20, fan["3"][1], rot=90,
                ref_off=(0, -3.81), val_off=(0, 3.81), desc="Protecao tacometro coletor aberto")
r7_l = r7["1"] if r7["1"][0] < r7["2"][0] else r7["2"]
r7_r = r7["2"] if r7["1"][0] < r7["2"][0] else r7["1"]
wire(r7_r, fan["3"])
stub_label(r7_l, -20.32, "FAN_TACH_D9")

# Pino 4 (PWM, azul) -> R5 (100R) + R6 (100R) = 200R -> FAN_PWM_D10
r6 = add_symbol("Device:R", "R6", "100R", 340.36, fan["4"][1], rot=90,
                ref_off=(0, -3.81), val_off=(0, 3.81), desc="Serie PWM (2x100R = 200R)")
r5 = add_symbol("Device:R", "R5", "100R", 320.04, fan["4"][1], rot=90,
                ref_off=(0, -3.81), val_off=(0, 3.81), desc="Serie PWM (2x100R = 200R)")
r6_l = r6["1"] if r6["1"][0] < r6["2"][0] else r6["2"]
r6_r = r6["2"] if r6["1"][0] < r6["2"][0] else r6["1"]
r5_l = r5["1"] if r5["1"][0] < r5["2"][0] else r5["2"]
r5_r = r5["2"] if r5["1"][0] < r5["2"][0] else r5["1"]
wire(r6_r, fan["4"])
wire(r5_r, r6_l)
stub_label(r5_l, -15.24, "FAN_PWM_D10")
note("Conector Dell 5 pinos: 1 Amarelo(Tac), 2 Vermelho(+12V), 3 Preto(GND), 4 Azul(PWM 25kHz), 5 vazio.", 272.00, 149.86, 1.05)


# -------------------- BLOCO 6: DISPLAY LCD 16x2 VIA I2C (PCF8574) --------------------
box(15.24, 200.66, 111.76, 281.94, "6. DISPLAY — LCD 16x2 I2C")

lcd = add_symbol("Camara:LCD1602_I2C", "DS1", "LCD1602_I2C", 63.50, 241.30,
                 ref_off=(16.51, -5.08), val_off=(17.78, 2.54), desc="LCD 16x2 QAPASS 1602A + mochila I2C PCF8574 (0x27/0x3F)")
p_lvcc = (lcd["2"][0], lcd["2"][1] - 5.08)
wire(lcd["2"], p_lvcc)
add_power("+5V", p_lvcc[0], p_lvcc[1])
p_lgnd = (lcd["1"][0], lcd["1"][1] + 5.08)
wire(lcd["1"], p_lgnd)
add_power("GND", p_lgnd[0], p_lgnd[1])
stub_label(lcd["3"], -15.24, "I2C_SDA_A4")
stub_label(lcd["4"], -15.24, "I2C_SCL_A5")
note("4 fios ao painel (5V, GND, SDA, SCL). Contraste na mochila.", 17.78, 276.86, 1.05)


# -------------------- BLOCO 7: ATUADOR — SERVO TAMPA (MG996R) --------------------
box(269.24, 160.02, 403.86, 241.30, "7. ATUADOR — SERVO TAMPA (MG996R)")

srv = add_symbol("Motor:Motor_Servo", "M2", "MG996R", 358.14, 203.20,
                 ref_off=(0, -10.16), val_off=(0, 10.16),
                 desc="Servo TowerPro MG996R 6V (~11 kg.cm): 1 Laranja(PWM), 2 Vermelho(+6V), 3 Marrom(GND)")
# Pino 1 (PWM, laranja) -> sobe para y=182.88 -> R8 (330R) -> SERVO_PWM_D11
r8 = add_symbol("Device:R", "R8", "330R", 327.66, 182.88, rot=90,
                ref_off=(0, -3.81), val_off=(0, 3.81), desc="Protecao pino D11 (sinal PWM 50 Hz servo)")
r8_l = r8["1"] if r8["1"][0] < r8["2"][0] else r8["2"]
r8_r = r8["2"] if r8["1"][0] < r8["2"][0] else r8["1"]
polywire([srv["1"], (347.98, srv["1"][1]), (347.98, 182.88), r8_r])
stub_label(r8_l, -20.32, "SERVO_PWM_D11")

# Pino 2 (+6V, vermelho) -> barramento +6V (direto da fonte) + capacitor C2 470uF
c2 = add_symbol("Device:C_Polarized", "C2", "470uF", 314.96, 210.82,
                ref_off=(-7.62, -1.27), val_off=(-7.62, 1.27), desc="Desacoplamento 470uF 16V picos de corrente do MG996R")
polywire([srv["2"], (327.66, srv["2"][1]), (314.96, srv["2"][1]), c2["1"]])
junction((327.66, srv["2"][1]))
add_power("+6V", 327.66, 195.58)
wire((327.66, srv["2"][1]), (327.66, 195.58))

# Pino 3 (GND, marrom) -> GND comum em estrela (direto da fonte) + C2(-)
polywire([srv["3"], (337.82, srv["3"][1]), (337.82, 220.98), (314.96, 220.98), c2["2"]])
junction((327.66, 220.98))
add_power("GND", 327.66, 226.06)
wire((327.66, 220.98), (327.66, 226.06))
note("Alimentacao direta da fonte (6,0V/2,5A): nao passar pela protoboard nem dividir 5V.", 272.00, 236.22, 1.05)


# -------------------- BLOCO 8: ENCODER ROTATIVO + FIM DE CURSO --------------------
box(119.38, 200.66, 261.62, 281.94, "8. ENTRADAS — ENCODER + FIM DE CURSO")

enc = add_symbol("Device:RotaryEncoder_Switch", "SW1", "Encoder", 160.02, 236.22,
                 ref_off=(0, -8.89), val_off=(0, 10.16), desc="Encoder rotativo com botao (pull-ups internos no Uno)")
stub_label(enc["A"], -15.24, "ENC_CLK_D2")
stub_label(enc["B"], -15.24, "ENC_DT_D3")
p_ec = (enc["C"][0] - 5.08, enc["C"][1])
wire(enc["C"], p_ec)
add_power("GND", p_ec[0], p_ec[1] + 12.70)
wire(p_ec, (p_ec[0], p_ec[1] + 12.70))
stub_label(enc["S1"], 15.24, "ENC_SW_D4")
p_es2 = (enc["S2"][0] + 5.08, enc["S2"][1])
wire(enc["S2"], p_es2)
add_power("GND", p_es2[0], p_es2[1] + 7.62)
wire(p_es2, (p_es2[0], p_es2[1] + 7.62))

sw2 = add_symbol("Switch:SW_SPDT", "SW2", "KW4-3Z-3", 223.52, 246.38,
                 ref_off=(0, -6.35), val_off=(0, 7.62), desc="Fim de curso tampa: COM->GND, NC->A1 (LOW=aberta)")
p_swg = (sw2["2"][0] - 5.08, sw2["2"][1])
wire(sw2["2"], p_swg)
add_power("GND", p_swg[0], p_swg[1] + 5.08)
wire(p_swg, (p_swg[0], p_swg[1] + 5.08))
stub_label(sw2["1"], 12.70, "DOOR_SW_A1")
no_connect(sw2["3"])


# ============================================================================
# MONTA O ARQUIVO .kicad_sch COMPLETO (KiCad 10)
# ============================================================================
lib_section = "\n".join("\t\t" + blk.replace("\n", "\n\t\t") for blk in sym_blocks.values())
body_section = "\n".join(elements)

sch_content = f"""(kicad_sch
	(version 20250114)
	(generator "camara-termica-gen")
	(generator_version "1.0")
	(uuid "{ROOT_UUID}")
	(paper "A3")
	(title_block
		(title "Camara Termica IoT — Controle PID (SE I / ELE15942)")
		(date "2026-12-14")
		(rev "8.0")
		(company "UFES — Leonardo Rezende & Leonardo Roxo")
		(comment 1 "ATmega328P bare metal + ESP-32S (MQTT) + LM35 (A0) + Delta 80mm + MG996R")
		(comment 2 "LCD I2C (A4/A5) + Encoder (D2-D4) + Porta (A1) + Cooler (D9/D10) + Servo (D11)")
		(comment 3 "Fonte 3 canais (12V/6V direto nos atuadores, 5V logica; K2+K3 isolada lampada)")
	)
	(lib_symbols
{lib_section}
	)
{body_section}
	(sheet_instances
		(path "/"
			(page "1")
		)
	)
)
"""

dest = pathlib.Path(__file__).with_name("camara-termica.kicad_sch")
dest.write_text(sch_content, encoding="utf-8")
print(f"Gerado {dest} ({len(sch_content)} bytes)")
