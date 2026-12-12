#!/usr/bin/env python3
"""Gera montagem.svg (vista de montagem da etapa 02) sem dependências externas.

    python3 hardware/wokwi/02-redundancia-cooler/montagem.py
"""

import pathlib

W, H = 1300, 1010
out = []


def add(s: str) -> None:
    out.append(s)


def text(x, y, s, size=13, anchor="start", weight="normal", color="#1f2937"):
    add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" '
        f'font-weight="{weight}" fill="{color}">{s}</text>')


def wire(points, color, width=3.2):
    """Fio com contorno branco: nos cruzamentos o de cima 'passa por cima' (sem contato)."""
    pts = " ".join(f"{x},{y}" for x, y in points)
    add(f'<polyline points="{pts}" fill="none" stroke="#ffffff" stroke-width="{width + 3.5}" '
        f'stroke-linejoin="round" stroke-linecap="round"/>')
    add(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="{width}" '
        f'stroke-linejoin="round" stroke-linecap="round"/>')
    for x, y in (points[0], points[-1]):
        add(f'<circle cx="{x}" cy="{y}" r="3.6" fill="{color}"/>')


def resistor(x1, y1, x2, y2, bands, label=None, lx=None, ly=None, body=40):
    add(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="#6b7280" stroke-width="2"/>')
    mx, my = (x1 + x2) / 2, (y1 + y2) / 2
    add(f'<rect x="{mx - body / 2}" y="{my - 6}" width="{body}" height="12" rx="5" fill="#e8d3a8" stroke="#9a7b4f"/>')
    step = (body - 12) / 3
    for i, c in enumerate(bands):
        add(f'<rect x="{mx - body / 2 + 5 + i * step}" y="{my - 6}" width="4" height="12" fill="{c}"/>')
    if label:
        text(mx if lx is None else lx, my - 11 if ly is None else ly, label, 11.5,
             "middle" if lx is None else "start", "bold")


RED, BLACK, ORANGE, AMBER, GREEN, BLUE = "#dc2626", "#111827", "#ea580c", "#a16207", "#16a34a", "#2563eb"
PURPLE, VIOLET = "#9333ea", "#0891b2"   # +12 V do cooler, sinal D11 (PWM)
BROWN_BLACK_YELLOW = ["#92400e", "#111827", "#eab308"]   # 100 kΩ
BROWN_BLACK_RED = ["#92400e", "#111827", "#dc2626"]      # 1 kΩ
RED_BLACK_RED = ["#dc2626", "#111827", "#dc2626"]        # 2 kΩ

add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
    'font-family="DejaVu Sans, Arial, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
text(20, 30, "Etapa 02: dois LM35 (redundância) + cooler 12 V com TIP122", 20, weight="bold")
text(20, 52, "Cores: vermelho = +5 V (pino 5V do Uno) · roxo = +12 V (CH2) · preto = GND · laranja/marrom = LM35 1/2 · "
     "verde/azul = UART · ciano = D11 (PWM)", 12, color="#4b5563")
text(20, 70, "Uno e ESP32 alimentados pela USB do computador. ESP32 sem o fio de 5V: só GND, P16 e P17. "
     "Fios com contorno branco que se cruzam NÃO se tocam.", 12, color="#4b5563")

# ---------------- Fonte DC de bancada ----------------
add('<rect x="20" y="90" width="300" height="140" rx="8" fill="#f3f4f6" stroke="#374151" stroke-width="2"/>')
text(170, 111, "Fonte DC de bancada", 15, "middle", "bold")
add('<rect x="35" y="120" width="125" height="66" rx="5" fill="#fff" stroke="#9ca3af"/>')
text(97, 137, "CH1: lâmpada", 12.5, "middle", "bold")
text(97, 155, "30,7 V · ~0,23 A", 12, "middle")
text(97, 171, "(sempre ligada)", 11, "middle", color="#6b7280")
add('<rect x="180" y="120" width="125" height="66" rx="5" fill="#fff" stroke="#9ca3af"/>')
text(242, 137, "CH2: cooler", 12.5, "middle", "bold")
text(242, 155, "12,0 V", 13, "middle", "bold", PURPLE)
text(242, 171, "limite ~0,5 A", 11, "middle", color="#6b7280")
for x, c, s in ((70, RED, "+"), (125, BLACK, "−"), (215, PURPLE, "+"), (270, BLACK, "−")):
    add(f'<circle cx="{x}" cy="208" r="9" fill="{c}"/>')
    text(x, 213, s, 14, "middle", "bold", "#fff")

add('<circle cx="97" cy="310" r="30" fill="#fef3c7" stroke="#b45309" stroke-width="2"/>')
add('<path d="M82 310 q7 -16 15 0 q7 16 15 0" fill="none" stroke="#b45309" stroke-width="2"/>')
wire([(70, 217), (70, 310), (67, 310)], RED, 2.6)
wire([(125, 217), (125, 310), (127, 310)], BLACK, 2.6)
text(97, 362, "Lâmpada halógena 60 W", 12, "middle", "bold")
text(97, 378, "~7 W na bancada · fora da malha", 11, "middle", color="#6b7280")
text(97, 394, "sem ligação com o GND das placas", 11, "middle", color="#6b7280")

# ---------------- Protoboard ----------------
BX0, BX1, BY0, BY1 = 350, 920, 250, 580
add(f'<rect x="{BX0}" y="{BY0}" width="{BX1 - BX0}" height="{BY1 - BY0}" rx="8" fill="#f8fafc" stroke="#94a3b8" stroke-width="2"/>')


def col_x(c):
    return 380 + (c - 1) * 18


ROW_Y = {r: 330 + i * 20 for i, r in enumerate("abcde")}
ROW_Y.update({r: 448 + i * 16 for i, r in enumerate("fghij")})
RAIL_TOP = {"+": 266, "-": 284}
RAIL_BOT = {"+": 546, "-": 564}

for rails in (RAIL_TOP, RAIL_BOT):
    for sign, y in rails.items():
        color = (PURPLE if rails is RAIL_TOP else RED) if sign == "+" else BLUE
        add(f'<line x1="{BX0 + 22}" y1="{y - 8}" x2="{BX1 - 10}" y2="{y - 8}" stroke="{color}" stroke-width="1.2" opacity="0.7"/>')
        for c in range(1, 30):
            add(f'<rect x="{col_x(c) + 7}" y="{y - 2}" width="4" height="4" fill="#9ca3af"/>')
        text(BX0 + 8, y + 4, "+" if sign == "+" else "−", 13, "middle", "bold", color)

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


def rail_top(c, sign):
    return (col_x(c) + 9, RAIL_TOP[sign])


# ---------------- CH2 (12 V) -> trilhos de cima; GND comum entre os trilhos ----------------
wire([(215, 217), (215, 240), (330, 240), (330, RAIL_TOP["+"]), rail_top(1, "+")], PURPLE)
wire([(270, 217), (270, 232), (338, 232), (338, RAIL_TOP["-"]), rail_top(1, "-")], BLACK)
wire([rail_top(1, "-"), (346, RAIL_TOP["-"]), (346, RAIL_BOT["-"]), rail(1, "-")], BLACK, 2.6)
# Rótulos dos trilhos em trechos sem fios
add(f'<rect x="{col_x(24) + 2}" y="{RAIL_TOP["+"] - 19}" width="84" height="13" fill="#f8fafc"/>')
text(col_x(24) + 4, RAIL_TOP["+"] - 9, "+12 V (CH2)", 10.5, weight="bold", color=PURPLE)
add(f'<rect x="{col_x(16) + 2}" y="{RAIL_BOT["+"] - 19}" width="76" height="13" fill="#f8fafc"/>')
text(col_x(16) + 4, RAIL_BOT["+"] - 9, "+5 V (Uno)", 10.5, weight="bold", color=RED)
text(col_x(16) + 4, BY1 + 13, "GND comum", 10.5, weight="bold", color=BLACK)

# ---------------- Dois LM35 lado a lado (dentro da câmara, ligados por fios) ----------------
LM35 = [  # (nome, Vs, Vout, GND, cor do sinal, pino do Uno)
    ("LM35 1", 2, 4, 6, ORANGE, "A0"),
    ("LM35 2", 8, 10, 12, AMBER, "A2"),
]
text(col_x(2) - 20, 98, "Dois LM35 lado a lado dentro da câmara (face plana para frente, pinos para baixo)",
     12, weight="bold")
for name, c_vs, c_vo, c_gnd, sig, pin in LM35:
    lx = col_x(c_vo)
    add(f'<path d="M{lx - 26} 160 h52 v-12 a26 26 0 0 0 -52 0 z" fill="#1f2937"/>')
    text(lx, 156, name.replace("LM35 ", "#"), 11, "middle", "bold", "#fff")
    text(lx, 122, f"{name} → {pin}", 11, "middle", "bold", sig)
    for c, color, label in ((c_vs, RED, "+Vs"), (c_vo, sig, "Vout"), (c_gnd, BLACK, "GND")):
        x = col_x(c)
        add(f'<line x1="{x}" y1="160" x2="{x}" y2="178" stroke="#9ca3af" stroke-width="3"/>')
        text(x, 191, label, 9, "middle", "bold", color)
        wire([(x, 196), hole(c, "a")], color, 2.6)
    # 100 nF entre +Vs e GND (linha b)
    x1, cy = hole(c_vs, "b")
    x2, _ = hole(c_gnd, "b")
    add(f'<line x1="{x1}" y1="{cy}" x2="{x2}" y2="{cy}" stroke="#6b7280" stroke-width="2"/>')
    add(f'<ellipse cx="{(x1 + x2) / 2}" cy="{cy}" rx="9" ry="7" fill="#f59e0b" stroke="#92400e"/>')
    # pull-down 100 kΩ entre Vout e GND (linha d)
    resistor(*hole(c_vo, "d"), *hole(c_gnd, "d"), BROWN_BLACK_YELLOW, body=28)
    # +Vs e GND para os trilhos de baixo (5 V do Uno)
    wire([hole(c_vs, "e"), rail(c_vs, "+")], RED, 2.4)
    wire([hole(c_gnd, "e"), rail(c_gnd, "-")], BLACK, 2.4)
text(col_x(13) + 2, ROW_Y["b"] + 4, "100 nF", 10, weight="bold", color="#92400e")
text(col_x(13) + 2, ROW_Y["d"] + 4, "100 kΩ", 10, weight="bold")

# ---------------- Divisor 1 kΩ / 2 kΩ (Uno TX 5 V -> ESP32 P16 3,3 V) ----------------
C_D1, C_NODE, C_DIVG, C_P17 = 15, 18, 21, 23
resistor(*hole(C_D1, "c"), *hole(C_NODE, "c"), BROWN_BLACK_RED, "1 kΩ", ly=ROW_Y["c"] - 9)
resistor(*hole(C_NODE, "d"), *hole(C_DIVG, "d"), RED_BLACK_RED, "2 kΩ", col_x(C_DIVG) + 6, ROW_Y["d"] + 4)
wire([hole(C_DIVG, "e"), rail(C_DIVG, "-")], BLACK, 2.4)

# ---------------- Cooler: TIP122 + 1N4007 (metade de baixo, colunas 24..30) ----------------
C_IN, C_B, C_C, C_E, C_K = 24, 27, 28, 29, 30
resistor(*hole(C_IN, "h"), *hole(C_B, "h"), BROWN_BLACK_RED, body=30)
add(f'<rect x="{col_x(C_IN) + 10}" y="{ROW_Y["g"] - 9}" width="30" height="12" fill="#f8fafc"/>')
text(col_x(C_IN) + 25, ROW_Y["g"] + 1, "1 kΩ", 10, "middle", "bold")
tx = col_x(C_C)
add(f'<rect x="{tx - 26}" y="{ROW_Y["f"] - 38}" width="52" height="30" rx="2" fill="#374151"/>')
add(f'<rect x="{tx - 26}" y="{ROW_Y["f"] - 46}" width="52" height="10" fill="#9ca3af"/>')
text(tx, ROW_Y["f"] - 19, "TIP122", 9.5, "middle", "bold", "#fff")
for c, n in ((C_B, "B"), (C_C, "C"), (C_E, "E")):
    add(f'<line x1="{col_x(c)}" y1="{ROW_Y["f"] - 8}" x2="{col_x(c)}" y2="{ROW_Y["f"]}" stroke="#6b7280" stroke-width="2.5"/>')
# 1N4007: ânodo no coletor (col 28, linha i), cátodo (faixa) na col 30 -> +12 V
dx1, dy = hole(C_C, "i")
dx2, _ = hole(C_K, "i")
add(f'<line x1="{dx1}" y1="{dy}" x2="{dx2}" y2="{dy}" stroke="#6b7280" stroke-width="2"/>')
add(f'<rect x="{(dx1 + dx2) / 2 - 12}" y="{dy - 5}" width="24" height="10" rx="2" fill="#1f2937"/>')
add(f'<rect x="{(dx1 + dx2) / 2 + 6}" y="{dy - 5}" width="4" height="10" fill="#e5e7eb"/>')
wire([rail_top(C_K, "+"), (col_x(C_K) + 9, 300), (col_x(C_K), 300), hole(C_K, "f")], PURPLE, 2.6)
wire([hole(C_E, "j"), rail(C_E, "-")], BLACK, 2.4)

# ---------------- Arduino Uno ----------------
UX0, UY0, UX1, UY1 = 320, 660, 660, 820
add(f'<rect x="{UX0}" y="{UY0}" width="{UX1 - UX0}" height="{UY1 - UY0}" rx="10" fill="#0f766e" stroke="#134e4a" stroke-width="2"/>')
text((UX0 + UX1) / 2, 748, "Arduino Uno (ATmega328P)", 16, "middle", "bold", "#fff")
text((UX0 + UX1) / 2, 768, "alimentado pela USB · pino 5V → trilho + de baixo", 11.5, "middle", color="#ccfbf1")
UNO = {"D11": (470, UY0), "D1": (614, UY0), "D0": (640, UY0),
       "5V": (420, UY1), "GND": (458, UY1), "A0": (548, UY1), "A2": (596, UY1)}
for name, (x, y) in UNO.items():
    add(f'<rect x="{x - 6}" y="{y - 6}" width="12" height="12" fill="#111827"/>')
    text(x, y + 24 if y == UY0 else y - 14, name, 11, "middle", "bold", "#fff")
text(UNO["D1"][0] - 14, UY0 + 42, "TX", 9.5, "middle", color="#ccfbf1")
text(UNO["D0"][0] + 4, UY0 + 42, "RX", 9.5, "middle", color="#ccfbf1")
text(UNO["D11"][0], UY0 + 42, "PWM", 9.5, "middle", color="#ccfbf1")

wire([rail(2, "+"), (col_x(2) + 9, 600), (300, 600), (300, 840), (UNO["5V"][0], 840), UNO["5V"]], RED)
wire([rail(4, "-"), (col_x(4) + 9, 612), (286, 612), (286, 854), (UNO["GND"][0], 854), UNO["GND"]], BLACK)
# Vout dos LM35 saem pelo canal central para a esquerda e descem até A0 / A2
wire([hole(10, "e"), (col_x(10), 433), (256, 433), (256, 884), (UNO["A2"][0], 884), UNO["A2"]], AMBER)
wire([hole(4, "e"), (col_x(4), 425), (271, 425), (271, 869), (UNO["A0"][0], 869), UNO["A0"]], ORANGE)
wire([hole(C_D1, "e"), (col_x(C_D1), 630), (UNO["D1"][0], 630), UNO["D1"]], GREEN)
wire([hole(C_P17, "e"), (col_x(C_P17), 642), (UNO["D0"][0], 642), UNO["D0"]], BLUE)
wire([hole(C_IN, "j"), (col_x(C_IN), 620), (UNO["D11"][0], 620), UNO["D11"]], VIOLET)

# ---------------- Cooler 12 V ----------------
FX, FY = 880, 690
add(f'<rect x="{FX - 52}" y="{FY - 52}" width="104" height="104" rx="10" fill="#e5e7eb" stroke="#374151" stroke-width="2"/>')
add(f'<circle cx="{FX}" cy="{FY}" r="42" fill="#d1d5db" stroke="#374151"/>')
for a in (0, 120, 240):
    add(f'<ellipse cx="{FX}" cy="{FY - 22}" rx="10" ry="20" fill="#6b7280" transform="rotate({a} {FX} {FY})"/>')
add(f'<circle cx="{FX}" cy="{FY}" r="10" fill="#374151"/>')
text(FX, FY + 70, "Cooler 12 V", 12.5, "middle", "bold")
text(FX, FY + 86, "fio vermelho/+ e preto/−", 10.5, "middle", color="#6b7280")
wire([hole(C_K, "j"), (col_x(C_K), 600), (FX + 30, 600), (FX + 30, FY - 52)], PURPLE)
wire([hole(C_C, "j"), (col_x(C_C), 590), (FX - 30, 590), (FX - 30, FY - 52)], BLACK)
text(FX + 36, FY - 58, "+", 13, weight="bold", color=PURPLE)
text(FX - 46, FY - 58, "−", 13, weight="bold", color=BLACK)

# ---------------- ESP32 NodeMCU ESP-32S (vista por baixo, como na foto) ----------------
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
text((EX0 + EX1) / 2, EY0 - 9, "vista por baixo · USB do computador", 11, "middle", color="#6b7280")
USED = {("L", 10): BLUE, ("L", 11): GREEN, ("R", 13): BLACK}
for side, names, x in (("L", LEFT, EX0), ("R", RIGHT, EX1)):
    for i, name in enumerate(names):
        y = esp_pin_y(i)
        color = USED.get((side, i))
        add(f'<rect x="{x - 5}" y="{y - 5}" width="10" height="10" fill="{color or "#9ca3af"}"/>')
        tx_, anchor = (x + 10, "start") if side == "L" else (x - 10, "end")
        text(tx_, y + 4, name, 10.5 if color else 9.5, anchor, "bold" if color else "normal", color or "#64748b")
        if name in ("TX", "RX"):
            text(tx_ + 22, y + 4, "← USB, não usar", 9, color="#dc2626")
        if name == "5V":
            text(tx_ - 22, y + 4, "desligado →", 9, "end", color="#dc2626")
ESP = {"P16": (EX0, esp_pin_y(11)), "P17": (EX0, esp_pin_y(10)), "GND": (EX1, esp_pin_y(13))}
text(EX0 - 6, esp_pin_y(11) + 16, "RX2", 10, "end", "bold", GREEN)
text(EX0 - 6, esp_pin_y(10) - 8, "TX2", 10, "end", "bold", BLUE)

wire([hole(C_NODE, "a"), (col_x(C_NODE), 236), (960, 236), (960, ESP["P16"][1]), ESP["P16"]], GREEN)
wire([hole(C_P17, "a"), (col_x(C_P17), 228), (975, 228), (975, ESP["P17"][1]), ESP["P17"]], BLUE)
wire([rail(29, "-"), (995, RAIL_BOT["-"]), (995, 718), (1232, 718), (1232, ESP["GND"][1]), ESP["GND"]], BLACK)
text(col_x(C_NODE) + 6, ROW_Y["a"] + 4, "← nó ≈ 3,3 V", 10.5, weight="bold", color=GREEN)

# ---------------- Notas ----------------
notes = [
    "1. ANTES de ligar: CH2 em 12,0 V / ~0,5 A com a saída desligada; meça 12 V no trilho + de CIMA",
    "    e 5 V no trilho + de BAIXO. Os dois + nunca se encontram (12 V no 5V queima Uno e LM35s).",
    "2. TIP122 de frente (texto visível): B, C, E da esquerda para a direita (colunas 27, 28, 29).",
    "3. 1N4007: faixa (cátodo) do lado do +12 V. Invertido, curto-circuita o CH2 quando o D11 liga.",
    "4. Os GNDs se juntam: CH2 −, trilho − de cima, trilho − de baixo, Uno e ESP32 (fio GND comum).",
    "5. LM35 1 → A0 e LM35 2 → A2, lado a lado. Cada um: 100 nF (+Vs↔GND) e 100 kΩ (Vout↔GND).",
    "6. Desconecte o fio azul (P17 → D0) ao gravar o Uno pela USB. D1 nunca direto no P16.",
    "7. Lâmpada (CH1) não compartilha GND com nada.",
]
text(680, 812, "Notas", 13, weight="bold")
for i, n in enumerate(notes):
    text(680, 832 + i * 17, n, 11.5)

add("</svg>")
dest = pathlib.Path(__file__).with_name("montagem.svg")
dest.write_text("\n".join(out), encoding="utf-8")
print(f"Gerado {dest}")
