#!/usr/bin/env python3
"""Gera 3 guias limpos e minimalistas de montagem física em UMA ÚNICA protoboard de 840 pontos:

    python3 hardware/montagem/montagem.py

Saídas:
  - pet-delta.svg    : Bancada PET (só fonte PET) + Cooler Delta 80 mm + Servo MG996R
  - pet-foxconn.svg  : Bancada PET (só fonte PET) + Cooler Foxconn 92 mm + Servo MG996R
  - lab-completo.svg : Lab (3x Keithley + Lâmpada isolada) + Delta 80 mm + Servo MG996R

Arquitetura minimalista (só os 10 requisitos obrigatórios · 12/20 pinos do Uno):
  - 1 única protoboard de 840 pontos (64 col. físicas: 2 sem nº + 1..60 + 2 sem nº).
  - Trilho superior: 100% LIVRE (12 V do cooler e 6 V do MG996R vão DIRETO da fonte).
  - Trilho inferior: +5 V e GND comum (com ponte 'W' 29->32) p/ Uno, ESP32, LM35 e painel.
  - Apenas 6 resistores no circuito inteiro: 100 kΩ (LM35), 1 kΩ / 2 kΩ (UART),
    1 kΩ + 2×100 Ω (cooler) e 330 Ω (servo).
"""

import html
import pathlib

W, H = 1560, 1030

RED, BLACK, ORANGE, AMBER, GREEN, BLUE = "#dc2626", "#111827", "#ea580c", "#a16207", "#16a34a", "#2563eb"
PURPLE, CYAN, YELLOW = "#9333ea", "#0891b2", "#ca8a04"
PINK, INDIGO, TEAL, SLATE, BROWN = "#db2777", "#4f46e5", "#0d9488", "#475569", "#78350f"

BROWN_BLACK_YELLOW = ["#92400e", "#111827", "#eab308"]   # 100 kΩ
BROWN_BLACK_RED = ["#92400e", "#111827", "#dc2626"]      # 1 kΩ
BROWN_BLACK_BROWN = ["#92400e", "#111827", "#92400e"]    # 100 Ω
RED_BLACK_RED = ["#dc2626", "#111827", "#dc2626"]        # 2 kΩ
ORANGE_ORANGE_BROWN = ["#ea580c", "#ea580c", "#92400e"]  # 330 Ω

# UMA ÚNICA protoboard de 840 pontos (topo livre + a..j + trilho 5V/GND embaixo)
BX0, BX1 = 380, 1545
STEP = 17.2
BY0, BY1 = 198, 462
RAIL_TOP = {"+": 214, "-": 230}  # Trilho superior: 100% LIVRE!
RAIL_BOT = {"+": 428, "-": 444}  # Trilho inferior: +5 V e GND (ponte 'W' 29->32)
PB_ROW = {r: 262 + i * 13.5 for i, r in enumerate("abcde")}
PB_ROW.update({r: 345 + i * 13.5 for i, r in enumerate("fghij")})


def col_x(c):
    """c = número gravado na borda a-e (1..60); c=-1,0 antes do '1' e 61,62 após o '60'."""
    return 412 + (c + 1) * STEP


def h(c, r):
    return (col_x(c), PB_ROW[r])


def rb(c, s):
    return (col_x(c), RAIL_BOT[s])


def render(mode: str, cooler: str, filename: str) -> None:
    """mode: 'pet' | 'lab'; cooler: 'delta' | 'foxconn'."""
    is_lab = (mode == "lab")
    is_delta = (cooler == "delta")
    out = []

    def add(s: str) -> None:
        out.append(s)

    def text(x, y, s, size=13, anchor="start", weight="normal", color="#1f2937"):
        add(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}" '
            f'font-weight="{weight}" fill="{color}">{html.escape(str(s))}</text>')

    def wire(points, color, width=2.4):
        pts = " ".join(f"{x},{y}" for x, y in points)
        add(f'<polyline points="{pts}" fill="none" stroke="#ffffff" stroke-width="{width + 2.8}" '
            f'stroke-linejoin="round" stroke-linecap="round"/>')
        add(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="{width}" '
            f'stroke-linejoin="round" stroke-linecap="round"/>')
        for x, y in (points[0], points[-1]):
            add(f'<circle cx="{x}" cy="{y}" r="3.0" fill="{color}"/>')

    def resistor_h(x1, y1, x2, y2, bands, body=26):
        add(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="#6b7280" stroke-width="1.8"/>')
        mx, my = (x1 + x2) / 2, (y1 + y2) / 2
        add(f'<rect x="{mx - body / 2}" y="{my - 5}" width="{body}" height="10" rx="3.5" fill="#e8d3a8" stroke="#9a7b4f"/>')
        step = (body - 8) / 3
        for i, c in enumerate(bands):
            add(f'<rect x="{mx - body / 2 + 3.5 + i * step}" y="{my - 5}" width="3.2" height="10" fill="{c}"/>')

    def resistor_v(x, y1, y2, bands, body=24):
        add(f'<line x1="{x}" y1="{y1}" x2="{x}" y2="{y2}" stroke="#6b7280" stroke-width="1.8"/>')
        my = (y1 + y2) / 2
        add(f'<rect x="{x - 5}" y="{my - body / 2}" width="10" height="{body}" rx="3.5" fill="#e8d3a8" stroke="#9a7b4f"/>')
        step = (body - 8) / 3
        for i, c in enumerate(bands):
            add(f'<rect x="{x - 5}" y="{my - body / 2 + 3.5 + i * step}" width="10" height="3.2" fill="{c}"/>')

    cooler_title = "Cooler Delta 80 mm (Dell 5 pinos)" if is_delta else "Cooler Foxconn 92 mm (Intel 4 pinos)"
    env_title = "Laboratório (3× Keithley + Lâmpada)" if is_lab else "Bancada PET (só fonte do PET · sem lâmpada)"

    add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
        'font-family="DejaVu Sans, Arial, sans-serif">')
    add(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
    text(20, 30, f"Montagem Minimalista (1 Protoboard) — {env_title} · {cooler_title}", 17.5, weight="bold")
    text(20, 50, "Apenas UMA protoboard de 840 pts e 6 resistores no circuito inteiro · 12 V (cooler) e 6,0 V (MG996R) vão DIRETO da fonte (trilho superior livre!).", 11.2, color="#4b5563")
    text(20, 67, "12/20 pinos do Uno (só os 10 requisitos): LCD I2C (A4/A5), Encoder (D2–D4), Cooler (D9/D10), Servo MG996R (D11), LM35 (A0), Porta (A1). Livres: D5–D8, D12, D13, A2, A3.", 10.6, color="#4b5563")

    # ================ COLUNA ESQUERDA: FONTE + SERVO DIRETO + COOLER DIRETO ================
    if not is_lab:
        add('<rect x="20" y="84" width="305" height="164" rx="8" fill="#f3f4f6" stroke="#374151" stroke-width="2"/>')
        text(172, 102, "Fonte Multi-output do PET (ordem física real)", 11.2, "middle", "bold")
        add('<rect x="28" y="110" width="92" height="56" rx="5" fill="#fff7ed" stroke="#ea580c"/>')
        text(74, 125, "SLAVE", 9.4, "middle", "bold", ORANGE)
        text(74, 140, "6,0 V · 2,5 A", 9.2, "middle", "bold", ORANGE)
        text(74, 154, "Direto no MG996R", 8.0, "middle", color="#6b7280")
        add('<rect x="126" y="110" width="92" height="56" rx="5" fill="#faf5ff" stroke="#9333ea"/>')
        text(172, 125, "MASTER", 9.4, "middle", "bold", PURPLE)
        text(172, 140, "12,0 V · 0,8 A", 9.2, "middle", "bold", PURPLE)
        text(172, 154, "Direto no Cooler", 8.0, "middle", color="#6b7280")
        add('<rect x="224" y="110" width="92" height="56" rx="5" fill="#fef2f2" stroke="#dc2626"/>')
        text(270, 125, "5V / 3A fixo", 9.4, "middle", "bold", RED)
        text(270, 140, "5,0 V", 9.2, "middle", "bold", RED)
        text(270, 154, "Trilho inferior", 8.0, "middle", color="#6b7280")
        text(172, 180, "TRACKING solto (INDEP) · NÃO usar os 2 bornes amarelos!", 8.4, "middle", "bold", "#dc2626")
        text(172, 192, "Unir os 3 bornes PRETOS '−' na fonte (estrela de GND)", 8.3, "middle", "bold", "#111827")

        P_SRV_G, P_SRV_P = 44, 100
        P_FAN_G, P_FAN_P = 142, 198
        P_5V_G, P_5V_P = 244, 292
        for x, c, s in ((P_SRV_G, BLACK, "−"), (P_SRV_P, ORANGE, "+"),
                        (P_FAN_G, BLACK, "−"), (P_FAN_P, PURPLE, "+"),
                        (P_5V_G, BLACK, "−"), (P_5V_P, RED, "+")):
            add(f'<circle cx="{x}" cy="210" r="7.5" fill="{c}"/>')
            text(x, 214.2, s, 12, "middle", "bold", "#fff")
        for gx in (72, 170):
            add(f'<circle cx="{gx}" cy="210" r="6.5" fill="#fde047" stroke="#ca8a04" stroke-width="1.4"/>')
            text(gx, 214, "×", 12, "middle", "bold", "#b91c1c")
        text(72, 232, "SLAVE (6V)", 8.4, "middle", "bold", ORANGE)
        text(170, 232, "MASTER (12V)", 8.4, "middle", "bold", PURPLE)
        text(268, 232, "5V / 3A", 8.4, "middle", "bold", RED)
    else:
        add('<rect x="20" y="84" width="305" height="164" rx="8" fill="#f3f4f6" stroke="#374151" stroke-width="2"/>')
        text(172, 102, "Keithley 1 (2231A-30-3) — 3 Canais (GND estrela)", 10.8, "middle", "bold")
        add('<rect x="28" y="110" width="92" height="56" rx="5" fill="#faf5ff" stroke="#9333ea"/>')
        text(74, 125, "CH1: Cooler", 9.2, "middle", "bold", PURPLE)
        text(74, 140, "12,00 V · 0,80 A", 8.8, "middle", "bold", PURPLE)
        text(74, 154, "Direto no Delta", 8.0, "middle", color="#6b7280")
        add('<rect x="126" y="110" width="92" height="56" rx="5" fill="#fff7ed" stroke="#ea580c"/>')
        text(172, 125, "CH2: MG996R", 9.2, "middle", "bold", ORANGE)
        text(172, 140, "6,00 V · 2,50 A", 8.8, "middle", "bold", ORANGE)
        text(172, 154, "Direto no Servo", 8.0, "middle", color="#6b7280")
        add('<rect x="224" y="110" width="92" height="56" rx="5" fill="#fef2f2" stroke="#dc2626"/>')
        text(270, 125, "CH3: Uno/ESP", 9.2, "middle", "bold", RED)
        text(270, 140, "5,00 V · 1,20 A", 8.8, "middle", "bold", RED)
        text(270, 154, "Trilho inferior", 8.0, "middle", color="#6b7280")
        text(172, 180, "Aperte Output OFF antes de plugar USB no Uno/ESP32", 8.6, "middle", "bold", "#dc2626")
        text(172, 192, "Unir CH1 '−' ↔ CH2 '−' ↔ CH3 '−' na própria fonte", 8.3, "middle", "bold", "#111827")

        P_FAN_P, P_FAN_G = 52, 96
        P_SRV_P, P_SRV_G = 150, 194
        P_5V_P, P_5V_G = 248, 292
        for x, c, s in ((P_FAN_P, PURPLE, "+"), (P_FAN_G, BLACK, "−"),
                        (P_SRV_P, ORANGE, "+"), (P_SRV_G, BLACK, "−"),
                        (P_5V_P, RED, "+"), (P_5V_G, BLACK, "−")):
            add(f'<circle cx="{x}" cy="210" r="7.5" fill="{c}"/>')
            text(x, 214.2, s, 12, "middle", "bold", "#fff")
        text(74, 232, "CH1 (12 V)", 8.5, "middle", "bold", PURPLE)
        text(172, 232, "CH2 (6 V)", 8.5, "middle", "bold", ORANGE)
        text(270, 232, "CH3 (5 V)", 8.5, "middle", "bold", RED)

    # Estrela de GND nos 3 bornes '−' na saída da fonte
    gnd_min, gnd_max = min(P_SRV_G, P_FAN_G, P_5V_G), max(P_SRV_G, P_FAN_G, P_5V_G)
    for gx in (P_SRV_G, P_FAN_G, P_5V_G):
        wire([(gx, 218), (gx, 256)], BLACK, 2.5)
    wire([(gnd_min, 256), (gnd_max, 256)], BLACK, 2.8)
    for gx in (P_SRV_G, P_FAN_G, P_5V_G):
        add(f'<circle cx="{gx}" cy="256" r="4" fill="{BLACK}"/>')

    # ---------------- SERVO TOWERPRO MG996R (direto da fonte 6,0 V!) ----------------
    add('<rect x="20" y="286" width="305" height="146" rx="8" fill="#fff7ed" stroke="#ea580c" stroke-width="2"/>')
    add('<rect x="34" y="310" width="44" height="62" rx="4" fill="#1f2937" stroke="#0f172a" stroke-width="1.6"/>')
    add('<rect x="40" y="340" width="32" height="18" rx="2" fill="#be185d"/>')
    text(56, 352, "MG996R", 6.5, "middle", "bold", "#fff")
    add('<rect x="22" y="320" width="68" height="10" rx="5" fill="#374151" stroke="#111827"/>')
    add('<circle cx="56" cy="325" r="5.5" fill="#6b7280" stroke="#111827"/>')
    text(102, 310, "Servo MG996R (Tampa Superior)", 11.2, "start", "bold", "#9a3412")
    text(102, 327, "Potência DIRETA da fonte (6,0 V · 2,5 A)", 9.2, "start", "bold", "#c2410c")
    text(102, 344, "• Vermelho (+6 V): direto no '+' de 6 V", 8.8, "start", color="#334155")
    text(102, 359, "• Marrom (GND): direto no '−' de 6 V", 8.8, "start", color="#334155")
    text(102, 374, "• Laranja (PWM): col. 36 (330 Ω) → D11", 8.8, "start", color="#334155")
    text(102, 392, "Opcional: 470 µF (≥10 V) entre +6 V e GND", 8.4, "start", color="#1e40af")
    text(102, 408, "Calibrar ângulo fechado antes de travar haste", 8.3, "start", color="#7c2d12")
    wire([(P_SRV_P, 218), (P_SRV_P, 286)], ORANGE, 2.7)
    wire([(P_SRV_G, 256), (P_SRV_G, 286)], BROWN, 2.5)

    # ---------------- COOLER (direto da fonte 12,0 V!) ----------------
    add('<rect x="20" y="456" width="305" height="196" rx="8" fill="#f8fafc" stroke="#7c3aed" stroke-width="2"/>')
    FX, FY = 84, 536
    add(f'<rect x="{FX - 46}" y="{FY - 46}" width="92" height="92" rx="8" fill="#e5e7eb" stroke="#374151" stroke-width="1.8"/>')
    add(f'<circle cx="{FX}" cy="{FY}" r="36" fill="#d1d5db" stroke="#374151"/>')
    for a_ in (0, 51, 103, 154, 206, 257, 309):
        add(f'<ellipse cx="{FX}" cy="{FY - 18}" rx="6" ry="15" fill="#6b7280" transform="rotate({a_} {FX} {FY})"/>')
    add(f'<circle cx="{FX}" cy="{FY}" r="10" fill="#374151"/>')
    if is_delta:
        text(144, 480, "Cooler Delta QUR0812SH (80 mm)", 10.6, "start", "bold", "#5b21b6")
        text(144, 496, "12 V · 0,50 A · Conector Dell 5 pinos", 8.8, "start", "bold", "#6d28d9")
        cooler_lines = [
            ("1 amarelo", "tac. → 1 kΩ → Uno D9", YELLOW),
            ("2 vermelho", "+12 V DIRETO da fonte", RED),
            ("3 preto", "GND DIRETO da fonte", BLACK),
            ("4 azul", "PWM → 2×100 Ω → Uno D10", BLUE),
            ("5 vazio", "chave mecânica (nada)", "#64748b"),
        ]
        for i, (pin_t, dst_t, col_t) in enumerate(cooler_lines):
            text(144, 518 + i * 18, f"{pin_t}:", 8.7, "start", "bold", col_t)
            text(204, 518 + i * 18, dst_t, 8.6, "start", color="#334155")
        text(172, 622, "Alimentação 12 V DIRETA (sem passar pela protoboard!)", 8.8, "middle", "bold", "#5b21b6")
        text(172, 638, "Na caixa: soltar os 4 parafusos do dissipador de alumínio", 8.2, "middle", color="#475569")
        tach_color = YELLOW
    else:
        text(144, 480, "Cooler Foxconn PVA092G12H (92 mm)", 10.2, "start", "bold", "#5b21b6")
        text(144, 496, "12 V · 0,40 A · Conector marrom 4 pinos", 8.6, "start", "bold", "#6d28d9")
        cooler_lines = [
            ("1 preto", "GND DIRETO da fonte", BLACK),
            ("2 amarelo", "+12 V DIRETO da fonte", AMBER),
            ("3 verde", "tac. → 1 kΩ → Uno D9", GREEN),
            ("4 azul", "PWM → 2×100 Ω → Uno D10", BLUE),
        ]
        for i, (pin_t, dst_t, col_t) in enumerate(cooler_lines):
            text(144, 522 + i * 20, f"{pin_t}:", 8.8, "start", "bold", col_t)
            text(202, 522 + i * 20, dst_t, 8.6, "start", color="#334155")
        text(172, 622, "Alimentação 12 V DIRETA (sem passar pela protoboard!)", 8.8, "middle", "bold", "#5b21b6")
        text(172, 638, "Atenção: amarelo aqui é +12 V (no Delta era tacômetro!)", 8.2, "middle", "bold", "#b91c1c")
        tach_color = GREEN

    wire([(P_FAN_P, 218), (P_FAN_P, 268), (336, 268), (336, 442), (198, 442), (198, 456)], PURPLE, 2.7)
    wire([(P_FAN_G, 256), (344, 256), (344, 449), (142, 449), (142, 456)], BLACK, 2.5)

    # ================ UMA ÚNICA PROTOBOARD DE 840 PONTOS ================
    add(f'<rect x="{BX0}" y="{BY0}" width="{BX1 - BX0}" height="{BY1 - BY0}" rx="8" fill="#f8fafc" stroke="#94a3b8" stroke-width="2"/>')
    text(col_x(23), 124, "UMA ÚNICA protoboard de 840 pts (64 col. físicas: 2 sem nº + 1..60 + 2 sem nº · ponte 'W' 29→32 só no trilho de baixo)", 10.4, "start", "bold", "#1e293b")

    def draw_rail(y, sign, color, label_w=True, muted=False):
        x_l_beg, x_l_end = col_x(1) - 2, col_x(29) + 6
        x_r_beg, x_r_end = col_x(32) - 2, col_x(60) + 6
        op = "0.25" if muted else "0.75"
        add(f'<line x1="{x_l_beg}" y1="{y - 5.5}" x2="{x_l_end}" y2="{y - 5.5}" stroke="{color}" stroke-width="1.2" opacity="{op}"/>')
        add(f'<line x1="{x_r_beg}" y1="{y - 5.5}" x2="{x_r_end}" y2="{y - 5.5}" stroke="{color}" stroke-width="1.2" opacity="{op}"/>')
        fill_hole = "#cbd5e1" if muted else "#9ca3af"
        for start in (1, 7, 13, 19, 25, 32, 38, 44, 50, 56):
            for k in range(5):
                add(f'<rect x="{col_x(start + k) - 1.7}" y="{y - 1.8}" width="3.5" height="3.5" fill="{fill_hole}"/>')
        text(BX0 + 10, y + 4, "+" if sign == "+" else "−", 12, "middle", "bold", "#94a3b8" if muted else color)
        if label_w:
            text((x_l_end + x_r_beg) / 2, y + 3, "W", 8.5, "middle", "bold", "#94a3b8")

    draw_rail(RAIL_TOP["+"], "+", "#94a3b8", False, muted=True)
    draw_rail(RAIL_TOP["-"], "-", "#94a3b8", True, muted=True)
    draw_rail(RAIL_BOT["+"], "+", RED, False)
    draw_rail(RAIL_BOT["-"], "-", BLUE, True)

    for c in range(-1, 63):
        for r, y in PB_ROW.items():
            add(f'<rect x="{col_x(c) - 1.7}" y="{y - 1.7}" width="3.4" height="3.4" fill="#cbd5e1"/>')
        if c in (1, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60):
            text(col_x(c), 250, str(c), 8.5, "middle", color="#64748b")
    for r, y in PB_ROW.items():
        text(BX0 + 11, y + 3, r, 9, "middle", color="#64748b")
    add(f'<rect x="{BX0 + 22}" y="329" width="{BX1 - BX0 - 34}" height="6" fill="#e2e8f0"/>')

    # Alimentação +5 V e GND entrando no trilho inferior + ponte 'W' 29->32
    wire([(P_5V_P, 218), (P_5V_P, 264), (356, 264), (356, RAIL_BOT["+"]), rb(1, "+")], RED, 2.7)
    wire([(P_5V_G, 256), (366, 256), (366, RAIL_BOT["-"]), rb(1, "-")], BLACK, 2.7)
    wire([rb(29, "+"), (col_x(29), RAIL_BOT["+"] - 7), (col_x(32), RAIL_BOT["+"] - 7), rb(32, "+")], RED, 2.2)
    wire([rb(29, "-"), (col_x(29), RAIL_BOT["-"] + 7), (col_x(32), RAIL_BOT["-"] + 7), rb(32, "-")], BLACK, 2.2)

    add(f'<rect x="{col_x(37) + 2}" y="{RAIL_TOP["+"] - 14}" width="244" height="12" fill="#f8fafc"/>')
    text(col_x(44), RAIL_TOP["+"] - 5, "TRILHO SUPERIOR: 100% LIVRE (12 V e 6 V diretos)", 8.6, "middle", "bold", "#64748b")
    add(f'<rect x="{col_x(37) + 2}" y="{RAIL_BOT["+"] - 14}" width="268" height="12" fill="#f8fafc"/>')
    text(col_x(37) + 4, RAIL_BOT["+"] - 5, "TRILHO INFERIOR: +5 V / GND (ponte 'W' 29→32)", 8.6, "start", "bold", RED)

    # 1x LM35 (col. 4, 6, 8) — dentro da caixa, longe da radiação direta da lâmpada!
    text(col_x(2) - 8, 96, "1× LM35 em A0 (longe da lâmpada · GND dedicado ao 2º GND do Uno)", 11.0, weight="bold")
    c_vs, c_vo, c_gnd = 4, 6, 8
    lx = col_x(c_vo)
    add(f'<path d="M{lx - 24} 142 h48 v-10 a24 24 0 0 0 -48 0 z" fill="#1f2937"/>')
    text(lx, 134, "LM35", 9.8, "middle", "bold", "#fff")
    for c, color, lbl in ((c_vs, RED, "+Vs"), (c_vo, ORANGE, "Vout"), (c_gnd, BLACK, "GND")):
        x = col_x(c)
        add(f'<line x1="{x}" y1="142" x2="{x}" y2="156" stroke="#9ca3af" stroke-width="2.4"/>')
        text(x, 167, lbl, 8.2, "middle", "bold", color)
        wire([(x, 172), h(c, "a")], color, 2.0)
    x1, cy = h(c_vs, "b")
    x2, _ = h(c_gnd, "b")
    add(f'<line x1="{x1}" y1="{cy}" x2="{x2}" y2="{cy}" stroke="#6b7280" stroke-width="1.6"/>')
    add(f'<ellipse cx="{(x1 + x2) / 2}" cy="{cy}" rx="7.5" ry="5.5" fill="#f59e0b" stroke="#92400e"/>')
    resistor_h(*h(c_vo, "d"), *h(c_gnd, "d"), BROWN_BLACK_YELLOW, body=24)
    wire([h(c_vs, "e"), (col_x(c_vs) + 4, 333), (col_x(c_vs) + 4, RAIL_BOT["+"]), rb(c_vs, "+")], RED, 1.8)
    text(col_x(9) + 4, PB_ROW["b"] + 3, "100 nF", 8.6, weight="bold", color="#92400e")
    text(col_x(9) + 4, PB_ROW["d"] + 3, "100 kΩ", 8.6, weight="bold")

    # Divisor UART 1 kΩ / 2 kΩ (col. 15..23)
    C_D1, C_NODE, C_DIVG, C_P17 = 15, 18, 21, 23
    resistor_h(*h(C_D1, "c"), *h(C_NODE, "c"), BROWN_BLACK_RED, body=28)
    text(col_x(16) + 8, PB_ROW["c"] - 8, "1 kΩ", 8.8, "middle", "bold")
    resistor_h(*h(C_NODE, "d"), *h(C_DIVG, "d"), RED_BLACK_RED, body=28)
    text(col_x(C_DIVG) + 6, PB_ROW["d"] + 3, "2 kΩ", 8.8, "start", "bold")
    wire([h(C_DIVG, "e"), (col_x(C_DIVG) + 4, 333), (col_x(C_DIVG) + 4, RAIL_BOT["-"]), rb(C_DIVG, "-")], BLACK, 1.8)

    # Resistores de sinal do Cooler (col. 24..30, f..j)
    C_PWM_IN, C_TACH_IN, C_PWM_MID, C_TACH, C_PWM = 24, 25, 26, 27, 30
    resistor_h(*h(C_PWM_IN, "h"), *h(C_PWM_MID, "h"), BROWN_BLACK_BROWN, body=22)
    resistor_h(*h(C_PWM_MID, "i"), *h(C_PWM, "i"), BROWN_BLACK_BROWN, body=26)
    resistor_h(*h(C_TACH_IN, "f"), *h(C_TACH, "f"), BROWN_BLACK_RED, body=22)
    text(col_x(27) + 10, PB_ROW["f"] + 3, "← 1 kΩ (tac.)", 8.0, "start", "bold")
    text(col_x(27) + 6, PB_ROW["h"] + 3, "2×100 Ω (PWM)", 7.8, "start", "bold")

    # Resistor 330 Ω de sinal do Servo MG996R (col. 36, atravessando o canal d->g!)
    C_SRV = 36
    resistor_v(col_x(C_SRV), PB_ROW["d"], PB_ROW["g"], ORANGE_ORANGE_BROWN, body=24)
    text(col_x(C_SRV) + 7, PB_ROW["d"] + 3, "330 Ω", 8.4, "start", "bold", ORANGE)
    text(col_x(C_SRV) + 7, PB_ROW["e"] + 5, "(Servo)", 7.8, "start", color="#9a3412")

    # Sinais saindo do Servo e do Cooler até a protoboard
    wire([(325, 372), (349, 372), (349, 178), (col_x(C_SRV), 178), h(C_SRV, "a")], ORANGE, 2.3)
    text(col_x(29) + 8, 174, "PWM laranja MG996R → 330 Ω (col. 36)", 8.4, "middle", "bold", ORANGE)
    wire([(325, 548), (350, 548), (350, 412), (col_x(C_TACH), 412), h(C_TACH, "j")], tach_color, 2.2)
    wire([(325, 568), (358, 568), (358, 405), (col_x(C_PWM), 405), h(C_PWM, "j")], BLUE, 2.2)

    # ESP32 NodeMCU ESP-32S espetado em col. 42..60
    ESP_C0 = 42
    ESP_TOP_PINS = ["GND", "P23", "P22", "TX", "RX", "P21", "GND", "P19", "P18", "P5",
                    "P17", "P16", "P4", "P0", "P2", "P15", "SD1", "SD0", "CLK"]
    ESP_BOT_PINS = ["3V3", "EN", "SVP", "SVN", "P34", "P35", "P32", "P33", "P25", "P26",
                    "P27", "P14", "P12", "GND", "P13", "SD2", "SD3", "CMD", "5V"]
    ex0, ex1 = col_x(ESP_C0) - 8, col_x(ESP_C0 + 18) + 8
    ey0, ey1 = PB_ROW["b"] - 4, PB_ROW["i"] + 4
    add(f'<rect x="{ex0}" y="{ey0}" width="{ex1 - ex0}" height="{ey1 - ey0}" rx="7" fill="#1e293b" stroke="#0f172a" stroke-width="2"/>')
    add(f'<rect x="{ex0 + 28}" y="{ey0 + 16}" width="88" height="62" rx="4" fill="#94a3b8" stroke="#64748b"/>')
    text(ex0 + 72, ey0 + 44, "ESP-WROOM", 9.5, "middle", "bold", "#0f172a")
    text(ex0 + 72, ey0 + 58, "NodeMCU 32S", 8.5, "middle", color="#1e293b")
    add(f'<rect x="{ex1 - 6}" y="{(ey0 + ey1) / 2 - 13}" width="18" height="26" rx="3" fill="#cbd5e1" stroke="#475569"/>')
    text(ex1 + 3, (ey0 + ey1) / 2 + 2.5, "USB", 7, "middle", "bold", "#0f172a")
    text(ex0 + 2, ey1 + 14, "ESP32 (col. 42..60 · 5V/GND abaixo)", 8.6, "start", "bold", "#0f172a")

    ESP_COL_GND_B, ESP_COL_5V = ESP_C0 + 13, ESP_C0 + 18
    ESP_COL_P17, ESP_COL_P16 = ESP_C0 + 10, ESP_C0 + 11
    for i in range(19):
        c = ESP_C0 + i
        x = col_x(c)
        top_n, bot_n = ESP_TOP_PINS[i], ESP_BOT_PINS[i]
        tc = BLUE if top_n == "P17" else (GREEN if top_n == "P16" else "#94a3b8")
        bc = RED if bot_n == "5V" else (BLACK if i == 13 else "#94a3b8")
        add(f'<circle cx="{x}" cy="{PB_ROW["b"]}" r="2.5" fill="{tc}" stroke="#fff" stroke-width="0.6"/>')
        add(f'<circle cx="{x}" cy="{PB_ROW["i"]}" r="2.5" fill="{bc}" stroke="#fff" stroke-width="0.6"/>')
        if top_n in ("P17", "P16"):
            text(x, PB_ROW["b"] + 10, top_n, 7.5, "middle", "bold", "#fff")
        if bot_n == "5V":
            text(x, PB_ROW["i"] - 6, "5V", 7.8, "middle", "bold", "#fca5a5")
        if i == 13:
            text(x, PB_ROW["i"] - 6, "GND", 7.5, "middle", "bold", "#e2e8f0")

    wire([h(ESP_COL_5V, "j"), rb(ESP_COL_5V, "+")], RED, 2.3)
    wire([h(ESP_COL_GND_B, "j"), rb(ESP_COL_GND_B, "-")], BLACK, 2.3)
    wire([h(C_NODE, "a"), (col_x(C_NODE), 160), (col_x(ESP_COL_P16), 160), h(ESP_COL_P16, "a")], GREEN, 2.2)
    wire([h(C_P17, "a"), (col_x(C_P17), 150), (col_x(ESP_COL_P17), 150), h(ESP_COL_P17, "a")], BLUE, 2.2)
    text(col_x(30), 157, "3,3 V → P16 (RX2)", 8.4, "start", "bold", GREEN)
    text(col_x(30), 147, "P17 (TX2) → D0", 8.4, "start", "bold", BLUE)

    # ================ PAINEL FRONTAL EMBUTIDO (esquerda inferior — só LCD I2C + Encoder) ================
    add('<rect x="20" y="684" width="445" height="236" rx="10" fill="#f8fafc" stroke="#0f172a" stroke-width="2" stroke-dasharray="7 4"/>')
    text(242, 706, "PAINEL FRONTAL EMBUTIDO (LCD I2C + Encoder · jumpers M-F)", 10.8, "middle", "bold", "#0f172a")
    add('<rect x="38" y="720" width="270" height="122" rx="6" fill="#166534" stroke="#14532d" stroke-width="2"/>')
    add('<rect x="52" y="742" width="242" height="68" rx="3" fill="#1e3a8a" stroke="#0f172a" stroke-width="1.6"/>')
    add('<rect x="60" y="748" width="226" height="56" rx="2" fill="#1d4ed8"/>')
    text(70, 771, "T:35.0C SP:36.0", 14, "start", "bold", "#e0f2fe")
    text(70, 794, "E:-1.0  F: 0%  ", 14, "start", "bold", "#e0f2fe")
    text(173, 830, "LCD QAPASS 1602A + mochila I2C PCF8574", 9.2, "middle", "bold", "#dcfce7")
    for i, t in enumerate(("GND → Trilho inferior (−) · VCC → Trilho inferior (+5 V)",
                           "SDA → Uno A4 · SCL → Uno A5 (0x27/0x3F)",
                           "Contraste no trimpot azul atrás da mochila I2C")):
        text(38, 862 + i * 16, t, 9.0, "start", color="#334155")

    EX, EY = 385, 780
    add(f'<rect x="{EX - 42}" y="{EY - 46}" width="84" height="92" rx="8" fill="#e2e8f0" stroke="#334155" stroke-width="1.8"/>')
    add(f'<circle cx="{EX}" cy="{EY - 6}" r="24" fill="#475569" stroke="#0f172a" stroke-width="2"/>')
    add(f'<circle cx="{EX}" cy="{EY - 6}" r="14" fill="#94a3b8"/>')
    add(f'<line x1="{EX}" y1="{EY - 20}" x2="{EX}" y2="{EY - 8}" stroke="#0f172a" stroke-width="2.5"/>')
    text(EX, EY + 34, "Encoder", 10, "middle", "bold", "#0f172a")
    for i, t in enumerate(("CLK → D2", "DT → D3", "SW → D4", "GND → Tr.inf.")):
        text(EX, EY + 58 + i * 14, t, 8.7, "middle", color="#334155")

    # ================ ARDUINO UNO (centro inferior — 12/20 pinos!) ================
    UX0, UY0, UX1, UY1 = 560, 620, 1160, 775
    add(f'<rect x="{UX0}" y="{UY0}" width="{UX1 - UX0}" height="{UY1 - UY0}" rx="10" fill="#0f766e" stroke="#134e4a" stroke-width="2"/>')
    text((UX0 + UX1) / 2, 697, "Arduino Uno (ATmega328P) — 12/20 pinos (8 livres)", 15.2, "middle", "bold", "#fff")
    text((UX0 + UX1) / 2, 717, "5V pelo trilho inferior · Desligar 5V da fonte antes de plugar USB!", 10.4, "middle", color="#fde68a")

    DIG_PINS = [("D13", "livre"), ("D12", "livre"), ("D11", "Servo"), ("D10", "PWM"),
                ("D9", "tac."), ("D8", "livre"), ("D7", "livre"), ("D6", "livre"),
                ("D5", "livre"), ("D4", "SW"), ("D3", "DT"), ("D2", "CLK"),
                ("D1", "TX"), ("D0", "RX")]
    UNO = {}
    for i, (name, sub) in enumerate(DIG_PINS):
        px = UX0 + 26 + i * 42
        UNO[name] = (px, UY0)
        fill_p = "#475569" if sub == "livre" else "#111827"
        add(f'<rect x="{px - 5.5}" y="{UY0 - 5.5}" width="11" height="11" fill="{fill_p}"/>')
        text(px, UY0 + 20, name, 9.5, "middle", "bold", "#94a3b8" if sub == "livre" else "#fff")
        text(px, UY0 + 32, sub, 8.0, "middle", color="#94a3b8" if sub == "livre" else "#ccfbf1")

    BOT_PINS = [("5V", "Tr.inf.", 610, "#fff"), ("GND", "comum", 660, "#ccfbf1"),
                ("GND2", "LM35", 712, "#fde68a"), ("A0", "LM35", 792, "#fed7aa"),
                ("A1", "Porta", 848, "#ccfbf1"), ("A2", "livre", 904, "#94a3b8"),
                ("A3", "livre", 974, "#94a3b8"), ("A4", "SDA", 1034, "#f9a8d4"),
                ("A5", "SCL", 1094, "#c4b5fd")]
    for name, sub, px, scol in BOT_PINS:
        UNO[name] = (px, UY1)
        fill_p = "#475569" if sub == "livre" else "#111827"
        add(f'<rect x="{px - 5.5}" y="{UY1 - 5.5}" width="11" height="11" fill="{fill_p}"/>')
        lbl = "GND" if name == "GND2" else name
        text(px, UY1 - 12, lbl, 9.5, "middle", "bold", "#94a3b8" if sub == "livre" else "#fff")
        text(px, UY1 - 24, sub, 7.8, "middle", color=scol)

    # Fios do Uno (super diretos!)
    wire([rb(3, "+"), (col_x(3), 490), (542, 490), (542, 798), (UNO["5V"][0], 798), UNO["5V"]], RED, 2.2)
    wire([rb(5, "-"), (col_x(5), 500), (532, 500), (532, 810), (UNO["GND"][0], 810), UNO["GND"]], BLACK, 2.2)
    wire([h(c_gnd, "e"), (col_x(c_gnd), 336), (370, 336), (370, 474), (520, 474), (520, 824), (UNO["GND2"][0], 824), UNO["GND2"]], BLACK, 2.2)
    wire([h(c_vo, "e"), (col_x(c_vo), 328), (362, 328), (362, 482), (510, 482), (510, 838), (UNO["A0"][0], 838), UNO["A0"]], ORANGE, 2.1)
    text(552, 820, "GND exclusivo do LM35 (estrela)", 8.5, "start", "bold", BLACK)

    # Sinais descendo direto da protoboard para o Uno (D11, D10, D9, D1, D0)
    wire([h(C_SRV, "j"), (col_x(C_SRV), 530), (UNO["D11"][0], 530), UNO["D11"]], ORANGE, 2.2)
    wire([h(C_PWM_IN, "j"), (col_x(C_PWM_IN), 542), (UNO["D10"][0], 542), UNO["D10"]], CYAN, 2.2)
    wire([h(C_TACH_IN, "j"), (col_x(C_TACH_IN), 554), (UNO["D9"][0], 554), UNO["D9"]], GREEN, 2.2)
    wire([h(C_D1, "e"), (col_x(C_D1) + 5, 332), (col_x(34), 332), (col_x(34), 566), (UNO["D1"][0], 566), UNO["D1"]], GREEN, 2.2)
    wire([h(C_P17, "e"), (col_x(C_P17), 338), (col_x(35), 338), (col_x(35), 578), (UNO["D0"][0], 578), UNO["D0"]], BLUE, 2.2)

    # LCD I2C e Encoder -> Painel Frontal
    wire([UNO["A4"], (UNO["A4"][0], 858), (486, 858), (486, 756), (465, 756)], PINK, 2.2)
    wire([UNO["A5"], (UNO["A5"][0], 870), (476, 870), (476, 770), (465, 770)], INDIGO, 2.2)
    text(552, 854, "LCD I2C: A4 (SDA) e A5 (SCL) → Painel Frontal", 8.5, "start", "bold", PINK)
    wire([UNO["D2"], (UNO["D2"][0], 594), (488, 594), (488, 728), (465, 728)], SLATE, 2.1)
    text(575, 590, "← Encoder: D2 (CLK), D3 (DT), D4 (SW)", 8.3, "start", "bold", SLATE)

    # ================ CANTO INFERIOR DIREITO: FIM DE CURSO + LAB/PET ================
    SX, SY = 1385, 558
    add(f'<rect x="{SX - 125}" y="{SY - 28}" width="250" height="62" rx="8" fill="#fef9c3" stroke="#a16207" stroke-width="1.8"/>')
    text(SX, SY - 8, "Fim de curso KW4-3Z-3 (Borda Tampa)", 10.0, "middle", "bold", "#713f12")
    text(SX, SY + 9, "COM → GND (Trilho inf.) · NC → Uno A1", 9.0, "middle", color="#854d0e")
    text(SX, SY + 24, "(LOW = tampa aberta)", 8.4, "middle", color="#a16207")
    wire([UNO["A1"], (UNO["A1"][0], 886), (1222, 886), (1222, SY), (SX - 125, SY)], TEAL, 2.2)
    wire([(SX + 125, SY), (1532, SY), (1532, RAIL_BOT["-"]), rb(60, "-")], BLACK, 2.0)

    if is_lab:
        add('<rect x="1250" y="620" width="290" height="245" rx="8" fill="#fffbeb" stroke="#b45309" stroke-width="2"/>')
        text(1395, 640, "Keithley 2 + 3 — Lâmpada (ISOLADAS)", 10.6, "middle", "bold", "#92400e")
        text(1395, 655, "4× 0–30 V em série (até 120 V · 0,60 A)", 9.4, "middle", "bold", "#b45309")
        text(1395, 669, "SEM GND comum com as placas (isolação 240 V)", 8.6, "middle", color="#78350f")
        text(1264, 695, "K2", 9.5, "start", "bold", "#92400e")
        for x, c, s in ((1298, RED, "+"), (1352, BLACK, "−"), (1436, RED, "+"), (1490, BLACK, "−")):
            add(f'<circle cx="{x}" cy="691" r="7" fill="{c}"/>')
            text(x, 694.8, s, 11.5, "middle", "bold", "#fff")
        wire([(1352, 698), (1352, 710), (1436, 710), (1436, 698)], YELLOW, 2.2)
        text(1264, 745, "K3", 9.5, "start", "bold", "#92400e")
        for x, c, s in ((1298, RED, "+"), (1352, BLACK, "−"), (1436, RED, "+"), (1490, BLACK, "−")):
            add(f'<circle cx="{x}" cy="741" r="7" fill="{c}"/>')
            text(x, 744.8, s, 11.5, "middle", "bold", "#fff")
        wire([(1352, 748), (1352, 760), (1436, 760), (1436, 748)], YELLOW, 2.2)
        wire([(1490, 698), (1490, 722), (1298, 722), (1298, 734)], YELLOW, 2.2)
        add('<circle cx="1395" cy="810" r="22" fill="#fef3c7" stroke="#b45309" stroke-width="2"/>')
        add('<path d="M1383 810 q6 -12 12 0 q6 12 12 0" fill="none" stroke="#b45309" stroke-width="2"/>')
        wire([(1298, 698), (1276, 698), (1276, 810), (1373, 810)], RED, 2.2)
        wire([(1490, 748), (1490, 810), (1417, 810)], BLACK, 2.2)
        text(1395, 846, "Lâmpada halógena 60 W (câmara quente)", 9.6, "middle", "bold", "#92400e")
        text(1395, 858, "Ligar e desligar K2 e K3 sempre juntas", 8.4, "middle", color="#78350f")
    else:
        add('<rect x="1250" y="620" width="290" height="205" rx="8" fill="#f0fdf4" stroke="#16a34a" stroke-width="1.8"/>')
        text(1395, 644, "Checklist rápido no PET (1 protoboard)", 10.6, "middle", "bold", "#166534")
        pet_steps = [
            "1. Unir os 3 bornes PRETOS '−' da fonte",
            "    (NÃO usar os 2 bornes amarelos GND!).",
            "2. SLAVE = 6,0 V (servo) · MASTER = 12,0 V.",
            "3. 12 V e 6 V vão DIRETO aos atuadores",
            "    (trilho superior da protoboard fica vazio!).",
            "4. Só 6 resistores no circuito inteiro:",
            "    100k, 1k/2k, 1k, 2×100 Ω e 330 Ω.",
            "5. Desligar 5V/3A antes de plugar USB.",
            "6. Baixe SP p/ 20 °C no site p/ testar",
            "    cooler + servo MG996R ao vivo!",
        ]
        for i, line in enumerate(pet_steps):
            text(1264, 668 + i * 15, line, 8.8, "start", color="#14532d")

    # ================ REGRAS CRÍTICAS ================
    text(20, 954, "Regras críticas da montagem na caixa", 12.2, weight="bold")
    notes = [
        "1. POTÊNCIA DIRETA: +12 V/GND do cooler e +6 V/GND do MG996R saem direto da fonte (trilho superior vazio, sem queda na protoboard).",
        "2. ESTRELA DE GND: os 3 bornes pretos '−' unidos na fonte; GND do LM35 exclusivo no 2º GND do Uno; LM35 longe da radiação direta da lâmpada.",
        "3. PROTEÇÃO USB: desconectar/desligar os 5 V da fonte antes de plugar USB no Uno ou ESP32 (pino 5V do Uno não tem diodo).",
        "4. SERIGRAFIA REAL (64 col. físicas): marcação '1' começa na 3ª coluna física. Ponte 'W' (29 → 32) no trilho inferior (+5 V e GND).",
    ]
    for i, n in enumerate(notes):
        text(20 + (i // 2) * 775, 974 + (i % 2) * 20, n, 10.2)

    add("</svg>")
    dest = pathlib.Path(__file__).with_name(filename)
    dest.write_text("\n".join(out), encoding="utf-8")
    print(f"Gerado {dest}")


if __name__ == "__main__":
    render("pet", "delta", "pet-delta.svg")
    render("pet", "foxconn", "pet-foxconn.svg")
    render("lab", "delta", "lab-completo.svg")
