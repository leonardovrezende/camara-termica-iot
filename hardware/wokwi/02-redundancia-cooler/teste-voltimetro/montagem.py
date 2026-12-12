#!/usr/bin/env python3
"""Gera montagem.svg do teste dos fios do cooler com o voltímetro do Uno (etapa 02).

    python3 hardware/wokwi/02-redundancia-cooler/teste-voltimetro/montagem.py
"""

import pathlib

W, H = 1300, 1000
out = []


def add(s: str) -> None:
    out.append(s)


def text(x, y, s, size=13, anchor="start", weight="normal", color="#1f2937"):
    add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" '
        f'font-weight="{weight}" fill="{color}">{s}</text>')


def wire(points, color, width=3.2, dash=None):
    pts = " ".join(f"{x},{y}" for x, y in points)
    d = f' stroke-dasharray="{dash}"' if dash else ""
    add(f'<polyline points="{pts}" fill="none" stroke="#ffffff" stroke-width="{width + 3.5}" '
        f'stroke-linejoin="round" stroke-linecap="round"/>')
    add(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="{width}"{d} '
        f'stroke-linejoin="round" stroke-linecap="round"/>')
    for x, y in (points[0], points[-1]):
        add(f'<circle cx="{x}" cy="{y}" r="3.6" fill="{color}"/>')


def resistor(x1, y1, x2, y2, label, ly):
    add(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="#6b7280" stroke-width="2"/>')
    mx, my = (x1 + x2) / 2, (y1 + y2) / 2
    add(f'<rect x="{mx - 16}" y="{my - 6}" width="32" height="12" rx="5" fill="#e8d3a8" stroke="#9a7b4f"/>')
    for i, c in enumerate(["#92400e", "#111827", "#eab308"]):
        add(f'<rect x="{mx - 11 + i * 8}" y="{my - 6}" width="4" height="12" fill="{c}"/>')
    text(mx, ly, label, 11, "middle", "bold")


RED, BLACK, BLUE, YELLOW, PURPLE, GREEN = "#dc2626", "#111827", "#2563eb", "#ca8a04", "#9333ea", "#16a34a"

add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
    'font-family="DejaVu Sans, Arial, sans-serif">')
add(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
text(20, 30, "Etapa 02 · teste dos fios do cooler com o voltímetro do Uno (sem multímetro)", 20, weight="bold")
text(20, 52, "Firmware: make -C firmware-atmega flash-diag PORT=/dev/ttyACM1 · leitura: arduino-cli monitor -p /dev/ttyACM1 "
     "-c baudrate=38400", 12, color="#4b5563")
text(20, 70, "Cores: roxo = +12 V (CH2) · preto = GND · verde = nó do divisor → A3 · azul/amarelo = fio do cooler em teste.", 12, color="#4b5563")

# ---------------- Fonte ----------------
add('<rect x="20" y="90" width="300" height="140" rx="8" fill="#f3f4f6" stroke="#374151" stroke-width="2"/>')
text(170, 111, "Fonte DC de bancada", 15, "middle", "bold")
add('<rect x="35" y="120" width="125" height="66" rx="5" fill="#fff" stroke="#d1d5db"/>')
text(97, 140, "CH1: lâmpada", 12, "middle", "bold", "#9ca3af")
text(97, 158, "não usado", 11, "middle", color="#9ca3af")
text(97, 174, "neste teste", 11, "middle", color="#9ca3af")
add('<rect x="180" y="120" width="125" height="66" rx="5" fill="#fff" stroke="#9ca3af"/>')
text(242, 137, "CH2: cooler", 12.5, "middle", "bold")
text(242, 155, "12,0 V", 13, "middle", "bold", PURPLE)
text(242, 171, "limite ~0,8 A", 11, "middle", color="#6b7280")
for x, c, s in ((215, PURPLE, "+"), (270, BLACK, "−")):
    add(f'<circle cx="{x}" cy="208" r="9" fill="{c}"/>')
    text(x, 213, s, 14, "middle", "bold", "#fff")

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


add(f'<rect x="{col_x(3)}" y="{RAIL_TOP["+"] - 19}" width="84" height="13" fill="#f8fafc"/>')
text(col_x(3) + 2, RAIL_TOP["+"] - 9, "+12 V (CH2)", 10.5, weight="bold", color=PURPLE)
add(f'<rect x="{col_x(3)}" y="{RAIL_BOT["+"] - 19}" width="236" height="13" fill="#f8fafc"/>')
text(col_x(3) + 2, RAIL_BOT["+"] - 9, "+ de baixo: 5 V do Uno (não usado no teste)", 10.5, weight="bold", color="#9ca3af")
text(470, BY1 + 15, "GND comum (CH2 −, Uno, cooler)", 10.5, weight="bold", color=BLACK)

wire([(215, 217), (215, 240), (330, 240), (330, RAIL_TOP["+"]), rail_top(1, "+")], PURPLE)
wire([(270, 217), (270, 232), (338, 232), (338, RAIL_TOP["-"]), rail_top(1, "-")], BLACK)
wire([rail_top(1, "-"), (346, RAIL_TOP["-"]), (346, RAIL_BOT["-"]), rail(1, "-")], BLACK, 2.6)

# ---------------- Divisor 100k / 100k ----------------
# Metade de BAIXO, colunas 16/19/22: livres também na montagem completa da etapa 02
C_IN, C_NODE, C_GND = 16, 19, 22
resistor(*hole(C_IN, "g"), *hole(C_NODE, "g"), "100 kΩ", ROW_Y["g"] - 8)
resistor(*hole(C_NODE, "h"), *hole(C_GND, "h"), "100 kΩ", ROW_Y["h"] + 20)
wire([hole(C_GND, "j"), (col_x(C_GND), 530), (col_x(C_GND) + 9, 530), rail(C_GND, "-")], BLACK, 2.6)
text(col_x(C_IN) - 8, ROW_Y["f"] + 4, "entrada →", 10.5, "end", "bold", BLUE)
text(col_x(C_NODE) - 8, ROW_Y["j"] + 4, "nó → A3", 10.5, "end", "bold", GREEN)
add(f'<rect x="{col_x(3) - 4}" y="{ROW_Y["g"] - 12}" width="190" height="40" rx="6" fill="#ecfdf5" stroke="#16a34a"/>')
text(col_x(3) + 4, ROW_Y["g"] + 4, "Divisor ÷2: 12 V no fio vira", 10.5, color="#166534")
text(col_x(3) + 4, ROW_Y["g"] + 19, "6 V no A3 por 100 kΩ (seguro)", 10.5, color="#166534")
add(f'<rect x="{col_x(3) - 4}" y="{ROW_Y["b"] - 12}" width="330" height="40" rx="6" fill="#f1f5f9" stroke="#cbd5e1"/>')
text(col_x(3) + 4, ROW_Y["b"] + 4, "Metade de cima: LM35 e divisor da UART podem", 10.5, color="#64748b")
text(col_x(3) + 4, ROW_Y["b"] + 19, "continuar montados (o teste não usa essas colunas)", 10.5, color="#64748b")

# ---------------- Arduino Uno ----------------
UX0, UY0, UX1, UY1 = 320, 660, 660, 820
add(f'<rect x="{UX0}" y="{UY0}" width="{UX1 - UX0}" height="{UY1 - UY0}" rx="10" fill="#0f766e" stroke="#134e4a" stroke-width="2"/>')
text((UX0 + UX1) / 2, 735, "Arduino Uno (ATmega328P)", 16, "middle", "bold", "#fff")
text((UX0 + UX1) / 2, 755, "USB do computador · rodando o voltímetro (diag/voltimetro.c)", 11, "middle", color="#ccfbf1")
text((UX0 + UX1) / 2, 772, "fio do D0 solto durante a gravação", 11, "middle", color="#ccfbf1")
add(f'<rect x="{UX0 - 34}" y="{UY0 + 20}" width="34" height="26" fill="#94a3b8" stroke="#475569"/>')
text(UX0 - 17, UY0 + 37, "USB", 9.5, "middle", "bold")
UNO = {"GND": (458, UY1), "A3": (620, UY1)}
for name, (x, y) in UNO.items():
    add(f'<rect x="{x - 6}" y="{y - 6}" width="12" height="12" fill="#111827"/>')
    text(x, y - 14, name, 11, "middle", "bold", "#fff")
wire([rail(4, "-"), (col_x(4) + 9, 612), (286, 612), (286, 850), (UNO["GND"][0], 850), UNO["GND"]], BLACK)
wire([hole(C_NODE, "j"), (col_x(C_NODE), 524), (690, 524), (690, 860), (UNO["A3"][0], 860), UNO["A3"]], GREEN)

# ---------------- Cooler + conector Dell ----------------
FX, FY = 1130, 470
add(f'<rect x="{FX - 62}" y="{FY - 40}" width="124" height="124" rx="10" fill="#e5e7eb" stroke="#374151" stroke-width="2"/>')
add(f'<circle cx="{FX}" cy="{FY + 22}" r="50" fill="#d1d5db" stroke="#374151"/>')
for a_ in (0, 72, 144, 216, 288):
    add(f'<ellipse cx="{FX}" cy="{FY - 4}" rx="9" ry="20" fill="#6b7280" transform="rotate({a_} {FX} {FY + 22})"/>')
add(f'<circle cx="{FX}" cy="{FY + 22}" r="12" fill="#374151"/>')
text(FX, FY + 102, "Cooler Delta QUR0812SH", 12, "middle", "bold")
text(FX, FY + 117, "deve girar no máximo (azul solto = 100%)", 10.5, "middle", color="#6b7280")
PIN_X = [FX - 44, FX - 22, FX, FX + 22, FX + 44]
add(f'<rect x="{PIN_X[0] - 14}" y="{FY - 76}" width="{PIN_X[-1] - PIN_X[0] + 28}" height="24" rx="3" fill="#111827"/>')
for x, c, n in zip(PIN_X, (YELLOW, RED, BLACK, BLUE, None), "12345"):
    add(f'<rect x="{x - 4}" y="{FY - 70}" width="8" height="10" fill="{"#e5e7eb" if c else "#4b5563"}"/>')
    text(x, FY - 44, n, 9, "middle", color="#6b7280")
    if c:
        add(f'<line x1="{x}" y1="{FY - 52}" x2="{x}" y2="{FY - 40}" stroke="{c}" stroke-width="3"/>')
TOP = FY - 76
# vermelho -> +12 V (trilho de cima, col 27); preto -> GND (trilho de cima, col 29, comum ao de baixo)
wire([(PIN_X[1], TOP), (PIN_X[1], 240), (col_x(29) + 9, 240), rail_top(29, "+")], RED)
wire([(PIN_X[2], TOP), (PIN_X[2], 350), (1000, 350), (1000, 612), (col_x(29) + 9, 612), rail(29, "-")], BLACK)
# Ponta de prova: azul agora (contínuo) na coluna 20, linha a
wire([(PIN_X[3], TOP), (PIN_X[3], 335), (985, 335), (985, 436), (col_x(C_IN), 436), hole(C_IN, "f")], BLUE)
# amarelo: 2ª medição (tracejado)
wire([(PIN_X[0], TOP), (PIN_X[0], 318), (PIN_X[0] - 46, 318)], YELLOW, 2.6, "6 5")
text(PIN_X[0] + 4, 296, "2ª medição: troque o azul", 10.5, "end", "bold", YELLOW)
text(PIN_X[0] + 4, 310, f"pelo amarelo na coluna {C_IN}", 10.5, "end", "bold", YELLOW)
for i, t in enumerate(("1 amarelo: tacômetro", "2 vermelho: +12 V", "3 preto: GND", "4 azul: PWM", "5: chave (vazio)")):
    text(FX - 62, FY + 140 + i * 15, t, 10, color="#374151")

# Tela esperada
add('<rect x="700" y="870" width="580" height="110" rx="8" fill="#0f172a"/>')
text(712, 890, "arduino-cli monitor -p /dev/ttyACM1 -c baudrate=38400", 11, color="#94a3b8")
text(712, 910, "fio = 0,00 V  (Vcc 4,96 V)  OK ...          ← coluna 16 solta", 11, color="#e2e8f0")
text(712, 928, "fio = 4,71 V  (Vcc 4,96 V)  OK: seguro ...  ← azul: esperado 3,3 a 5 V", 11, color="#86efac")
text(712, 946, "fio = 0,05 V  (Vcc 4,96 V)  OK: seguro ...  ← amarelo: esperado 0 a poucos V", 11, color="#86efac")
text(712, 964, "DUVIDOSO ou PERIGO → não ligue o fio ao Uno", 11, weight="bold", color="#fca5a5")

notes = [
    "1. Ordem: grave o voltímetro → monte o divisor → ligue o CH2 (12,0 V) → encoste o azul → depois o amarelo.",
    "2. Só o vermelho vai nos +12 V. Os outros fios do cooler NUNCA no trilho + de cima.",
    "3. Sem o GND do Uno no trilho − a leitura não faz sentido: confira o fio preto do Uno.",
    "4. Conferir trilhos: ponta na coluna 16 → trilho + de cima deve dar PERIGO (12 V).",
    "5. No fim: desmonte o divisor e regrave o firmware principal (make SIM=0 flash).",
]
text(20, 880, "Notas", 13, weight="bold")
for i, n in enumerate(notes):
    text(20, 900 + 18 * i, n, 11)

add("</svg>")
dest = pathlib.Path(__file__).with_name("montagem.svg")
dest.write_text("\n".join(out), encoding="utf-8")
print(f"Gerado {dest}")
