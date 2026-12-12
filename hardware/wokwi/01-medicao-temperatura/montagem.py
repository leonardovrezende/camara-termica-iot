#!/usr/bin/env python3
"""Gera montagem.svg (vista de montagem da etapa 01) sem dependências externas.

    python3 hardware/wokwi/01-medicao-temperatura/montagem.py
"""

import pathlib

W, H = 1300, 920
out = []


def add(s: str) -> None:
    out.append(s)


def text(x, y, s, size=13, anchor="start", weight="normal", color="#1f2937"):
    add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" '
        f'font-weight="{weight}" fill="{color}">{s}</text>')


def wire(points, color, width=3.2):
    pts = " ".join(f"{x},{y}" for x, y in points)
    add(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="{width}" '
        f'stroke-linejoin="round" stroke-linecap="round"/>')
    for x, y in (points[0], points[-1]):
        add(f'<circle cx="{x}" cy="{y}" r="3.6" fill="{color}"/>')


def resistor(x1, y1, x2, y2, bands, label, lx=None, ly=None):
    add(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="#6b7280" stroke-width="2"/>')
    mx, my = (x1 + x2) / 2, (y1 + y2) / 2
    add(f'<rect x="{mx - 20}" y="{my - 6}" width="40" height="12" rx="5" fill="#e8d3a8" stroke="#9a7b4f"/>')
    for i, c in enumerate(bands):
        add(f'<rect x="{mx - 14 + i * 8}" y="{my - 6}" width="4" height="12" fill="{c}"/>')
    text(mx if lx is None else lx, my - 11 if ly is None else ly, label, 12,
         "middle" if lx is None else "start", "bold")


RED, BLACK, ORANGE, GREEN, BLUE = "#dc2626", "#111827", "#ea580c", "#16a34a", "#2563eb"

add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
    'font-family="DejaVu Sans, Arial, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
text(20, 30, "Etapa 01: medição de temperatura (Uno + ESP32 + LM35)", 20, weight="bold")
text(20, 52, "Vista de montagem. Cores: vermelho = +5,00 V · preto = GND · laranja = sinal do LM35 · "
     "verde = Uno TX → ESP32 P16 · azul = ESP32 P17 → Uno", 12.5, color="#4b5563")

# ---------------- Fonte DC de bancada ----------------
add('<rect x="20" y="75" width="300" height="150" rx="8" fill="#f3f4f6" stroke="#374151" stroke-width="2"/>')
text(170, 97, "Fonte DC de bancada", 15, "middle", "bold")
add('<rect x="35" y="108" width="125" height="72" rx="5" fill="#fff" stroke="#9ca3af"/>')
text(97, 126, "CH1: lâmpada", 12.5, "middle", "bold")
text(97, 144, "30,7 V · ~0,23 A", 12, "middle")
text(97, 160, "(sempre ligada)", 11, "middle", color="#6b7280")
add('<rect x="180" y="108" width="125" height="72" rx="5" fill="#fff" stroke="#9ca3af"/>')
text(242, 126, "CH2: lógica", 12.5, "middle", "bold")
text(242, 144, "5,00 V", 13, "middle", "bold", RED)
text(242, 160, "limite ~1 A", 11, "middle", color="#6b7280")
for x, c, s in ((70, RED, "+"), (125, BLACK, "−"), (215, RED, "+"), (270, BLACK, "−")):
    add(f'<circle cx="{x}" cy="205" r="9" fill="{c}"/>')
    text(x, 210, s, 14, "middle", "bold", "#fff")

# Lâmpada no CH1 (circuito isolado)
add('<circle cx="97" cy="300" r="30" fill="#fef3c7" stroke="#b45309" stroke-width="2"/>')
add('<path d="M82 300 q7 -16 15 0 q7 16 15 0" fill="none" stroke="#b45309" stroke-width="2"/>')
wire([(70, 214), (70, 300), (67, 300)], RED, 2.6)
wire([(125, 214), (125, 300), (127, 300)], BLACK, 2.6)
text(97, 352, "Lâmpada halógena 60 W", 12, "middle", "bold")
text(97, 368, "~7 W na bancada · fora da malha", 11, "middle", color="#6b7280")
text(97, 384, "sem ligação com o GND das placas", 11, "middle", color="#6b7280")

# ---------------- Protoboard ----------------
BX0, BX1, BY0, BY1 = 350, 920, 250, 580
add(f'<rect x="{BX0}" y="{BY0}" width="{BX1 - BX0}" height="{BY1 - BY0}" rx="8" fill="#f8fafc" stroke="#94a3b8" stroke-width="2"/>')
text(534, BY0 - 8, "Protoboard (meia, 30 colunas)", 13, weight="bold")


def col_x(c):
    return 380 + (c - 1) * 18


ROW_Y = {r: 330 + i * 20 for i, r in enumerate("abcde")}
ROW_Y.update({r: 448 + i * 16 for i, r in enumerate("fghij")})
RAIL_TOP = {"+": 266, "-": 284}
RAIL_BOT = {"+": 546, "-": 564}

for rails, note in ((RAIL_TOP, "não usado"), (RAIL_BOT, "")):
    for sign, y in rails.items():
        color = RED if sign == "+" else BLUE
        add(f'<line x1="{BX0 + 22}" y1="{y - 8}" x2="{BX1 - 10}" y2="{y - 8}" stroke="{color}" stroke-width="1.2" opacity="0.7"/>')
        for c in range(1, 30):
            add(f'<rect x="{col_x(c) + 7}" y="{y - 2}" width="4" height="4" fill="#9ca3af"/>')
        text(BX0 + 8, y + 4, sign if sign == "+" else "−", 13, "middle", "bold", color)
    if note:
        text(BX1 - 12, BY0 - 8, "trilhos de cima: livres", 10.5, "end", color="#9ca3af")
add(f'<rect x="{col_x(12)}" y="{RAIL_BOT["+"] - 24}" width="150" height="14" fill="#f8fafc"/>')
text(col_x(12) + 75, RAIL_BOT["+"] - 13, "trilho + : +5,00 V (CH2)", 10.5, "middle", "bold", RED)
add(f'<rect x="{col_x(12)}" y="{RAIL_BOT["-"] + 6}" width="150" height="14" fill="#f8fafc"/>')
text(col_x(12) + 75, RAIL_BOT["-"] + 17, "trilho − : GND comum", 10.5, "middle", "bold", BLACK)

for c in range(1, 31):
    for r, y in ROW_Y.items():
        add(f'<rect x="{col_x(c) - 2}" y="{y - 2}" width="4" height="4" fill="#cbd5e1"/>')
    if c in (1, 5, 10, 15, 20, 25, 30):
        text(col_x(c), 316, str(c), 9.5, "middle", color="#64748b")
for r, y in ROW_Y.items():
    text(BX0 + 12, y + 4, r, 10, "middle", color="#64748b")
add(f'<rect x="{BX0 + 22}" y="420" width="{BX1 - BX0 - 32}" height="8" fill="#e2e8f0"/>')


def hole(c, r):
    return (col_x(c), ROW_Y[r])


def rail(c, sign):
    return (col_x(c) + 9, RAIL_BOT[sign])


# ---------------- Alimentação: CH2 -> trilhos inferiores ----------------
wire([(215, 214), (215, 240), (330, 240), (330, RAIL_BOT["+"]), rail(1, "+")], RED)
wire([(270, 214), (270, 232), (338, 232), (338, RAIL_BOT["-"]), rail(1, "-")], BLACK)

# ---------------- LM35 (dentro da câmara, ligado por fios) ----------------
C_VS, C_VO, C_GND = 4, 6, 8
lx = col_x(C_VO)
add(f'<path d="M{lx - 30} 150 h60 v-14 a30 30 0 0 0 -60 0 z" fill="#1f2937"/>')
text(lx, 145, "LM35", 11, "middle", "bold", "#fff")
text(lx + 42, 112, "LM35 (face plana para frente, pinos para baixo)", 12, weight="bold")
text(lx + 42, 128, "dentro da câmara, ligado por fios", 11, color="#6b7280")
for c, color, name in ((C_VS, RED, "+Vs"), (C_VO, ORANGE, "Vout"), (C_GND, BLACK, "GND")):
    x = col_x(c)
    add(f'<line x1="{x}" y1="150" x2="{x}" y2="170" stroke="#9ca3af" stroke-width="3"/>')
    text(x, 186, name, 10.5, "middle", "bold", color)
    wire([(x, 192), hole(c, "a")], color, 2.8)

# Capacitor 100 nF entre +Vs (col 4) e GND (col 8), fileira c
cx1, cy = hole(C_VS, "b")
cx2, _ = hole(C_GND, "b")
add(f'<line x1="{cx1}" y1="{cy}" x2="{cx2}" y2="{cy}" stroke="#6b7280" stroke-width="2"/>')
add(f'<ellipse cx="{(cx1 + cx2) / 2}" cy="{cy}" rx="11" ry="8" fill="#f59e0b" stroke="#92400e"/>')
text(col_x(9) - 2, cy + 4, "100 nF (104)", 11.5, weight="bold", color="#92400e")

# Pull-down 100 kΩ: Vout (col 6, linha b) -> col 10 (linha b) -> GND
resistor(*hole(C_VO, "d"), *hole(10, "d"), ["#92400e", "#111827", "#eab308"], "100 kΩ",
         col_x(10) + 8, ROW_Y["d"] + 4)
wire([hole(C_VS, "e"), rail(C_VS, "+")], RED, 2.6)
wire([hole(C_GND, "e"), rail(C_GND, "-")], BLACK, 2.6)
wire([hole(10, "e"), rail(10, "-")], BLACK, 2.6)

# ---------------- Divisor 1 kΩ / 2 kΩ (Uno TX 5 V -> ESP32 RX2 3,3 V) ----------------
resistor(*hole(14, "c"), *hole(18, "c"), ["#92400e", "#111827", "#dc2626"], "1 kΩ")
resistor(*hole(18, "d"), *hole(22, "d"), ["#dc2626", "#111827", "#dc2626"], "2 kΩ",
         col_x(22) + 8, ROW_Y["d"] + 4)
wire([hole(22, "e"), rail(22, "-")], BLACK, 2.6)
text(col_x(18) + 6, ROW_Y["a"] + 4, "← nó ≈ 3,3 V", 11, weight="bold", color=GREEN)

# ---------------- Arduino Uno ----------------
UX0, UY0, UX1, UY1 = 320, 650, 640, 810
add(f'<rect x="{UX0}" y="{UY0}" width="{UX1 - UX0}" height="{UY1 - UY0}" rx="10" fill="#0f766e" stroke="#134e4a" stroke-width="2"/>')
text((UX0 + UX1) / 2, 732, "Arduino Uno (ATmega328P)", 16, "middle", "bold", "#fff")
text((UX0 + UX1) / 2, 752, "alimentado pelo pino 5V (CH2)", 11.5, "middle", color="#ccfbf1")
UNO = {"D1": (594, UY0), "D0": (622, UY0), "5V": (430, UY1), "GND": (470, UY1), "A0": (540, UY1)}
for name, (x, y) in UNO.items():
    add(f'<rect x="{x - 6}" y="{y - 6}" width="12" height="12" fill="#111827"/>')
    ty = y + 24 if y == UY0 else y - 14
    text(x, ty, name, 11, "middle", "bold", "#fff")
text(UX1 - 10, UY0 + 52, "TX  RX", 10, "end", color="#ccfbf1")

wire([rail(2, "+"), (col_x(2) + 9, 620), (300, 620), (300, 830), (UNO["5V"][0], 830), UNO["5V"]], RED)
wire([rail(4, "-"), (col_x(4) + 9, 632), (285, 632), (285, 845), (UNO["GND"][0], 845), UNO["GND"]], BLACK)
wire([hole(C_VO, "e"), (col_x(C_VO), 436), (270, 436), (270, 860), (UNO["A0"][0], 860), UNO["A0"]], ORANGE)
wire([hole(14, "e"), (col_x(14), 625), (UNO["D1"][0], 625), UNO["D1"]], GREEN)
wire([hole(25, "e"), (col_x(25), 625), (UNO["D0"][0], 625), UNO["D0"]], BLUE)

# ---------------- ESP32 NodeMCU ESP-32S v1.1 (38 pinos) ----------------
# Desenhado como na foto de referência: vista POR BAIXO (lado da serigrafia), USB embaixo.
EX0, EY0, EX1, EY1 = 1040, 250, 1180, 690
LEFT = ["GND", "P23", "P22", "TX", "RX", "P21", "GND", "P19", "P18", "P5",
        "P17", "P16", "P4", "P0", "P2", "P15", "SD1", "SD0", "CLK"]
RIGHT = ["3V3", "EN", "SVP", "SVN", "P34", "P35", "P32", "P33", "P25", "P26",
         "P27", "P14", "P12", "GND", "P13", "SD2", "SD3", "CMD", "5V"]


def esp_pin_y(i):
    return EY0 + 30 + i * 20


add(f'<rect x="{EX0}" y="{EY0}" width="{EX1 - EX0}" height="{EY1 - EY0}" rx="8" fill="#f1f5f9" stroke="#0f172a" stroke-width="2"/>')
add(f'<rect x="{EX0 + 50}" y="{EY0 + 60}" width="40" height="90" rx="4" fill="#cbd5e1"/>')
text((EX0 + EX1) / 2, EY0 + 175, "NodeMCU", 11, "middle", "bold", "#334155")
text((EX0 + EX1) / 2, EY0 + 190, "ESP-32S", 11, "middle", "bold", "#334155")
add(f'<rect x="{EX0 + 50}" y="{EY1 - 22}" width="40" height="22" fill="#94a3b8" stroke="#475569"/>')
text((EX0 + EX1) / 2, EY1 - 7, "USB", 10, "middle", "bold", "#0f172a")
text((EX0 + EX1) / 2, EY0 - 24, "ESP32 NodeMCU ESP-32S (38 pinos)", 12.5, "middle", "bold")
text((EX0 + EX1) / 2, EY0 - 9, "vista por baixo, como na foto", 11, "middle", color="#6b7280")

USED = {"P16": GREEN, "P17": BLUE, "5V": RED}
for col, names, x in ((0, LEFT, EX0), (1, RIGHT, EX1)):
    for i, name in enumerate(names):
        y = esp_pin_y(i)
        color = USED.get(name, BLACK if (name == "GND" and ((col == 0 and i == 6) or (col == 1 and i == 13))) else None)
        fill = color if color else "#9ca3af"
        add(f'<rect x="{x - 5}" y="{y - 5}" width="10" height="10" fill="{fill}"/>')
        tx, anchor = (x + 10, "start") if col == 0 else (x - 10, "end")
        weight = "bold" if color else "normal"
        text(tx, y + 4, name, 10.5 if color else 9.5, anchor, weight, color or "#64748b")
        if name in ("TX", "RX"):
            text(tx + 22, y + 4, "← USB, não usar", 9, color="#dc2626")

ESP = {"P16": (EX0, esp_pin_y(11)), "P17": (EX0, esp_pin_y(10)),
       "GND": (EX1, esp_pin_y(13)), "5V": (EX1, esp_pin_y(18))}
text(EX0 - 6, esp_pin_y(11) + 16, "RX2", 10, "end", "bold", GREEN)
text(EX0 - 6, esp_pin_y(10) - 8, "TX2", 10, "end", "bold", BLUE)

wire([hole(18, "a"), (col_x(18), 300), (960, 300), (960, ESP["P16"][1]), ESP["P16"]], GREEN)
wire([hole(25, "a"), (col_x(25), 292), (975, 292), (975, ESP["P17"][1]), ESP["P17"]], BLUE)
wire([rail(29, "+"), (1000, RAIL_BOT["+"]), (1000, 705), (1215, 705), (1215, ESP["5V"][1]), ESP["5V"]], RED)
wire([rail(29, "-"), (990, RAIL_BOT["-"]), (990, 718), (1232, 718), (1232, ESP["GND"][1]), ESP["GND"]], BLACK)

# ---------------- Notas ----------------
notes = [
    "1. Ajuste o CH2 para 5,00 V / ~1 A e meça ANTES de ligar as placas.",
    "2. Desconecte o fio azul (ESP32 P17 → D0) ao gravar o Uno pela USB.",
    "3. Nunca ligue D1 (5 V) direto no P16: o divisor entrega ≈ 3,3 V.",
    "4. Pull-down de 100 kΩ: Vout solto → A0 = 0 V → FALHA LM35.",
    "5. 100 nF junto aos pinos do LM35 (+Vs ↔ GND).",
    "6. Lâmpada (CH1) e lógica (CH2) não compartilham GND.",
    "7. Cada placa: USB OU CH2, nunca os dois (GND sempre comum).",
    "8. ESP32: use P16 (RX2) e P17 (TX2). Os pinos RX/TX são da USB.",
    "9. ESP32 é alimentado pelo pino 5V (não há pino VIN nesta placa).",
]
text(680, 745, "Notas", 13, weight="bold")
for i, n in enumerate(notes):
    text(680, 767 + i * 17, n, 12)

add("</svg>")
dest = pathlib.Path(__file__).with_name("montagem.svg")
dest.write_text("\n".join(out), encoding="utf-8")
print(f"Gerado {dest}")
